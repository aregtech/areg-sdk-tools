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
 *  \copyright   (c) 2023-2026 Aregtech (Artak Avetyan).
 *  \file        tests/log/LogColumnTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The columns an extension adds to the log tables: ids, names, default place,
 *               saved layout, cell data, painting, mouse and the column menu. A saved layout
 *               names every column, so a column added later takes its default place.
 *
 *  Usage: lusan_log_column_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/data/common/WorkspaceEntry.hpp"
#include "lusan/model/log/IELogColumn.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "lusan/view/log/LogTableHeader.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"

#include "tests/common/MenuTestEnv.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <QApplication>
#include <QBrush>
#include <QColor>
#include <QFontDatabase>
#include <QFontInfo>
#include <QFontMetrics>
#include <QImage>
#include <QLabel>
#include <QMouseEvent>
#include <QPainter>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolButton>
#include <QXmlStreamReader>
#include <QXmlStreamWriter>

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

    using eColumn = LoggingModelBase::eColumn;
    using Columns = QList<LoggingModelBase::eColumn>;

    //!< The number of logs in the test file.
    constexpr int   LogCount    { 3 };

    //!< The rows a log window shows for the file: the line that reports the process, and the logs.
    constexpr int   RowCount    { LogCount + 1 };

    //!< A column that records what the table asks of it.
    class TestColumn : public IELogColumn
    {
    public:
        TestColumn(const QString& key, const QString& title, const QString& name, int width, bool shown, eColumn after)
            : mKey  (key)
            , mTitle(title)
            , mName (name)
            , mWidth(width)
            , mShown(shown)
            , mAfter(after)
        {
        }

        QString columnKey() const override
        {
            return mKey;
        }

        QString columnTitle() const override
        {
            return mTitle;
        }

        QString columnName() const override
        {
            return mName;
        }

        int columnWidth() const override
        {
            return mWidth;
        }

        bool isShownByDefault() const override
        {
            return mShown;
        }

        eColumn placedAfter() const override
        {
            return mAfter;
        }

        QVariant cellData(const LoggingModelBase& model, int row, uint32_t rowId, int role) const override
        {
            mMatching = mMatching && (model.getRowId(row) == rowId) && (model.getLogData(static_cast<uint32_t>(row)) != nullptr);
            if (role == Qt::ItemDataRole::DisplayRole)
                return QStringLiteral("%1:%2").arg(mTitle).arg(rowId);
            else if (role == Qt::ItemDataRole::ToolTipRole)
                return QStringLiteral("tip %1").arg(rowId);

            return QVariant();
        }

        bool paintsCells() const override
        {
            return mPaint.isValid();
        }

        void paintCell(QPainter& painter, const QStyleOptionViewItem& option, const LoggingModelBase& model, int row, uint32_t rowId) const override
        {
            mMatching = mMatching && (model.getRowId(row) == rowId);
            mPainted.append(rowId);
            painter.fillRect(option.rect.adjusted(2, 2, -2, -2), mPaint);
        }

        bool cellPressed(const LoggingModelBase& model, int row, uint32_t rowId, const QPoint& /*pos*/, const QRect& cell) override
        {
            mMatching = mMatching && (model.getRowId(row) == rowId);
            mPressed.append(rowId);
            mPressedCell = cell;
            return true;
        }

        QString                 mKey;
        QString                 mTitle;
        QString                 mName;
        int                     mWidth;
        bool                    mShown;
        eColumn                 mAfter;
        QColor                  mPaint      { };
        mutable bool            mMatching   { true };
        mutable QList<uint32_t> mPainted    { };
        QList<uint32_t>         mPressed    { };
        QRect                   mPressedCell{ };
    };

    //!< A message with short words, a long one and a line break.
    constexpr char MessageText[]{ "line one and averylongsingleword to wrap\nnext line" };

    //!< Tells whether the letters of a font change their shape where a mark begins, as in handwriting.
    bool joinsLetters(const QFont& font, const QList<QTextLayout::FormatRange>& marks)
    {
        const auto drawnWith{ [&font](const QList<QTextLayout::FormatRange>& formats) {
                QImage result(QFontMetrics(font).horizontalAdvance(QString::fromLatin1(MessageText)) + 40, QFontMetrics(font).height() * 2, QImage::Format::Format_RGB32);
                result.fill(Qt::GlobalColor::white);
                QTextLayout layout(QString::fromLatin1(MessageText).section(QChar('\n'), 0, 0), font);
                layout.setFormats(formats);
                layout.beginLayout();
                layout.createLine().setLineWidth(result.width());
                layout.endLayout();
                QPainter painter(&result);
                layout.draw(&painter, QPointF(10, 5));
                return result;
            } };
        return (drawnWith(marks) != drawnWith({ }));
    }

    //!< Writes a log file with one process and a few logs.
    bool writeLogFile(const QString& path)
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

        for (int i = 0; i < LogCount; ++i)
        {
            areg::LogEntry entry{ };
            entry.logMsgType     = areg::LogMessageType::MessageText;
            entry.logMessagePrio = areg::LogPriority::PrioInfo;
            entry.logDataType    = areg::LogDataType::Remote;
            entry.logCookie      = Process;
            entry.logModuleId    = Process;
            entry.logThreadId    = 2u;
            entry.logTimestamp   = 1000 + i;
            entry.logReceived    = 1000 + i;
            entry.logMessageLen  = static_cast<uint32_t>(sizeof(MessageText) - 1);
            entry.logModuleLen   = 3u;
            entry.logThreadLen   = 6u;
            std::memcpy(entry.logMessage, MessageText, sizeof(MessageText));
            std::memcpy(entry.logModule , "app"   , 4);
            std::memcpy(entry.logThread , "worker", 7);
            db.log_message(entry);
        }

        db.commit(true);
        db.disconnect();
        return true;
    }

    //!< Opens the log file in the main window and waits until its rows are shown.
    OfflineLogViewer* openLog(MdiMainWindow& window, const QString& path)
    {
        window.openFile(path);
        OfflineLogViewer* view{ nullptr };
        LusanTest::waitFor([&]() { view = window.findChild<OfflineLogViewer*>(); return (view != nullptr) && (view->getLoggingModel()->rowCount() == RowCount); });
        return view;
    }

    //!< Closes the log window, which saves its layout.
    void closeLog(OfflineLogViewer& view)
    {
        view.setModified(false);
        view.parentWidget()->close();
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
    }

    WorkspaceEntry::sLogColumn savedColumn(const char* key, int width, bool shown)
    {
        WorkspaceEntry::sLogColumn column;
        column.key   = QString::fromLatin1(key);
        column.width = width;
        column.shown = shown;
        return column;
    }

    void press(QTableView& table, const QPoint& pos)
    {
        QWidget* port{ table.viewport() };
        for (QEvent::Type type : { QEvent::Type::MouseButtonPress, QEvent::Type::MouseButtonRelease })
        {
            QMouseEvent event(type, QPointF(pos), QPointF(port->mapToGlobal(pos))
                             , Qt::MouseButton::LeftButton
                             , (type == QEvent::Type::MouseButtonRelease) ? Qt::MouseButton::NoButton : Qt::MouseButton::LeftButton
                             , Qt::KeyboardModifier::NoModifier);
            QApplication::sendEvent(port, &event);
        }
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);

    const Columns fixedDefaults{ eColumn::LogColumnRail, eColumn::LogColumnSourceId, eColumn::LogColumnPriority
                               , eColumn::LogColumnThreadId, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };

    std::printf("[registry] without an extension the columns are the ones of the application\n");
    {
        CHECK(LoggingModelBase::extensionColumnCount() == 0);
        CHECK(LoggingModelBase::allColumns().size() == static_cast<int>(eColumn::LogColumnCount));
        CHECK(LoggingModelBase::getDefaultColumns() == fixedDefaults);
        CHECK(LoggingModelBase::getExtensionColumn(eColumn::LogColumnExtensionFirst) == nullptr);
    }

    TestColumn marks(QStringLiteral("test.marks"), QStringLiteral("Mk"), QStringLiteral("Marks"), 26, true, eColumn::LogColumnPriority);
    TestColumn notes(QStringLiteral("test.notes"), QStringLiteral("Nt"), QStringLiteral("Notes"), 90, false, eColumn::LogColumnTimestamp);
    TestColumn lane (QStringLiteral("test.lane") , QStringLiteral("Ln"), QStringLiteral("Lane") , 40, true, eColumn::LogColumnPriority);
    TestColumn twin (QStringLiteral("test.marks"), QStringLiteral("Tw"), QStringLiteral("Twin") , 10, true, eColumn::LogColumnRail);
    TestColumn fixed(QStringLiteral("message")   , QStringLiteral("Fx"), QStringLiteral("Fixed"), 10, true, eColumn::LogColumnRail);
    TestColumn blank(QString()                   , QStringLiteral("Bl"), QStringLiteral("Blank"), 10, true, eColumn::LogColumnRail);

    const eColumn idMarks{ LoggingModelBase::addExtensionColumn(marks) };
    const eColumn idNotes{ LoggingModelBase::addExtensionColumn(notes) };
    const eColumn idLane { LoggingModelBase::addExtensionColumn(lane) };

    std::printf("[registry] a column gets an id from the reserved range, a taken or empty key none\n");
    {
        CHECK(idMarks == eColumn::LogColumnExtensionFirst);
        CHECK(static_cast<int>(idNotes) == static_cast<int>(eColumn::LogColumnExtensionFirst) + 1);
        CHECK(static_cast<int>(idLane) == static_cast<int>(eColumn::LogColumnExtensionFirst) + 2);
        CHECK(LoggingModelBase::addExtensionColumn(twin) == eColumn::LogColumnInvalid);
        CHECK(LoggingModelBase::addExtensionColumn(fixed) == eColumn::LogColumnInvalid);
        CHECK(LoggingModelBase::addExtensionColumn(blank) == eColumn::LogColumnInvalid);
        CHECK(LoggingModelBase::extensionColumnCount() == 3);
        CHECK(LoggingModelBase::isExtensionColumn(idMarks));
        CHECK(LoggingModelBase::isExtensionColumn(eColumn::LogColumnMessage) == false);
        CHECK(LoggingModelBase::allColumns().size() == static_cast<int>(eColumn::LogColumnCount) + 3);
        CHECK(LoggingModelBase::allColumns().last() == idLane);
    }

    std::printf("[names] the key, the header, the name and the width come from the column\n");
    {
        CHECK(LoggingModelBase::getColumnKey(idMarks) == QStringLiteral("test.marks"));
        CHECK(LoggingModelBase::getColumnByKey(QStringLiteral("test.notes")) == idNotes);
        CHECK(LoggingModelBase::getColumnByKey(QStringLiteral("test.gone")) == eColumn::LogColumnInvalid);
        CHECK(LoggingModelBase::getColumnTitle(idMarks) == QStringLiteral("Mk"));
        CHECK(LoggingModelBase::getColumnName(idMarks) == QStringLiteral("Marks"));
        CHECK(LoggingModelBase::getColumnWidth(idNotes) == 90);
        CHECK(LoggingModelBase::getColumnName(eColumn::LogColumnMessage) == LoggingModelBase::getColumnTitle(eColumn::LogColumnMessage));
    }

    std::printf("[layout] a column shown by default stands after its column, in the order added\n");
    {
        const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnSourceId, eColumn::LogColumnPriority, idMarks, idLane
                              , eColumn::LogColumnThreadId, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::getDefaultColumns() == expected);
    }

    std::printf("[layout] a saved layout keeps known columns and drops unknown ones\n");
    {
        const Columns saved{ eColumn::LogColumnTimestamp, idNotes, static_cast<eColumn>(static_cast<int>(eColumn::LogColumnExtensionFirst) + 9), idMarks };
        const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnTimestamp, idNotes, idMarks, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::shapeColumns(saved) == expected);
    }

    std::printf("[layout] a column shown later goes after its column, or where that column would be\n");
    {
        const Columns withTime{ eColumn::LogColumnRail, eColumn::LogColumnPriority, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::placeOfColumn(withTime, idNotes) == 3);
        const Columns noTime{ eColumn::LogColumnRail, eColumn::LogColumnSourceId, eColumn::LogColumnPriority, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::placeOfColumn(noTime, idNotes) == 3);
        const Columns onlyMessage{ eColumn::LogColumnRail, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::placeOfColumn(onlyMessage, idMarks) == 1);
    }

    std::printf("[layout] a saved layout gets the columns shown by default that it does not name\n");
    {
        const Columns saved{ eColumn::LogColumnRail, eColumn::LogColumnPriority, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
        const QStringList named{ QStringLiteral("rail"), QStringLiteral("priority"), QStringLiteral("timestamp"), QStringLiteral("message")
                               , QStringLiteral("sourceId"), QStringLiteral("threadId"), QStringLiteral("test.lane") };
        const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnPriority, idMarks, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
        CHECK(LoggingModelBase::withNewColumns(saved, named) == expected);
        CHECK(LoggingModelBase::withNewColumns(saved, named + QStringList{ QStringLiteral("test.marks") }) == saved);
    }

    QTemporaryDir dir;
    const QString path{ dir.filePath(QStringLiteral("columns.sqlog")) };
    CHECK(writeLogFile(path));

    {
        MdiMainWindow window;
        window.resize(LusanTest::roomFor(1400, 900));
        window.show();
        QApplication::processEvents();

        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        LoggingModelBase* model{ view != nullptr ? view->getLoggingModel() : nullptr };
        QTableView* table{ view != nullptr ? view->getLoggingTable() : nullptr };
        CHECK((model != nullptr) && (model->rowCount() == RowCount));

        if ((model != nullptr) && (table != nullptr) && (model->rowCount() == RowCount))
        {
            view->resize(LusanTest::roomFor(1300, 700));
            QApplication::processEvents();
            const int colMarks{ model->fromColumnToIndex(idMarks) };
            const int colLane { model->fromColumnToIndex(idLane) };
            const int colText { model->fromColumnToIndex(eColumn::LogColumnMessage) };

            std::printf("[model] a log window shows the columns shown by default\n");
            {
                CHECK(model->getActiveColumns() == LoggingModelBase::getDefaultColumns());
                CHECK(colMarks > 0);
                CHECK(model->fromColumnToIndex(idNotes) < 0);
            }

            std::printf("[model] the header and the cells come from the column, the row colours from the row\n");
            {
                CHECK(model->headerData(colMarks, Qt::Orientation::Horizontal, Qt::ItemDataRole::DisplayRole).toString() == QStringLiteral("Mk"));
                CHECK(model->headerData(colMarks, Qt::Orientation::Horizontal, Qt::ItemDataRole::ToolTipRole).toString() == QStringLiteral("Marks"));
                CHECK(model->headerData(colMarks, Qt::Orientation::Horizontal, Qt::ItemDataRole::SizeHintRole).toSize().width() == 26);
                CHECK(model->headerData(colText, Qt::Orientation::Horizontal, Qt::ItemDataRole::ToolTipRole).isValid() == false);

                for (int row = 0; row < RowCount; ++row)
                {
                    const uint32_t rowId{ model->getRowId(row) };
                    CHECK(rowId != 0u);
                    CHECK(model->index(row, colMarks).data().toString() == QStringLiteral("Mk:%1").arg(rowId));
                    CHECK(model->index(row, colMarks).data(Qt::ItemDataRole::ToolTipRole).toString() == QStringLiteral("tip %1").arg(rowId));
                    CHECK(model->index(row, colMarks).data(Qt::ItemDataRole::DecorationRole).isValid() == false);
                    CHECK(model->index(row, colMarks).data(Qt::ItemDataRole::BackgroundRole) == model->index(row, colText).data(Qt::ItemDataRole::BackgroundRole));
                    CHECK(model->index(row, colMarks).data(Qt::ItemDataRole::ForegroundRole) == model->index(row, colText).data(Qt::ItemDataRole::ForegroundRole));
                    CHECK(model->index(row, colMarks).data(LoggingModelBase::RowIdRole).toUInt() == rowId);
                    CHECK(table->model()->index(row, colMarks).data().toString() == QStringLiteral("Mk:%1").arg(rowId));
                }

                CHECK(marks.mMatching);
            }

            std::printf("[header] a column of an extension offers no filter\n");
            {
                const LogTableHeader* header{ view->findChild<LogTableHeader*>() };
                CHECK(header != nullptr);
                CHECK((header != nullptr) && (header->canFilter(idMarks) == false));
                CHECK((header != nullptr) && header->canFilter(eColumn::LogColumnMessage));
            }

            std::printf("[paint] a column that draws its cells draws them over the row\n");
            {
                marks.mPaint = QColor(10, 200, 30);
                marks.mPainted.clear();
                const QImage shot{ LusanTest::pictureOf(*table->viewport()) };
                for (int row = 0; row < RowCount; ++row)
                {
                    CHECK(marks.mPainted.contains(model->getRowId(row)));
                    const QPoint centre{ table->visualRect(table->model()->index(row, colMarks)).center() };
                    CHECK(QColor(shot.pixel(centre)) == marks.mPaint);
                }

                CHECK(lane.mPainted.isEmpty());
                CHECK(marks.mMatching);
            }

            std::printf("[process] the column of the process takes the colour of the process, the others do not\n");
            {
                const int colSource{ model->fromColumnToIndex(eColumn::LogColumnSourceId) };
                const QColor color(200, 20, 180);
                const auto edgeOf{ [table](const QImage& image, int row, int column) {
                        const QRect cell{ table->visualRect(table->model()->index(row, column)) };
                        return QColor(image.pixel(cell.left() + 1, cell.center().y()));
                    } };
                const QImage plain{ LusanTest::pictureOf(*table->viewport()) };
                view->setSourceColor([color](ITEM_ID source) { return (source == 256u ? color : QColor()); });
                const QImage tinted{ LusanTest::pictureOf(*table->viewport()) };
                int colored{ 0 };
                for (int row = 0; row < RowCount; ++row)
                {
                    const bool isApp{ model->getLogData(static_cast<uint32_t>(row))->logCookie == 256u };
                    colored += (isApp ? 1 : 0);
                    CHECK((edgeOf(tinted, row, colSource) == color) == isApp);
                    CHECK(edgeOf(tinted, row, colText) == edgeOf(plain, row, colText));
                }

                CHECK(colored == LogCount);
                view->setSourceColor(nullptr);
                CHECK(LusanTest::pictureOf(*table->viewport()) == plain);
            }

            std::printf("[marks] the marked part of a message has its colour, the row its tint, and the rest stays\n");
            {
                const auto countOf{ [table](const QImage& image, int row, int column, const QColor& color) {
                        const QRect cell{ table->visualRect(table->model()->index(row, column)).intersected(image.rect()) };
                        int result{ 0 };
                        for (int y = cell.top(); y <= cell.bottom(); ++y)
                        {
                            for (int x = cell.left(); x <= cell.right(); ++x)
                            {
                                result += (QColor(image.pixel(x, y)) == color ? 1 : 0);
                            }
                        }
                        return result;
                    } };
                const QColor ground(10, 90, 250);
                LogTextHighlight::sRowMarks none;
                LogTextHighlight::sRowMarks marked;
                QTextLayout::FormatRange range;
                range.start  = 1;
                range.length = 2;
                range.format.setBackground(ground);
                marked.text.append(range);
                const auto marker{ [&](const areg::LogEntry& entry) -> const LogTextHighlight::sRowMarks& { return (entry.logTimestamp == 1001 ? marked : none); } };
                table->setCurrentIndex(QModelIndex());
                const QImage plain{ LusanTest::pictureOf(*table->viewport()) };
                view->setRowMarker(marker);
                const QImage drawn{ LusanTest::pictureOf(*table->viewport()) };
                int second{ 0 };
                while ((second < RowCount) && (model->getLogData(static_cast<uint32_t>(second))->logTimestamp != 1001))
                {
                    ++second;
                }

                CHECK((second > 0) && (second < RowCount - 1));
                CHECK(countOf(plain, second, colText, ground) == 0);
                CHECK((countOf(drawn, second, colText, ground) > 20) && (countOf(drawn, second - 1, colText, ground) == 0) && (countOf(drawn, second + 1, colText, ground) == 0));
                const QRect other{ table->visualRect(table->model()->index(second - 1, 0)).united(table->visualRect(table->model()->index(second - 1, colText))) };
                CHECK(drawn.copy(other) == plain.copy(other));

                // A mark without a colour draws the message as the table does: in one line, cut and wrapped.
                const QTextCharFormat colored{ marked.text[0].format };
                marked.text[0].format = QTextCharFormat();
                LogSessionBar* bar{ view->findChild<LogSessionBar*>() };
                CHECK(bar != nullptr);
                const int width{ table->columnWidth(colText) };
                const int oneLine{ table->rowHeight(second) };
                const QList<int> widths{ width, 20, 90, width, 90, 40, 20 };
                for (int step = 0; step < widths.size(); ++step)
                {
                    table->setColumnWidth(colText, widths[step]);
                    emit bar->signalWordWrapToggled(step > 2);
                    QApplication::processEvents();
                    table->selectRow(step == 0 ? second : second + 1);

                    // An odd and an even height, so the middle of the row falls between two pixels once.
                    // The row has room for one line, then for more, so the message is cut and shown whole.
                    const int height{ table->rowHeight(second) };
                    for (int more : { 0, 1, oneLine / 2, oneLine, oneLine + 1, oneLine * 4 })
                    {
                        table->setRowHeight(second, oneLine + more);
                        view->setRowMarker(nullptr);
                        const QImage byTable{ LusanTest::pictureOf(*table->viewport()) };
                        view->setRowMarker(marker);
                        const QImage byMark{ LusanTest::pictureOf(*table->viewport()) };
                        CHECK(byMark == byTable);
                    }

                    table->setRowHeight(second, height);
                }

                // The same holds in every font, small and large: the two of the application and some of the system.
                const QFont usual{ table->font() };
                QStringList families{ QFontInfo(usual).family(), QFontInfo(QApplication::font()).family() };
                const QStringList known{ QFontDatabase::families() };
                for (int i = 0; i < known.size(); i += qMax(1, static_cast<int>(known.size()) / 8))
                {
                    families.append(known[i]);
                }

                families.removeDuplicates();
                const QList<QTextLayout::FormatRange> uncolored{ marked.text };
                const auto cellOf{ [table, second, colText]() {
                        const QRect cell{ table->visualRect(table->model()->index(second, colText)) };
                        QImage result(cell.size(), QImage::Format::Format_ARGB32_Premultiplied);
                        result.fill(Qt::GlobalColor::white);
                        table->viewport()->render(&result, QPoint(), QRegion(cell));
                        return result;
                    } };
                for (const QString& family : families)
                {
                    for (double size : { 7.0, 12.0, 20.0 })
                    {
                        QFont font(family);
                        font.setPointSizeF(size);
                        if (joinsLetters(font, uncolored))
                            continue;

                        table->setFont(font);
                        const QFontMetrics metrics(font);
                        const int line{ metrics.lineSpacing() };

                        // The first column has room for a short word, in many fonts not for an ellipsis.
                        const int air{ 2 * (table->style()->pixelMetric(QStyle::PixelMetric::PM_FocusFrameHMargin, nullptr, table) + 1) };
                        const QList<int> columns{ metrics.horizontalAdvance(QStringLiteral("to")) + air + 1, metrics.horizontalAdvance(QStringLiteral("line o")) + air
                                                , metrics.horizontalAdvance(QStringLiteral("line one and a")) + air };
                        int differs{ 0 };
                        for (int step = 0; step < columns.size() * 2; ++step)
                        {
                            const int column{ columns[step / 2] };
                            emit bar->signalWordWrapToggled((step % 2) != 0);
                            table->setColumnWidth(colText, column);
                            for (int height : { line + 3, line + 4, (line * 3) / 2, line * 2 + 4, line * 9 })
                            {
                                table->setRowHeight(second, height);
                                view->setRowMarker(nullptr);
                                const QImage byTable{ cellOf() };
                                view->setRowMarker(marker);
                                if (cellOf() != byTable)
                                {
                                    ++differs;
                                    std::printf("  differs: font '%s' %.1f pt, wrap %d, column %d, row %d\n", qPrintable(family), size, step % 2, column, height);
                                }
                            }
                        }

                        CHECK(differs == 0);
                    }
                }

                table->setFont(usual);
                emit bar->signalWordWrapToggled(false);
                table->setRowHeight(second, oneLine);
                table->setColumnWidth(colText, width);
                table->setCurrentIndex(QModelIndex());
                QApplication::processEvents();
                marked.text[0].format = colored;
                view->setRowMarker(nullptr);
                const QImage base{ LusanTest::pictureOf(*table->viewport()) };
                const QRect otherRow{ table->visualRect(table->model()->index(second - 1, 0)).united(table->visualRect(table->model()->index(second - 1, colText))) };
                view->setRowMarker(marker);

                // A mark behind the end of the text draws nothing.
                marked.text[0].start = 400;
                CHECK(countOf(LusanTest::pictureOf(*table->viewport()), second, colText, ground) == 0);

                marked.text.clear();
                marked.row = QColor(250, 40, 40);
                const QImage tinted{ LusanTest::pictureOf(*table->viewport()) };
                const QRect seen{ table->visualRect(table->model()->index(second, colText)).intersected(tinted.rect()) };
                const QPoint corner{ seen.topRight() + QPoint(-4, 3) };
                CHECK(seen.contains(corner) && (tinted.pixel(corner) != base.pixel(corner)));
                CHECK(tinted.copy(otherRow) == base.copy(otherRow));

                view->setRowMarker(nullptr);
                CHECK(LusanTest::pictureOf(*table->viewport()) == base);

                std::printf("[hit] a search hit changes only its own part, the rest of the text stays as the table draws it\n");
                LogSearchModel::sFoundPos hit;
                LogTextHighlight painter(hit, nullptr);
                QAbstractItemDelegate* usualPainter{ table->itemDelegate() };
                table->setItemDelegate(&painter);
                const QColor found{ NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHit) };
                const int colSource{ model->fromColumnToIndex(eColumn::LogColumnSourceId) };
                const int colTime{ model->fromColumnToIndex(eColumn::LogColumnTimestamp) };
                CHECK(colTime >= 0);
                for (int column : { colText, colTime, colSource })
                {
                    const QString text{ table->model()->index(second, column).data().toString() };
                    CHECK(text.length() > 2);
                    const int textWidth{ table->fontMetrics().horizontalAdvance(text) };
                    const int columnWidth{ table->columnWidth(column) };
                    for (int step = 0; step < 6; ++step)
                    {
                        // A number of three digits has no room for a digit beside the ellipsis.
                        if ((column == colSource) && ((step % 2) != 0))
                            continue;

                        // The column is wide, then too narrow for the text; cut at the right, cut at the left, wrapped.
                        // Only a text of one line is cut at the left.
                        const bool isWrapped{ step >= 4 };
                        const bool isCutLeft{ ((step == 2) || (step == 3)) && (column != colText) };
                        painter.setWordWrap(isWrapped, 4);
                        painter.setElideLeftColumns(isCutLeft ? (1u << column) : 0u);
                        table->setWordWrap(isWrapped);
                        table->setColumnWidth(column, (step % 2) == 0 ? textWidth + 40 : (textWidth * 3) / 4);
                        table->setRowHeight(second, isWrapped ? oneLine * 3 : oneLine);
                        QApplication::processEvents();
                        const QRect cell{ table->visualRect(table->model()->index(second, column)).intersected(table->viewport()->rect()) };
                        const auto draw{ [table, cell]() { return LusanTest::pictureOf(*table->viewport()).copy(cell); } };
                        hit = LogSearchModel::sFoundPos{ };
                        const QImage byTable{ draw() };

                        // The hit stands at the end that stays in sight.
                        hit.rowFound = static_cast<uint32_t>(second);
                        hit.colFound = column;
                        hit.posStart = static_cast<int32_t>(isCutLeft ? text.length() - 1 : 0);
                        hit.posEnd   = hit.posStart + 1;
                        const QImage byHit{ draw() };
                        QRect part;
                        for (int y = 0; y < byHit.height(); ++y)
                        {
                            for (int x = 0; x < byHit.width(); ++x)
                            {
                                part = (QColor(byHit.pixel(x, y)) == found ? part.united(QRect(x, y, 1, 1)) : part);
                            }
                        }

                        CHECK(part.isEmpty() == false);
                        const QRect around{ part.adjusted(-2, -2, 2, 2) };
                        int differs{ 0 };
                        for (int y = 0; y < byHit.height(); ++y)
                        {
                            for (int x = 0; x < byHit.width(); ++x)
                            {
                                differs += ((around.contains(x, y) == false) && (byHit.pixel(x, y) != byTable.pixel(x, y)) ? 1 : 0);
                            }
                        }

                        if (differs != 0)
                        {
                            std::printf("  column %d, step %d: %d pixels differ\n", column, step, differs);
                        }

                        CHECK(differs == 0);
                    }

                    table->setColumnWidth(column, columnWidth);
                }

                table->setItemDelegate(usualPainter);
                table->setWordWrap(false);
                table->setRowHeight(second, oneLine);
                QApplication::processEvents();
            }

            std::printf("[bar] an added control gets its place and gives it back\n");
            {
                LogSessionBar* bar{ view->getSessionBar() };
                QLabel* control{ new QLabel(QStringLiteral("extra")) };
                control->hide();
                bar->addControl(control);
                QApplication::processEvents();
                const int height{ bar->height() };
                CHECK((control->window() == &window) && control->isHidden());
                control->show();
                QApplication::processEvents();
                CHECK(control->isVisible() && (control->width() >= control->sizeHint().width()) && (bar->height() == height));

                // The text grows until the bar has to hide another entry to keep all of it.
                const auto entries{ [control]() {
                        int result{ 0 };
                        for (const QWidget* entry : control->parentWidget()->findChildren<QWidget*>(Qt::FindChildOption::FindDirectChildrenOnly))
                        {
                            result += (entry->isHidden() ? 0 : 1);
                        }
                        return result;
                    } };
                const int all{ entries() };
                bool isWhole{ true };
                for (int length = 6; (length < 400) && isWhole && (entries() == all); ++length)
                {
                    control->setText(QString(length, QChar('x')));
                    LusanTest::letPass(0);
                    isWhole = (control->width() >= control->sizeHint().width()) && (bar->ctrlMoveBottom()->geometry().right() <= bar->width());
                }

                CHECK(isWhole);
                CHECK(entries() < all);
                control->setText(QStringLiteral("extra"));
                LusanTest::letPass(0);
                CHECK(entries() == all);
                delete control;
            }

            std::printf("[mouse] a press on a cell reaches its column after the row is selected\n");
            {
                const QRect cell{ table->visualRect(table->model()->index(1, colMarks)) };
                press(*table, cell.center());
                CHECK(marks.mPressed == QList<uint32_t>{ model->getRowId(1) });
                CHECK(marks.mPressedCell == cell);
                CHECK(table->selectionModel()->isRowSelected(1, QModelIndex()));

                press(*table, table->visualRect(table->model()->index(2, colText)).center());
                press(*table, table->visualRect(table->model()->index(2, colLane)).center());
                CHECK(marks.mPressed.size() == 1);
                CHECK(lane.mPressed == QList<uint32_t>{ model->getRowId(2) });
            }

            std::printf("[menu] the column menu offers the columns of an extension by name\n");
            {
                bool listed{ false };
                const bool picked{ LusanTest::chooseInRowMenu(*table, 0
                        , [](const QAction& action) { return (action.text() == QStringLiteral("Notes")) && LusanTest::inMenu(action, QStringLiteral("Columns")); }
                        , [&listed](const QMenu& menu) {
                                QList<QAction*> route;
                                listed = LusanTest::findMenuRoute(menu, [](const QAction& action) {
                                        return (action.text() == QStringLiteral("Marks")) && action.isChecked() && LusanTest::inMenu(action, QStringLiteral("Columns"));
                                    }, route);
                            }) };

                CHECK(listed);
                CHECK(picked);
                const int colNotes{ model->fromColumnToIndex(idNotes) };
                CHECK((colNotes > 0) && (colNotes == model->fromColumnToIndex(eColumn::LogColumnTimestamp) + 1));
                CHECK(table->model()->index(0, colNotes).data().toString() == QStringLiteral("Nt:%1").arg(model->getRowId(0)));
            }

            closeLog(*view);
        }
    }

    std::printf("[saved layout] a column the layout does not name is new and takes its default\n");
    {
        QTemporaryDir root;
        OptionsManager& options{ LusanApplication::getOptions() };
        WorkspaceEntry space{ options.addWorkspace(root.path(), QStringLiteral("columns"), QString()) };

        // Saved before the marks and notes columns existed: it names every other column, lane as hidden.
        space.setLogColumns(WorkspaceEntry::eLogMode::LogModeOffline, WorkspaceEntry::ListLogColumns{
                  savedColumn("rail", 0, true), savedColumn("priority", 75, true), savedColumn("timestamp", 0, true)
                , savedColumn("message", 0, true), savedColumn("received", 0, false), savedColumn("duration", 0, false)
                , savedColumn("source", 0, false), savedColumn("sourceId", 0, false), savedColumn("thread", 0, false)
                , savedColumn("threadId", 0, false), savedColumn("scopeId", 0, false), savedColumn("test.lane", 0, false) });
        options.updateWorkspace(space);

        MdiMainWindow window;
        window.resize(LusanTest::roomFor(1400, 900));
        window.show();
        QApplication::processEvents();

        OfflineLogViewer* view{ openLog(window, path) };
        CHECK(view != nullptr);
        if (view != nullptr)
        {
            const LoggingModelBase* model{ view->getLoggingModel() };
            const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnPriority, idMarks, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
            CHECK(model->getActiveColumns() == expected);
            CHECK(view->getLoggingTable()->columnWidth(model->fromColumnToIndex(eColumn::LogColumnPriority)) == 75);
            closeLog(*view);
        }

        const WorkspaceEntry::ListLogColumns written{ options.getActiveWorkspace().getLogColumns(WorkspaceEntry::eLogMode::LogModeOffline) };
        QStringList shown;
        QStringList hidden;
        for (const WorkspaceEntry::sLogColumn& column : written)
        {
            (column.shown ? shown : hidden).append(column.key);
        }

        CHECK(shown == (QStringList{ QStringLiteral("rail"), QStringLiteral("priority"), QStringLiteral("test.marks"), QStringLiteral("timestamp"), QStringLiteral("message") }));
        CHECK(hidden.contains(QStringLiteral("test.lane")) && hidden.contains(QStringLiteral("test.notes")) && hidden.contains(QStringLiteral("sourceId")));
        CHECK(written.size() == LoggingModelBase::allColumns().size());

        std::printf("[saved layout] the file keeps which columns are hidden\n");
        {
            // The live window keeps a layout of its own, which must not leak into the offline one.
            WorkspaceEntry both{ options.getActiveWorkspace() };
            const WorkspaceEntry::ListLogColumns live{ savedColumn("rail", 0, true), savedColumn("source", 0, true), savedColumn("message", 0, true)
                                                     , savedColumn("test.marks", 0, false) };
            both.setLogColumns(WorkspaceEntry::eLogMode::LogModeLive, live);

            QString text;
            {
                QXmlStreamWriter writer(&text);
                CHECK(both.writeToXml(writer));
            }

            QXmlStreamReader reader(text);
            reader.readNextStartElement();
            WorkspaceEntry copy;
            CHECK(copy.readFromXml(reader));
            const WorkspaceEntry::ListLogColumns read{ copy.getLogColumns(WorkspaceEntry::eLogMode::LogModeOffline) };
            CHECK(read.size() == written.size());
            for (int i = 0; (i < read.size()) && (read.size() == written.size()); ++i)
            {
                CHECK((read[i].key == written[i].key) && (read[i].shown == written[i].shown) && (read[i].width == written[i].width));
            }

            const WorkspaceEntry::ListLogColumns readLive{ copy.getLogColumns(WorkspaceEntry::eLogMode::LogModeLive) };
            CHECK(readLive.size() == live.size());
            for (int i = 0; (i < readLive.size()) && (readLive.size() == live.size()); ++i)
            {
                CHECK((readLive[i].key == live[i].key) && (readLive[i].shown == live[i].shown));
            }
        }

        std::printf("[saved layout] a column hidden by the reader stays hidden\n");
        {
            view = openLog(window, path);
            CHECK(view != nullptr);
            if (view != nullptr)
            {
                const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnPriority, idMarks, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
                CHECK(view->getLoggingModel()->getActiveColumns() == expected);
                CHECK(LusanTest::chooseInRowMenu(*view->getLoggingTable(), 0
                        , [](const QAction& action) { return (action.text() == QStringLiteral("Marks")) && LusanTest::inMenu(action, QStringLiteral("Columns")); }));
                CHECK(view->getLoggingModel()->fromColumnToIndex(idMarks) < 0);
                closeLog(*view);
            }

            view = openLog(window, path);
            CHECK(view != nullptr);
            if (view != nullptr)
            {
                const Columns expected{ eColumn::LogColumnRail, eColumn::LogColumnPriority, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage };
                CHECK(view->getLoggingModel()->getActiveColumns() == expected);
                closeLog(*view);
            }
        }
    }

    std::printf("[registry] cleared columns are gone\n");
    {
        LoggingModelBase::clearExtensionColumns();
        CHECK(LoggingModelBase::extensionColumnCount() == 0);
        CHECK(LoggingModelBase::getExtensionColumn(idMarks) == nullptr);
        CHECK(LoggingModelBase::getColumnByKey(QStringLiteral("test.marks")) == eColumn::LogColumnInvalid);
        CHECK(LoggingModelBase::getDefaultColumns() == fixedDefaults);
        CHECK(LoggingModelBase::shapeColumns(Columns{ idMarks, eColumn::LogColumnTimestamp }) == (Columns{ eColumn::LogColumnRail, eColumn::LogColumnTimestamp, eColumn::LogColumnMessage }));
    }

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
