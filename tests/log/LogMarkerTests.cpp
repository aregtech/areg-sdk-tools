/************************************************************************
 *  This file is part of the Lusan project, an official component of the Areg SDK.
 *  Lusan is a graphical user interface (GUI) tool designed to support the development,
 *  debugging, and testing of applications built with the Areg Framework.
 *
 *  Lusan is available as free and open-source software under the Apache version 2.0 License,
 *  providing essential features for developers.
 *
 *  For detailed licensing terms, please refer to the LICENSE file included
 *  with this distribution or contact us at info[at]areg.tech.
 *
 *  \copyright   (c) 2023-2027 Aregtech (Artak Avetyan).
 *  \file        tests/log/LogMarkerTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The markers a log file carries, as a log window shows them: a flag in the
 *               gutter of a marked row in the colour of its most severe marker, and the
 *               markers in the tooltip of the rail. An extension that shows the markers
 *               itself turns both off. A log window also selects a row by its database id,
 *               which is how a marker list jumps to its row, and draws the marks of rows
 *               on the map of its scrollbar in a lane of their own. Edit > Undo and Redo act on
 *               the undo history a log window is given, and the rows pass the conditions an
 *               extension sets, which show and drop like the filters of the window.
 *
 *  Usage: lusan_log_marker_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/NELogPalette.hpp"
#include "lusan/ext/IELusanExtension.hpp"
#include "lusan/ext/LusanExtensions.hpp"
#include "lusan/model/log/IELogChildRows.hpp"
#include "lusan/model/log/IELogRowCondition.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/log/LogFilterChips.hpp"
#include "lusan/view/log/LogHitMap.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "lusan/view/common/SearchLineEdit.hpp"
#include "lusan/view/log/LogTableView.hpp"
#include "lusan/view/log/LogTextHighlight.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"
#include "lusan/view/log/ScopeOutputViewer.hpp"

#include "tests/common/KeyScan.hpp"
#include "tests/common/MenuTestEnv.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <QAbstractProxyModel>
#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColor>
#include <QGuiApplication>
#include <QHeaderView>
#include <QImage>
#include <QItemSelectionModel>
#include <QLabel>
#include <QScrollBar>
#include <QSet>
#include <QStandardPaths>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUndoCommand>
#include <QUndoStack>

#include <cstdio>
#include <cstring>

namespace
{
    int gChecks = 0;
    int gFailures = 0;

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    #define CHECK(cond)  check((cond), #cond)

    //!< The number of logs in the test file. The last one enters a scope.
    constexpr int   LogCount    { 4 };

    //!< The rows a log window shows for the file: the line that reports the process, and the logs.
    constexpr int   RowCount    { LogCount + 1 };

    //!< Two rows an extension places under one log row of a log window.
    class NoteRows : public IELogChildRows
    {
    public:
        QList<uint32_t> parentRows() const override
        {
            return (mRowId != 0u ? QList<uint32_t>{ mRowId } : QList<uint32_t>());
        }

        int childRowCount(uint32_t rowId) const override
        {
            return ((rowId != 0u) && (rowId == mRowId) ? 2 : 0);
        }

        sChildRow childRow(uint32_t rowId, int index) const override
        {
            sChildRow row;
            if ((rowId == mRowId) && (index >= 0) && (index < 2))
            {
                row.id   = static_cast<uint32_t>(index + 1);
                row.type = QStringLiteral("Note");
                row.text = (index == 0 ? QStringLiteral("first note") : QStringLiteral("second note"));
            }

            return row;
        }

        QString childRowCopyText(uint32_t rowId, int index) const override
        {
            return ((rowId == mRowId) && (index == 1) ? mCopyText : QString());
        }

        uint32_t    mRowId{ 0u };
        QString     mCopyText{ };   //!< The copy text of the second row, empty to copy its cells.
    };

    //!< An extension that shows the markers itself.
    class MarkerExtension : public IELusanExtension
    {
    public:
        QString name() const override
        {
            return QStringLiteral("markers");
        }

        bool showsLogMarkers() const override
        {
            return true;
        }
    };

    bool writeLogFile(const QString& path, int count = LogCount, const QStringList& texts = QStringList())
    {
        constexpr ITEM_ID Process{ 256 };
        areg::logger::LogSqliteDatabase db;
        if (db.connect(areg::String(path.toUtf8().constData()), areg::DatabaseRole::Recorder) == false)
            return false;

        areg::ConnectedInstance instance;
        instance.ciSource    = areg::MessageSource::SourceClient;
        instance.ciBitness   = areg::InstanceBitness::Bitness64;
        instance.ciCookie    = Process;
        instance.ciTimestamp = 1;
        instance.ciInstance  = "app";
        instance.ciLocation  = "app";
        db.log_instance_connected(instance, areg::DateTime::now());

        for (int i = 0; i < count; ++i)
        {
            areg::LogEntry entry{ };
            entry.logMsgType     = (i == count - 1) ? areg::LogMessageType::ScopeEnter : areg::LogMessageType::MessageText;
            entry.logMessagePrio = areg::LogPriority::PrioInfo;
            entry.logDataType    = areg::LogDataType::Remote;
            entry.logCookie      = Process;
            entry.logModuleId    = Process;
            entry.logThreadId    = 2u;
            entry.logTimestamp   = 1000 + i;
            entry.logReceived    = 1000 + i;
            const QByteArray text{ i < texts.size() ? texts[i].toUtf8() : QByteArray("line") };
            entry.logMessageLen  = static_cast<uint32_t>(text.size());
            entry.logModuleLen   = 3u;
            entry.logThreadLen   = 6u;
            std::memcpy(entry.logMessage, text.constData(), static_cast<size_t>(text.size()) + 1u);
            std::memcpy(entry.logModule , "app"   , 4);
            std::memcpy(entry.logThread , "worker", 7);
            db.log_message(entry);
        }

        db.commit(true);
        db.disconnect();
        return true;
    }

    //!< Opens the log file in the main window and waits until its rows are shown.
    OfflineLogViewer* openLog(MdiMainWindow& window, const QString& path, int rows = RowCount)
    {
        window.openFile(path);
        OfflineLogViewer* view{ nullptr };
        LusanTest::waitFor([&]() { view = window.findChild<OfflineLogViewer*>(); return (view != nullptr) && (view->getLoggingModel()->rowCount() == rows); });
        return ((view != nullptr) && (view->getLoggingModel()->rowCount() == rows) ? view : nullptr);
    }

    //!< Closes the log window and lets it go.
    void closeLog(OfflineLogViewer& view)
    {
        view.setModified(false);
        view.parentWidget()->close();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
    }

    //!< A step of an undo history that counts how often it was done.
    class CountCommand : public QUndoCommand
    {
    public:
        explicit CountCommand(int& count)
            : mCount(count)
        {
        }

        void redo() override
        {
            ++mCount;
        }

        void undo() override
        {
            --mCount;
        }

    private:
        int&    mCount;
    };

    //!< A condition that lets through the rows of the given database ids.
    class IdCondition : public IELogRowCondition
    {
    public:
        bool acceptsLogRow(const areg::LogEntry& /*entry*/, uint32_t rowId) const override
        {
            return ids.contains(rowId);
        }

        QString conditionLabel() const override
        {
            return QStringLiteral("only picked rows");
        }

        QString conditionHint() const override
        {
            return QStringLiteral("rows picked by the test");
        }

        QSet<uint32_t>  ids;
    };

    //!< The drop button of the filter chip with the given text, or nullptr if no chip says it.
    QToolButton* chipDrop(QWidget& view, const QString& label)
    {
        LogFilterChips* chips{ view.findChild<LogFilterChips*>() };
        const QList<QLabel*> texts{ chips != nullptr ? chips->findChildren<QLabel*>() : QList<QLabel*>() };
        for (QLabel* text : texts)
        {
            if ((text->text() == label) && (text->parentWidget() != nullptr))
                return text->parentWidget()->findChild<QToolButton*>();
        }

        return nullptr;
    }

    //!< The action of the main window with the given text.
    QAction* mainAction(MdiMainWindow& window, const QString& text)
    {
        const QList<QAction*> actions{ window.findChildren<QAction*>() };
        for (QAction* action : actions)
        {
            if (action->text() == text)
                return action;
        }

        return nullptr;
    }

    //!< The tooltip of the rail of a row.
    QString railTip(const LoggingModelBase& model, int row)
    {
        return model.index(row, model.fromColumnToIndex(LoggingModelBase::eColumn::LogColumnRail)).data(Qt::ItemDataRole::ToolTipRole).toString();
    }

    //!< The colour inside the pennant of the flag in the gutter of a row.
    QColor flagColor(QTableView& table, int row)
    {
        const QImage shot{ LusanTest::pictureOf(*table.viewport()) };
        const QRect cell{ table.visualRect(table.model()->index(row, 0)) };
        const int side{ qMin(LogTextHighlight::MarkSide, cell.height() - 2) };
        const QPoint inside{ cell.left() + LogTextHighlight::MarkLeft + 3, cell.top() + ((cell.height() - side) / 2) + (side * 3 / 10) };
        return QColor(shot.pixel(inside));
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);

    QTemporaryDir dir;
    const QString path{ dir.filePath(QStringLiteral("markers.sqlog")) };
    CHECK(writeLogFile(path));

    MdiMainWindow window;
    window.resize(1400, 900);
    window.show();
    QApplication::processEvents();

    QList<uint32_t> ids;
    std::printf("[no markers] a file without markers shows no flag and no marker in the tooltip\n");
    {
        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            const LoggingModelBase& model{ *view->getLoggingModel() };
            for (int row = 0; row < RowCount; ++row)
            {
                ids.append(model.getRowId(row));
                CHECK(model.index(row, 0).data(LoggingModelBase::MarkerRole).isValid() == false);
                CHECK(railTip(model, row).contains(QStringLiteral("line")) == false);
            }

            closeLog(*view);
        }
    }

    CHECK(ids.size() == RowCount);
    if (ids.size() != RowCount)
    {
        std::printf("%d checks, %d failures\n", gChecks, gFailures);
        return 1;
    }

    {
        areg::logger::LogSqliteDatabase db;
        CHECK(db.connect(areg::String(path.toUtf8().constData()), areg::DatabaseRole::Recorder));
        CHECK(db.add_marker(ids[1], areg::LogPriority::PrioMarker, "mia", "Same pattern as before") != 0u);
        CHECK(db.add_marker(ids[1], areg::LogPriority::PrioMarkerWarning, "avety", "Second retry") != 0u);
        CHECK(db.add_marker(ids[1], areg::LogPriority::PrioMarkerInfo, "mia", "Seen") != 0u);
        const uint32_t info{ db.add_marker(ids[2], areg::LogPriority::PrioMarkerInfo, "", "") };
        CHECK(info != 0u);
        CHECK(db.update_marker(info, areg::LogPriority::PrioMarkerInfo, "Checked", "mia", areg::DateTime::timestamp()));
        CHECK(db.add_marker(ids[4], areg::LogPriority::PrioMarkerInfo, "mia", "Scope entered") != 0u);
        CHECK(db.add_marker(ids[4], areg::LogPriority::PrioMarkerError, "avety", "Root cause") != 0u);
        db.commit(true);
        db.disconnect();
    }

    std::printf("[markers] a marked row tells its most severe marker, and the rail lists them all\n");
    {
        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            const LoggingModelBase& model{ *view->getLoggingModel() };
            QTableView& table{ *view->getLoggingTable() };
            const auto level = [&table](int row) { return table.model()->index(row, 0).data(LoggingModelBase::MarkerRole); };

            CHECK(level(0).isValid() == false);
            CHECK(level(1).toInt() == static_cast<int>(areg::LogPriority::PrioMarkerWarning));
            CHECK(level(2).toInt() == static_cast<int>(areg::LogPriority::PrioMarkerInfo));
            CHECK(level(3).isValid() == false);
            CHECK(level(4).toInt() == static_cast<int>(areg::LogPriority::PrioMarkerError));

            const QString first{ railTip(model, 1) };
            const QString bookmark{ LoggingModelBase::getMarkerName(areg::LogPriority::PrioMarker) };
            const QString warning{ LoggingModelBase::getMarkerName(areg::LogPriority::PrioMarkerWarning) };
            CHECK(first.startsWith(model.index(1, model.fromColumnToIndex(LoggingModelBase::eColumn::LogColumnPriority)).data().toString()));
            CHECK(first.contains(bookmark) && first.contains(QStringLiteral("mia")) && first.contains(QStringLiteral("Same pattern as before")));
            CHECK(first.contains(warning) && first.contains(QStringLiteral("avety")) && first.contains(QStringLiteral("Second retry")));
            CHECK(first.indexOf(QStringLiteral("Same pattern as before")) < first.indexOf(QStringLiteral("Second retry")));

            const QString edited{ railTip(model, 2) };
            CHECK(edited.contains(LoggingModelBase::getMarkerName(areg::LogPriority::PrioMarkerInfo)) && edited.contains(QStringLiteral("Checked")) && edited.contains(QStringLiteral("mia")));
            CHECK(railTip(model, 3).contains(LoggingModelBase::getMarkerName(areg::LogPriority::PrioMarkerError)) == false);

            std::printf("[markers] the flag has the colour of the most severe marker, also on a scope row\n");
            CHECK(flagColor(table, 1) == NELogPalette::markerColor(areg::LogPriority::PrioMarkerWarning));
            CHECK(flagColor(table, 2) == NELogPalette::markerColor(areg::LogPriority::PrioMarkerInfo));
            CHECK(flagColor(table, 4) == NELogPalette::markerColor(areg::LogPriority::PrioMarkerError));
            const QColor plain{ flagColor(table, 3) };
            CHECK((plain != NELogPalette::markerColor(areg::LogPriority::PrioMarkerWarning)) && (plain != NELogPalette::markerColor(areg::LogPriority::PrioMarkerError)));

            std::printf("[show row] a row is selected by its database id, also when a filter hides it\n");
            LogViewerFilter* filter{ qobject_cast<LogViewerFilter*>(qobject_cast<QAbstractProxyModel*>(table.model())->sourceModel()) };
            CHECK(filter != nullptr);
            CHECK(view->showLogRow(ids[2]));
            CHECK(LoggingModelBase::toLogModelIndex(table.currentIndex()).row() == 2);
            CHECK(table.selectionModel()->isRowSelected(table.currentIndex().row(), QModelIndex()));
            CHECK(view->showLogRow(0u) == false);
            CHECK(view->showLogRow(ids[RowCount - 1] + 1000u) == false);
            CHECK(LoggingModelBase::toLogModelIndex(table.currentIndex()).row() == 2);

            if (filter != nullptr)
            {
                filter->setViewPriority(static_cast<uint16_t>(areg::LogPriority::PrioError));
                CHECK(filter->mapFromSource(model.index(3, 0)).isValid() == false);
                CHECK(view->showLogRow(ids[3]));
                const QModelIndex shown{ table.currentIndex() };
                CHECK(LoggingModelBase::toLogModelIndex(shown).row() == 3);
                CHECK(shown.data(LogViewerFilter::RevealedRole).toBool());
                filter->setViewPriority(0u);
            }

            std::printf("[undo] Edit > Undo and Redo act on the history the log window is given\n");
            {
                QAction* undo{ mainAction(window, QStringLiteral("&Undo")) };
                QAction* redo{ mainAction(window, QStringLiteral("&Redo")) };
                CHECK((undo != nullptr) && (redo != nullptr));
                CHECK((view->canUndo() == false) && (view->canRedo() == false));
                if ((undo != nullptr) && (redo != nullptr))
                {
                    CHECK(undo->isEnabled() == false);
                    int count{ 0 };
                    QUndoStack stack;
                    stack.push(new CountCommand(count));
                    view->setUndoStack(&stack);
                    CHECK(view->canUndo() && (view->canRedo() == false));
                    CHECK(undo->isEnabled() && (redo->isEnabled() == false));

                    undo->trigger();
                    CHECK(count == 0);
                    CHECK((undo->isEnabled() == false) && redo->isEnabled());
                    redo->trigger();
                    CHECK(count == 1);

                    view->setUndoStack(nullptr);
                    CHECK((view->canUndo() == false) && (undo->isEnabled() == false));
                    undo->trigger();
                    CHECK(count == 1);

                    {
                        QUndoStack brief;
                        brief.push(new CountCommand(count));
                        view->setUndoStack(&brief);
                        CHECK(undo->isEnabled());
                    }

                    CHECK((view->canUndo() == false) && (undo->isEnabled() == false));
                }
            }

            std::printf("[row condition] a condition of an extension filters the rows like a filter of the window\n");
            if (filter != nullptr)
            {
                int changes{ 0 };
                QObject::connect(filter, &LogViewerFilter::signalRowConditionsChanged, filter, [&changes]() { ++changes; });
                IdCondition picked;
                picked.ids = QSet<uint32_t>{ ids[1], ids[3] };
                CHECK(filter->hasWindowFilters() == false);
                filter->addRowCondition(picked);
                filter->addRowCondition(picked);
                CHECK((changes == 1) && (filter->rowConditions().size() == 1));
                CHECK(filter->rowCount() == 2);
                CHECK((filter->mapToSource(filter->index(0, 0)).row() == 1) && (filter->mapToSource(filter->index(1, 0)).row() == 3));
                CHECK(filter->hasWindowFilters());
                CHECK(chipDrop(*view, picked.conditionLabel()) != nullptr);

                picked.ids.insert(ids[2]);
                filter->refreshRowConditions();
                CHECK(filter->rowCount() == 3);

                CHECK(view->showLogRow(ids[4]));
                CHECK((filter->rowCount() == 4) && table.currentIndex().data(LogViewerFilter::RevealedRole).toBool());
                filter->clearRevealedRows();

                QToolButton* drop{ chipDrop(*view, picked.conditionLabel()) };
                CHECK(drop != nullptr);
                if (drop != nullptr)
                {
                    drop->click();
                    QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                    QApplication::processEvents();
                }

                CHECK(filter->rowConditions().isEmpty() && (changes == 2));
                CHECK(filter->rowCount() == RowCount);
                CHECK(chipDrop(*view, picked.conditionLabel()) == nullptr);

                filter->addRowCondition(picked);
                LogFilterChips* chips{ view->findChild<LogFilterChips*>() };
                CHECK(chips != nullptr);
                if (chips != nullptr)
                {
                    emit chips->signalClearAll();
                    QApplication::processEvents();
                }

                CHECK(filter->rowConditions().isEmpty() && (filter->rowCount() == RowCount));
                filter->removeRowCondition(picked);
                CHECK(changes == 4);

                std::printf("[copy] a copied row is the row picked in the table, also when a filter hides rows above it\n");
                picked.ids = QSet<uint32_t>{ ids[1], ids[3] };
                filter->addRowCondition(picked);
                CHECK(filter->rowCount() == 2);
                table.selectRow(1);
                QGuiApplication::clipboard()->clear();
                const bool copied{ LusanTest::chooseInRowMenu(table, 1, [](const QAction& action) { return action.shortcut() == QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C); }) };
                CHECK(copied);
                CHECK(QGuiApplication::clipboard()->text().contains(QStringLiteral("Enter -->")));
                filter->removeRowCondition(picked);
            }

            std::printf("[hit map] the marks of rows have a lane of their own, and a shared line shows the heavier mark\n");
            LogHitMap* map{ view->findChild<LogHitMap*>() };
            CHECK(map != nullptr);
            if (map != nullptr)
            {
                table.setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOn);
                QApplication::processEvents();
                const QColor red(200, 30, 30);
                const QColor blue(30, 30, 200);
                const int shown{ table.model()->rowCount() };
                const int lane{ (static_cast<int>(map->width() * 0.4) + static_cast<int>(map->width() * 0.7)) / 2 };
                const auto pixel = [map](int x, int y) { return QColor(LusanTest::pictureOf(*map).pixel(x, y)); };

                CHECK((map->height() > shown) && (shown == RowCount));
                view->setRowMarks(LogHitMap::RowMarks{ { ids[2], LogHitMap::sRowMark{ red, 1 } } });
                const int line{ (2 * map->height()) / shown };
                CHECK(pixel(lane, line) == red);
                CHECK(pixel(0, line) != red);
                CHECK(pixel(map->width() - 1, line) != red);

                // Three lines for five rows put the rows 2 and 3 on the same line.
                map->resize(map->width(), 3);
                view->setRowMarks(LogHitMap::RowMarks{ { ids[2], LogHitMap::sRowMark{ red, 1 } }, { ids[3], LogHitMap::sRowMark{ blue, 2 } } });
                CHECK(pixel(lane, 1) == blue);
                view->setRowMarks(LogHitMap::RowMarks{ { ids[2], LogHitMap::sRowMark{ red, 3 } }, { ids[3], LogHitMap::sRowMark{ blue, 2 } } });
                CHECK(pixel(lane, 1) == red);

                view->setRowMarks(LogHitMap::RowMarks{ });
                CHECK((pixel(lane, 1) != red) && (pixel(lane, 1) != blue));
            }

            closeLog(*view);
        }
    }

    std::printf("[extension] an extension that shows the markers itself turns the flag and the tooltip off\n");
    {
        MarkerExtension extension;
        LusanExtensions::registerExtension(extension);
        LusanExtensions::initialize(app);
        CHECK(LusanExtensions::showsLogMarkers());

        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            const LoggingModelBase& model{ *view->getLoggingModel() };
            for (int row = 0; row < RowCount; ++row)
            {
                CHECK(model.index(row, 0).data(LoggingModelBase::MarkerRole).isValid() == false);
            }

            CHECK(railTip(model, 1).contains(QStringLiteral("Second retry")) == false);
            CHECK(flagColor(*view->getLoggingTable(), 4) != NELogPalette::markerColor(areg::LogPriority::PrioMarkerError));
            closeLog(*view);
        }

        LusanExtensions::shutdown();
        LusanExtensions::unregisterExtension(extension);
        CHECK(LusanExtensions::showsLogMarkers() == false);
    }

    std::printf("[child rows] an extension places rows under a log row of a log window, a filter shows them with the row, a copy takes them along\n");
    {
        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            LoggingModelBase& model{ *view->getLoggingModel() };
            LogTableView& table{ *qobject_cast<LogTableView*>(view->getLoggingTable()) };
            LogViewerFilter* filter{ qobject_cast<LogViewerFilter*>(qobject_cast<QAbstractProxyModel*>(table.model())->sourceModel()) };
            const int source{ model.findRowOfId(ids[2]) };
            const int row{ table.rowOfId(ids[2]) };
            const int message{ model.fromColumnToIndex(LoggingModelBase::eColumn::LogColumnMessage) };
            const int priority{ model.fromColumnToIndex(LoggingModelBase::eColumn::LogColumnPriority) };
            NoteRows notes;
            notes.mRowId = ids[2];
            model.addChildRows(notes);
            CHECK(table.model()->rowCount() == RowCount + 2);
            CHECK(view->childRowsShown());
            CHECK(table.rowOfId(ids[2]) == row);
            CHECK((table.rowIdAt(row + 1) == ids[2]) && (table.rowIdAt(row + 2) == ids[2]));
            CHECK((table.childIdAt(row) == 0u) && (table.childIdAt(row + 1) == 1u) && (table.childIdAt(row + 2) == 2u));
            CHECK(table.rowIdAt(row + 3) == ids[3]);
            CHECK(table.model()->index(row + 1, message).data().toString() == QStringLiteral("first note"));
            CHECK(table.model()->index(row + 2, priority).data().toString() == QStringLiteral("Note"));

            CHECK(view->rowsText({ source, source + 1 }, false) == QStringLiteral("line\n    Note  first note\n    Note  second note\nline"));
            CHECK(view->rowsText({ source, source + 1 }, false, false) == QStringLiteral("line\nline"));

            // A row with its own copy text is copied with that text, the other rows with their cells.
            notes.mCopyText = QStringLiteral("[Note] second note, written by the extension");
            CHECK(view->rowsText({ source, source + 1 }, false) == QStringLiteral("line\n    Note  first note\n    [Note] second note, written by the extension\nline"));
            CHECK(model.index(source, message).data(LoggingModelBase::CopyTextRole).isValid() == false);
            CHECK(table.model()->index(row + 2, message).data().toString() == QStringLiteral("second note"));
            notes.mCopyText.clear();

            // The scrollbar marks sit where the table draws the rows, child rows counted.
            LogHitMap* map{ view->findChild<LogHitMap*>() };
            CHECK(map != nullptr);
            if (map != nullptr)
            {
                table.setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOn);
                QApplication::processEvents();
                const QColor red(200, 30, 30);
                const int lane{ (static_cast<int>(map->width() * 0.4) + static_cast<int>(map->width() * 0.7)) / 2 };
                const auto pixel = [map](int x, int y) { return QColor(LusanTest::pictureOf(*map).pixel(x, y)); };
                const auto lineOf = [map, &table](int drawn) { return (drawn * map->height()) / table.model()->rowCount(); };
                const int logLine{ (model.findRowOfId(ids[3]) * map->height()) / RowCount };
                view->setRowMarks(LogHitMap::RowMarks{ { ids[3], LogHitMap::sRowMark{ red, 1 } } });
                CHECK(map->height() > 4 * RowCount);
                CHECK(pixel(lane, lineOf(table.rowOfId(ids[3]))) == red);
                CHECK(pixel(lane, logLine) != red);

                view->setChildRowsShown(false);
                LusanTest::waitFor([&]() { return pixel(lane, logLine) == red; });
                CHECK(pixel(lane, logLine) == red);
                view->setChildRowsShown(true);
                LusanTest::waitFor([&]() { return pixel(lane, logLine) != red; });
                CHECK(pixel(lane, lineOf(table.rowOfId(ids[3]))) == red);
                view->setRowMarks(LogHitMap::RowMarks{ });
            }

            // A copy takes the rows the reader selected, a child row indented.
            table.selectRow(row);
            QGuiApplication::clipboard()->clear();
            CHECK(LusanTest::chooseInRowMenu(table, row, [](const QAction& action) { return action.shortcut() == QKeySequence(QKeySequence::Copy); }));
            CHECK(QGuiApplication::clipboard()->text() == QStringLiteral("line"));
            table.selectionModel()->select(QItemSelection(table.model()->index(row, 0), table.model()->index(row + 2, 0)), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
            CHECK(view->selectionText(false) == QStringLiteral("line\n    Note  first note\n    Note  second note"));

            // A child row has no visibility of its own: it goes and comes back with its log row.
            if (filter != nullptr)
            {
                IdCondition refused;
                refused.ids = QSet<uint32_t>{ ids[1], ids[3] };
                filter->addRowCondition(refused);
                CHECK(table.model()->rowCount() == 2);
                refused.ids.insert(ids[2]);
                filter->refreshRowConditions();
                CHECK(table.model()->rowCount() == 5);
                CHECK(table.childIdAt(table.rowOfId(ids[2]) + 2) == 2u);
                filter->removeRowCondition(refused);
                CHECK(table.model()->rowCount() == RowCount + 2);
            }

            // Hiding the child rows keeps the current log row current.
            table.setCurrentIndex(table.model()->index(table.rowOfId(ids[3]), 0));
            view->setChildRowsShown(false);
            CHECK(view->childRowsShown() == false);
            CHECK(table.model()->rowCount() == RowCount);
            CHECK(table.rowIdAt(table.currentIndex().row()) == ids[3]);
            CHECK(view->rowsText({ source }, false) == QStringLiteral("line"));
            view->setChildRowsShown(true);
            CHECK(table.model()->rowCount() == RowCount + 2);
            CHECK(table.rowIdAt(table.currentIndex().row()) == ids[3]);

            model.removeChildRows(notes);
            CHECK(table.model()->rowCount() == RowCount);
            closeLog(*view);
        }
    }

    std::printf("[search] the search finds the phrase in child rows too, in the order of the table, and the scrollbar marks name them\n");
    {
        const QStringList texts{ QStringLiteral("alpha"), QStringLiteral("beta note"), QStringLiteral("gamma")
                               , QStringLiteral("delta"), QStringLiteral("epsilon note"), QStringLiteral("zeta") };
        const QString searchPath{ dir.filePath(QStringLiteral("search.sqlog")) };
        CHECK(writeLogFile(searchPath, static_cast<int>(texts.size()), texts));
        OfflineLogViewer* view{ openLog(window, searchPath, static_cast<int>(texts.size()) + 1) };
        CHECK(view != nullptr);
        LogSessionBar* bar{ view != nullptr ? view->getSessionBar() : nullptr };
        SearchLineEdit* phrase{ bar != nullptr ? bar->ctrlSearch() : nullptr };
        CHECK(phrase != nullptr);
        if ((view != nullptr) && (phrase != nullptr))
        {
            LoggingModelBase& model{ *view->getLoggingModel() };
            LogTableView& table{ *qobject_cast<LogTableView*>(view->getLoggingTable()) };
            LogViewerFilter* filter{ qobject_cast<LogViewerFilter*>(qobject_cast<QAbstractProxyModel*>(table.model())->sourceModel()) };
            const int message{ model.fromColumnToIndex(LoggingModelBase::eColumn::LogColumnMessage) };
            const auto idOf = [&model](const QString& text) {
                        for (int row = 0; row < model.rowCount(); ++row)
                        {
                            const areg::LogEntry* entry{ model.getLogData(row) };
                            if ((entry != nullptr) && (QString::fromUtf8(entry->logMessage) == text))
                                return model.getRowId(row);
                        }

                        return 0u;
                    };
            const uint32_t beta{ idOf(texts[1]) };
            const uint32_t gamma{ idOf(texts[2]) };
            const uint32_t epsilon{ idOf(texts[4]) };
            NoteRows notes;
            notes.mRowId = gamma;
            model.addChildRows(notes);

            using Place = QPair<uint32_t, uint32_t>;
            const auto place = [&table]() { const int row{ table.currentIndex().row() }; return Place(table.rowIdAt(row), table.childIdAt(row)); };
            const auto find = [phrase]() {
                        emit phrase->signalSearchText(phrase->text(), false, false, false, phrase->isBackwardChecked());
                        QApplication::processEvents();
                    };
            const auto search = [phrase](const QString& text) {
                        phrase->setText(QString());
                        phrase->setText(text);
                        QApplication::processEvents();
                    };

            // Forward: the log row, then its child rows, then the next log row.
            table.setCurrentIndex(table.model()->index(0, 0));
            search(QStringLiteral("note"));
            find();
            CHECK(place() == Place(beta, 0u));
            find();
            CHECK(place() == Place(gamma, 1u));

            // The phrase is marked in the child row it was found in, and not in the other one.
            const QImage shot{ LusanTest::pictureOf(*table.viewport()) };
            const QRgb marked{ NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHit).rgb() };
            const auto painted = [&table, &shot, marked, message](int row) {
                        const QRect cell{ table.visualRect(table.model()->index(row, message)) };
                        for (int y = cell.top(); y <= cell.bottom(); ++y)
                        {
                            for (int x = cell.left(); x < cell.right(); ++x)
                            {
                                if (shot.valid(x, y) && (QColor(shot.pixel(x, y)).rgb() == marked))
                                    return true;
                            }
                        }

                        return false;
                    };

            CHECK(painted(table.currentIndex().row()));
            CHECK(painted(table.currentIndex().row() + 1) == false);
            find();
            CHECK(place() == Place(gamma, 2u));
            find();
            CHECK(place() == Place(epsilon, 0u));

            // Backward: the child rows of a log row come before it.
            table.setCurrentIndex(table.model()->index(table.model()->rowCount() - 1, 0));
            phrase->buttonSearchBackward()->setChecked(true);
            search(QStringLiteral("note"));
            find();
            CHECK(place() == Place(epsilon, 0u));
            find();
            CHECK(place() == Place(gamma, 2u));
            find();
            CHECK(place() == Place(gamma, 1u));
            find();
            CHECK(place() == Place(beta, 0u));
            phrase->buttonSearchBackward()->setChecked(false);

            // F3 in the table goes to the next hit and Shift+F3 to the one before, around the ends.
            const auto step = [&table](Qt::KeyboardModifiers modifiers) {
                        QKeyEvent press(QEvent::KeyPress, Qt::Key_F3, modifiers);
                        QApplication::sendEvent(&table, &press);
                        QApplication::processEvents();
                    };
            table.setCurrentIndex(table.model()->index(0, 0));
            search(QStringLiteral("note"));
            for (const Place& hit : { Place(beta, 0u), Place(gamma, 1u), Place(gamma, 2u), Place(epsilon, 0u), Place(beta, 0u), Place(gamma, 1u) })
            {
                step(Qt::NoModifier);
                CHECK(place() == hit);
            }

            for (const Place& hit : { Place(beta, 0u), Place(epsilon, 0u), Place(gamma, 2u) })
            {
                step(Qt::ShiftModifier);
                CHECK(place() == hit);
            }

            // The search goes on from a row picked in between.
            table.setCurrentIndex(table.model()->index(table.rowOfId(epsilon) + 1, 0));
            step(Qt::NoModifier);
            CHECK(place() == Place(beta, 0u));

            // The same keys in the search field.
            QKeyEvent back(QEvent::KeyPress, Qt::Key_F3, Qt::ShiftModifier);
            QApplication::sendEvent(phrase, &back);
            QApplication::processEvents();
            CHECK(place() == Place(epsilon, 0u));

            // A phrase with a single hit stays on it.
            search(QStringLiteral("second note"));
            step(Qt::NoModifier);
            CHECK(place() == Place(gamma, 2u));
            step(Qt::NoModifier);
            CHECK(place() == Place(gamma, 2u));
            step(Qt::ShiftModifier);
            CHECK(place() == Place(gamma, 2u));

            // The scope panel shares no key with a command that runs while a log is open.
            CHECK(LusanTest::commandsByKey(window.getNaviOfflineScopes(), false).contains(QStringLiteral("Ctrl+Shift+N")));
            CHECK(LusanTest::overlappingKeys(window, window.getNaviOfflineScopes()).isEmpty());
            CHECK(LusanTest::sharedKeys(window).isEmpty());

            // Child rows the table does not draw are not searched.
            view->setChildRowsShown(false);
            table.setCurrentIndex(table.model()->index(0, 0));
            search(QStringLiteral("first note"));
            find();
            CHECK(table.currentIndex().row() == 0);
            view->setChildRowsShown(true);
            find();
            CHECK(place() == Place(gamma, 1u));

            // Every row the window holds: a child row under a row a filter hides is drawn with its row.
            IdCondition kept;
            for (int row = 0; row < model.rowCount(); ++row)
            {
                kept.ids.insert(model.getRowId(row));
            }

            kept.ids.remove(gamma);
            filter->addRowCondition(kept);
            QApplication::processEvents();
            CHECK(table.rowOfId(gamma) < 0);
            bar->ctrlSearchScope()->setChecked(true);
            table.setCurrentIndex(table.model()->index(0, 0));
            search(QStringLiteral("second note"));
            find();
            CHECK(place() == Place(gamma, 2u));

            // The same with F3, through a hit on a row that the filter hides.
            table.setCurrentIndex(table.model()->index(0, 0));
            search(QStringLiteral("note"));
            for (const Place& hit : { Place(beta, 0u), Place(gamma, 1u), Place(gamma, 2u), Place(epsilon, 0u) })
            {
                step(Qt::NoModifier);
                CHECK(place() == hit);
            }

            step(Qt::ShiftModifier);
            CHECK(place() == Place(gamma, 2u));
            bar->ctrlSearchScope()->setChecked(false);
            filter->removeRowCondition(kept);
            QApplication::processEvents();

            // The rows the table shows, with a filter on: the scrollbar marks sit on the drawn hits.
            kept.ids.insert(gamma);
            kept.ids.remove(idOf(texts[0]));
            kept.ids.remove(beta);
            filter->addRowCondition(kept);
            table.setVerticalScrollBarPolicy(Qt::ScrollBarPolicy::ScrollBarAlwaysOn);
            QApplication::processEvents();
            LogHitMap* map{ view->findChild<LogHitMap*>() };
            CHECK(map != nullptr);
            if (map != nullptr)
            {
                table.setCurrentIndex(table.model()->index(0, 0));
                search(QStringLiteral("note"));
                find();
                CHECK(place() == Place(gamma, 1u));
                const int drawn{ table.model()->rowCount() };
                const auto lineOf = [map, drawn](int row) { return (row * map->height()) / drawn; };
                const auto hitAt = [map](int line) {
                            const QColor hit{ map->palette().color(QPalette::ColorRole::Highlight) };
                            const QColor color(LusanTest::pictureOf(*map).pixel(map->width() - 1, line));
                            return (color.rgb() == hit.rgb()) || (color.rgb() == hit.darker(130).rgb());
                        };
                CHECK(map->height() > 4 * drawn);
                CHECK(hitAt(lineOf(table.rowOfId(gamma) + 1)));
                CHECK(hitAt(lineOf(table.rowOfId(gamma) + 2)));
                CHECK(hitAt(lineOf(table.rowOfId(epsilon))));
                CHECK(hitAt(lineOf(table.rowOfId(gamma))) == false);
                CHECK(hitAt(lineOf(table.rowOfId(idOf(texts[3])))) == false);
            }

            filter->removeRowCondition(kept);
            model.removeChildRows(notes);
            closeLog(*view);
        }
    }

    std::printf("[scope output] the Scope Output table finds its rows by id, shows the child rows under them, copies and hides them with their rows\n");
    {
        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            LoggingModelBase& model{ *view->getLoggingModel() };
            ScopeOutputViewer& scope{ window.getOutputScopeLogs() };
            scope.bindWindow(*view);
            scope.analyzeRows(&model, QList<int>{ model.findRowOfId(ids[1]), model.findRowOfId(ids[2]) });
            LogTableView* table{ scope.findChild<LogTableView*>(QStringLiteral("logTable")) };
            CHECK(table != nullptr);
            if (table != nullptr)
            {
                CHECK(table->rowOfId(ids[1]) == 0);
                CHECK(table->rowOfId(ids[2]) == 1);
                CHECK(table->rowOfId(ids[3]) == -1);
                CHECK(table->rowOfId(0u) == -1);

                // The scope buttons follow the current row: no next on the last row, no previous on the first.
                const QToolButton* next{ scope.findChild<QToolButton*>(QStringLiteral("toolScopeNext")) };
                const QToolButton* prev{ scope.findChild<QToolButton*>(QStringLiteral("toolScopePrev")) };
                CHECK((next != nullptr) && (prev != nullptr));
                if ((next != nullptr) && (prev != nullptr))
                {
                    table->selectionModel()->setCurrentIndex(table->model()->index(1, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    CHECK((next->isEnabled() == false) && prev->isEnabled());
                    table->selectionModel()->setCurrentIndex(table->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    CHECK(next->isEnabled() && (prev->isEnabled() == false));
                }

                NoteRows notes;
                notes.mRowId = ids[2];
                model.addChildRows(notes);
                CHECK(table->model()->rowCount() == 4);
                CHECK((table->childIdAt(2) == 1u) && (table->childIdAt(3) == 2u));

                // A child row stands for its log row for the scope buttons.
                if ((next != nullptr) && (prev != nullptr))
                {
                    table->selectionModel()->setCurrentIndex(table->model()->index(3, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                    CHECK((next->isEnabled() == false) && prev->isEnabled());
                }

                table->selectionModel()->select(QItemSelection(table->model()->index(1, 0), table->model()->index(3, 0)), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
                QGuiApplication::clipboard()->clear();
                CHECK(LusanTest::chooseInRowMenu(*table, 1, [](const QAction& action) { return action.shortcut() == QKeySequence(QKeySequence::Copy); }));
                CHECK(QGuiApplication::clipboard()->text() == QStringLiteral("line\n    first note\n    second note\n"));

                scope.setChildRowsShown(false);
                CHECK(table->model()->rowCount() == 2);
                scope.setChildRowsShown(true);
                CHECK(table->model()->rowCount() == 4);

                // Hiding a child row hides its log row, and the child rows go with it.
                scope.hideRows(QList<int>{ 2 });
                CHECK(table->model()->rowCount() == 1);
                CHECK(table->rowIdAt(0) == ids[1]);
                model.removeChildRows(notes);
            }

            closeLog(*view);
        }
    }

    std::printf("[long log] a row shown by its id right after a filter let thousands of rows back in is scrolled into view\n");
    {
        constexpr int Many{ 3000 };
        const QString longPath{ dir.filePath(QStringLiteral("long.sqlog")) };
        CHECK(writeLogFile(longPath, Many));
        OfflineLogViewer* view{ openLog(window, longPath, Many + 1) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            LogTableView& table{ *qobject_cast<LogTableView*>(view->getLoggingTable()) };
            LogViewerFilter* filter{ qobject_cast<LogViewerFilter*>(qobject_cast<QAbstractProxyModel*>(table.model())->sourceModel()) };
            const uint32_t middle{ view->getLoggingModel()->getRowId(Many / 2) };
            CHECK((filter != nullptr) && (middle != 0u));
            if (filter != nullptr)
            {
                // The row is current before the filter and stays current through it, as when the reader works on it.
                CHECK(view->showLogRow(middle));
                IdCondition picked;
                picked.ids = QSet<uint32_t>{ view->getLoggingModel()->getRowId(10), middle };
                filter->addRowCondition(picked);
                CHECK(table.model()->rowCount() == 2);
                CHECK(table.rowIdAt(table.currentIndex().row()) == middle);
                filter->removeRowCondition(picked);
                CHECK(view->showLogRow(middle));
                CHECK(table.model()->rowCount() == Many + 1);
                CHECK(table.rowIdAt(table.currentIndex().row()) == middle);
                CHECK(table.verticalScrollBar()->value() > 0);
                CHECK(table.viewport()->rect().intersects(table.visualRect(table.currentIndex())));
            }

            closeLog(*view);
        }
    }

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
