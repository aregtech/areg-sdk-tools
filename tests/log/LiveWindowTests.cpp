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
 *  \file        tests/log/LiveWindowTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan tests, the live log window while it does not follow the newest logs:
 *               the rows stay, new logs are counted, the log file gives the rows outside the window.
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/model/log/IELogChildRows.hpp"
#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/log/LiveLogViewer.hpp"
#include "lusan/view/log/LogEmptyState.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "lusan/view/log/LogTableView.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"
#include "tests/common/TestFolder.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areglogger/db/LogSqliteDatabase.hpp"
#include "areglogger/db/SqliteStatement.hpp"

#include <QAbstractProxyModel>
#include <QApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QKeyEvent>
#include <QLineEdit>
#include <QLocale>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QScrollBar>
#include <QStandardPaths>
#include <QStringList>
#include <QToolButton>
#include <QWheelEvent>

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace
{
    int gChecks     = 0;
    int gFailures   = 0;

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    using LogDb = areg::logger::LogSqliteDatabase;

    //!< The time of the first log the test sends, after the row the log file writes when it opens.
    TIME64 gStart{ 0 };

    //!< The time of the log with the given id: the logs arrive in the order of their time.
    TIME64 timeOf(uint32_t id)
    {
        return gStart + static_cast<TIME64>(id) * 10;
    }

    //!< Builds one received log entry. Every 15000th log is an error, every other 50th a warning.
    areg::SharedBuffer makeEntry(uint32_t id)
    {
        const std::string text{ "row " + std::to_string(id) };
        areg::LogEntry entry{ };
        entry.logMsgType     = areg::LogMessageType::MessageText;
        entry.logMessagePrio = (id % 15000u) == 0u ? areg::LogPriority::PrioError
                             : (id % 50u)    == 0u ? areg::LogPriority::PrioWarning
                                                   : areg::LogPriority::PrioInfo;
        entry.logDataType    = areg::LogDataType::Remote;
        entry.logCookie      = 1u;
        entry.logModuleId    = 1u;
        entry.logThreadId    = 10u;
        entry.logTimestamp   = timeOf(id);
        entry.logReceived    = timeOf(id);
        std::memcpy(entry.logMessage, text.c_str(), text.size() + 1u);
        entry.logMessageLen  = static_cast<uint32_t>(text.size());
        std::memcpy(entry.logModule, "target", 7);
        entry.logModuleLen   = 6u;
        std::memcpy(entry.logThread, "worker", 7);
        entry.logThreadLen   = 6u;

        constexpr uint32_t entrySize{ static_cast<uint32_t>(sizeof(areg::LogEntry)) };
        areg::SharedBuffer buffer;
        buffer.reserve(entrySize, false);
        buffer.set_size_used(entrySize);
        buffer.move_to_begin();
        std::memcpy(buffer.buffer(), &entry, entrySize);
        buffer.set_size_used(areg::log_entry_size(entry));
        return buffer;
    }

    /**
     * \brief   Plays the log collector: saves each log in the log file and hands it to the window.
     *          The log file saves later than the window draws, so the newest logs may wait.
     **/
    class Collector
    {
    public:
        explicit Collector(const QString& path)
        {
            mOpen = mWriter.connect(areg::String(path.toStdString().c_str()), areg::DatabaseRole::Recorder);
            if (mOpen)
            {
                areg::logger::SqliteStatement last(mWriter.database(), "SELECT IFNULL(MAX(id), 0), IFNULL(MAX(time_created), 0) FROM logs;");
                const bool found{ last.next() == areg::logger::SqliteStatement::QueryResult::HasMore };
                mNext = (found ? static_cast<uint32_t>(last.as_int64(0)) : 0u) + 1u;
                mLastTime = (found ? static_cast<TIME64>(last.as_int64(1)) : 0);
            }

            mFirst = mNext;
        }

        //!< The id the log file gives the first log the test sends.
        uint32_t firstId(void) const
        {
            return mFirst;
        }

        //!< The time of the newest row the log file holds before the test sends anything.
        TIME64 lastTime(void) const
        {
            return mLastTime;
        }

        ~Collector(void)
        {
            commit();
            mWriter.disconnect();
        }

        bool isOpen(void) const
        {
            return mOpen;
        }

        //!< Sends the logs up to the given id. The last ones stay unsaved until commit().
        //!  The log file gives the ids in the order of the logs, so each log is sent with its id.
        bool send(QObject* model, uint32_t last, uint32_t unsaved = 0u)
        {
            bool result{ mOpen };
            for (uint32_t id = mNext; result && (id <= last); ++id)
            {
                if (mInWrite == false)
                {
                    result = mWriter.begin();
                    mInWrite = result;
                }

                const areg::SharedBuffer entry{ makeEntry(id) };
                result = result && mWriter.log_message(*reinterpret_cast<const areg::LogEntry*>(entry.buffer()));
                result = result && QMetaObject::invokeMethod(model, "slotLogMessage", Qt::ConnectionType::DirectConnection
                                                            , Q_ARG(areg::SharedBuffer, entry), Q_ARG(uint32_t, id));
                if (result && ((id % 10000u) == 0u) && (last - id >= unsaved))
                {
                    result = commit();
                    QApplication::processEvents();
                }
            }

            mNext = last + 1u;
            if (result && (unsaved == 0u))
            {
                result = commit();
            }

            QApplication::processEvents();
            return result;
        }

        //!< The id of the last log sent.
        uint32_t lastId(void) const
        {
            return mNext - 1u;
        }

        bool commit(void)
        {
            const bool result{ mInWrite == false || mWriter.commit(true) };
            mInWrite = false;
            return result;
        }

    private:
        LogDb       mWriter;
        bool        mOpen   { false };
        bool        mInWrite{ false };
        uint32_t    mNext   { 1u };
        uint32_t    mFirst  { 1u };
        TIME64      mLastTime{ 0 };
    };

    //!< One child row under each of the given log rows.
    class NoteRows : public IELogChildRows
    {
    public:
        explicit NoteRows(QList<uint32_t> parents)
            : mParents(std::move(parents))
        {
        }

        QList<uint32_t> parentRows(void) const override
        {
            return mParents;
        }

        int childRowCount(uint32_t rowId) const override
        {
            return mParents.contains(rowId) ? 1 : 0;
        }

        IELogChildRows::sChildRow childRow(uint32_t rowId, int /*index*/) const override
        {
            IELogChildRows::sChildRow row;
            row.id   = 1u;
            row.text = QStringLiteral("note of %1").arg(rowId);
            return row;
        }

    private:
        QList<uint32_t> mParents;
    };

    QString tempFile(const char* name)
    {
        const QString path{ QDir(LusanTest::testFolder()).filePath(QString::fromLatin1(name)) };
        QFile::remove(path);
        QFile::remove(path + QStringLiteral("-wal"));
        QFile::remove(path + QStringLiteral("-shm"));
        return path;
    }

    //!< The id of the log row at the top of the screen.
    uint32_t topId(LogTableView& table)
    {
        const int row{ table.rowAt(0) };
        return (row >= 0 ? table.rowIdAt(row) : 0u);
    }

    //!< Clicks the row with the left mouse button.
    void clickRow(LogTableView& table, int row, Qt::KeyboardModifiers keys = Qt::KeyboardModifier::NoModifier)
    {
        const QPointF pos{ table.visualRect(table.model()->index(row, 1)).center() };
        const QPointF global{ table.viewport()->mapToGlobal(pos) };
        QMouseEvent press(QEvent::Type::MouseButtonPress, pos, global, Qt::MouseButton::LeftButton, Qt::MouseButton::LeftButton, keys);
        QApplication::sendEvent(table.viewport(), &press);
        QMouseEvent release(QEvent::Type::MouseButtonRelease, pos, global, Qt::MouseButton::LeftButton, Qt::MouseButton::NoButton, keys);
        QApplication::sendEvent(table.viewport(), &release);
        QApplication::processEvents();
    }

    //!< True if the last row of the table is in view and is the only selected one.
    bool holdsLastRow(const LogTableView& table)
    {
        const int last{ table.model()->rowCount() - 1 };
        const QModelIndexList rows{ table.selectionModel()->selectedRows() };
        return (rows.size() == 1) && (rows.first().row() == last) && (table.currentIndex().row() == last)
                && table.viewport()->rect().contains(table.visualRect(rows.first()).center());
    }

    //!< The id of the current log row.
    uint32_t currentId(QTableView& table)
    {
        const QModelIndex current{ table.currentIndex() };
        return (current.isValid() ? current.data(LoggingModelBase::RowIdRole).toUInt() : 0u);
    }

    //!< True if the model holds the ids from first to last, each once and in order.
    bool holdsRun(const LoggingModelBase& model, uint32_t first, uint32_t last)
    {
        const int rows{ model.rowCount() };
        for (int row = 0; row < rows; ++row)
        {
            if (model.getRowId(row) != first + static_cast<uint32_t>(row))
            {
                std::printf("  the model has %d rows, ids %u to %u, row %d has id %u\n", rows, model.getRowId(0), model.getRowId(rows - 1), row, model.getRowId(row));
                return false;
            }
        }

        if (rows != static_cast<int>(last - first + 1u))
        {
            std::printf("  the model has %d rows, ids %u to %u\n", rows, model.getRowId(0), model.getRowId(rows - 1));
            return false;
        }

        return true;
    }

    //!< Turns the mouse wheel up over the table.
    void wheelUp(QTableView& table)
    {
        QWheelEvent wheel(QPointF(10.0, 10.0), table.viewport()->mapToGlobal(QPointF(10.0, 10.0)), QPoint(), QPoint(0, 120)
                        , Qt::MouseButton::NoButton, Qt::KeyboardModifier::NoModifier, Qt::ScrollPhase::NoScrollPhase, false);
        QApplication::sendEvent(table.viewport(), &wheel);
        QApplication::processEvents();
        QApplication::processEvents();
    }

    //!< Scrolls the table the way a reader does, with the scrollbar.
    void scrollBy(QTableView& table, QAbstractSlider::SliderAction action)
    {
        table.verticalScrollBar()->triggerAction(action);
        QApplication::processEvents();
        QApplication::processEvents();
    }
}

#define CHECK(cond)  check((cond), #cond)

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    qRegisterMetaType<areg::SharedBuffer>("areg::SharedBuffer");

    MdiMainWindow window;
    window.resize(1600, 1000);
    QApplication::processEvents();

    constexpr uint32_t capacity{ LiveLogsModel::LIVE_LOG_CAPACITY };
    constexpr uint32_t block{ LiveLogsModel::LIVE_LOG_READ_BLOCK };

    {
        const QString path{ tempFile("lusan-live-window.sqlog") };
        Collector collector(path);
        CHECK(collector.isOpen() && (collector.lastTime() != 0));
        gStart = collector.lastTime() + 1000;

        // The log file starts with a row of its own, so the first row of the file is not a sent log.
        const uint32_t sent{ collector.firstId() };
        const uint32_t last{ sent + capacity + 999u };
        CHECK(sent > 1u);

        LiveLogViewer* live{ new LiveLogViewer(&window) };
        live->resize(1200, 600);
        live->show();
        int opened{ 0 };
        QObject::connect(live->getLoggingModel(), &LoggingModelBase::signalLogFileOpened, live, [&opened]() { ++opened; });
        live->logDatabaseCreated(path);
        live->logDatabaseCreated(path);
        QApplication::processEvents();

        // The window tells once that it opened the log file of the session.
        CHECK(opened == 1);
        LiveLogsModel* model{ static_cast<LiveLogsModel*>(live->getLoggingModel()) };
        LogTableView* table{ static_cast<LogTableView*>(live->getLoggingTable()) };
        LogSessionBar* bar{ live->getSessionBar() };
        std::printf("[names] a screen reader and a test tool find every button of the bar by its name\n");
        {
            QStringList names;
            for (const QToolButton* button : bar->findChildren<QToolButton*>())
            {
                // The parts Qt makes inside other controls carry its own names.
                if (button->objectName().startsWith(QStringLiteral("qt_")) || (qobject_cast<QLineEdit*>(button->parentWidget()) != nullptr))
                    continue;

                // A button that shows a text is read by that text.
                CHECK((button->toolButtonStyle() != Qt::ToolButtonStyle::ToolButtonIconOnly) || (button->accessibleName().isEmpty() == false));
                if (button->objectName().isEmpty() == false)
                {
                    names.append(button->objectName());
                }
            }

            CHECK(names.contains(QStringLiteral("logPause")) && names.contains(QStringLiteral("logStop")) && names.contains(QStringLiteral("logClear")));
            CHECK(names.removeDuplicates() == 0);
        }

        NoteRows notes(QList<uint32_t>{ 5u, 95000u });
        model->addChildRows(notes);

        std::printf("[parked] the rows the reader looks at stay while logs keep arriving\n");
        {
            CHECK(collector.send(model, sent + 999u));
            CHECK(bar->isFollowing() && (model->isParked() == false));
            bar->ctrlMoveTop()->click();
            QApplication::processEvents();
            table->selectRow(0);
            QApplication::processEvents();
            CHECK((bar->isFollowing() == false) && model->isParked());
            CHECK((topId(*table) == sent) && (currentId(*table) == sent));

            // The last logs are not saved yet, as with a collector that saves in batches.
            CHECK(collector.send(model, last, 500u));
            CHECK(model->rowCount() == 1000);
            CHECK((topId(*table) == sent) && (currentId(*table) == sent));
            CHECK(model->newLogCount() == capacity);
            CHECK(bar->noticeText(LogSessionBar::eNotice::NoticeNewLogs).contains(QLocale().toString(static_cast<qulonglong>(capacity))));
            CHECK(model->hasEarlierRows() == false);
        }

        std::printf("[follow again] the notice brings the newest logs, saved or not, with no gap\n");
        {
            emit bar->signalNoticeAction(LogSessionBar::eNotice::NoticeNewLogs);
            QApplication::processEvents();
            CHECK(bar->isFollowing() && (model->isParked() == false));
            CHECK(bar->noticeText(LogSessionBar::eNotice::NoticeNewLogs).isEmpty());
            CHECK(model->rowCount() <= static_cast<int>(capacity));
            CHECK(holdsRun(*model, model->getRowId(0), last));
            CHECK(collector.commit());
        }

        std::printf("[move to top] the first row of the log file comes back\n");
        {
            CHECK(model->hasEarlierRows());
            bar->ctrlMoveTop()->click();
            QApplication::processEvents();
            CHECK(model->isParked());
            CHECK(topId(*table) == 1u);
            CHECK(holdsRun(*model, 1u, capacity));
            CHECK(model->hasLaterRows());
            CHECK(table->model()->rowCount() == static_cast<int>(capacity) + 2);
        }

        std::printf("[edges] scrolling to the end reads the later rows, the rows on screen stay\n");
        {
            scrollBy(*table, QAbstractSlider::SliderAction::SliderToMaximum);
            const uint32_t shownTop{ topId(*table) };
            CHECK(holdsRun(*model, last - capacity + 1u, last));
            CHECK((shownTop != 0u) && (shownTop > capacity - 100u) && (shownTop <= capacity));
            CHECK(model->isParked() && (model->hasLaterRows() == false));
            CHECK(table->model()->rowCount() == static_cast<int>(capacity) + 1);

            // Reaching the end again follows the logs again.
            scrollBy(*table, QAbstractSlider::SliderAction::SliderToMaximum);
            CHECK(bar->isFollowing() && (model->isParked() == false));
            CHECK(collector.send(model, last + 10u));
            CHECK(model->getRowId(model->rowCount() - 1) == last + 10u);
        }

        std::printf("[edges] scrolling to the top reads the earlier rows, the rows on screen stay\n");
        {
            const uint32_t first{ model->getRowId(0) };
            CHECK(model->hasEarlierRows());

            // At the top the wheel moves nothing, and still reads the earlier rows.
            table->scrollToTop();
            QApplication::processEvents();
            CHECK(model->isParked() && (model->getRowId(0) == first));
            wheelUp(*table);
            CHECK(topId(*table) == first);
            CHECK(model->getRowId(0) == first - block);
            CHECK(holdsRun(*model, first - block, model->getRowId(model->rowCount() - 1)));
            CHECK(model->rowCount() <= static_cast<int>(capacity));

            const uint32_t before{ model->getRowId(0) };
            const int added{ model->readEarlierRows() };
            CHECK((added > 0) && (static_cast<uint32_t>(added) <= block));
            CHECK(model->getRowId(0) == before - static_cast<uint32_t>(added));
            CHECK(model->rowCount() <= static_cast<int>(capacity));
        }

        std::printf("[filter] with most rows filtered out, the edge reads until rows show\n");
        {
            LogViewerFilter* filter{ qobject_cast<LogViewerFilter*>(static_cast<QAbstractProxyModel*>(table->model())->sourceModel()) };
            CHECK(filter != nullptr);
            bar->setFollowing(true);
            QApplication::processEvents();
            if (filter != nullptr)
            {
                filter->setViewPriority(static_cast<uint16_t>(areg::LogPriority::PrioWarning));
                QApplication::processEvents();
                const uint32_t firstWarning{ ((model->getRowId(0) + 49u) / 50u) * 50u };
                scrollBy(*table, QAbstractSlider::SliderAction::SliderToMinimum);
                CHECK(model->isParked());
                CHECK(topId(*table) == firstWarning);
                CHECK(table->verticalScrollBar()->value() > 0);

                // Rows so rare that a block of the file shows none: the edge reads on to the start of the file.
                bar->setFollowing(true);
                QApplication::processEvents();
                CHECK(collector.send(model, last + 30010u));
                filter->setViewPriority(static_cast<uint16_t>(areg::LogPriority::PrioError));
                QApplication::processEvents();
                CHECK(model->getRowId(0) > 2u * block);
                CHECK(table->verticalScrollBar()->maximum() == 0);
                wheelUp(*table);
                CHECK(model->isParked() && (model->hasEarlierRows() == false));
                CHECK(topId(*table) == 15000u);
                filter->setViewPriority(0u);
                QApplication::processEvents();
            }
        }

        std::printf("[clear] the cleared rows do not come back\n");
        {
            const uint32_t tip{ collector.lastId() };
            bar->setFollowing(true);
            QApplication::processEvents();
            bar->ctrlClear()->click();
            QApplication::processEvents();
            CHECK(model->rowCount() == 0);

            // The message of the empty window leaves together with the first new row, never drawn over it.
            const LogEmptyState* empty{ live->findChild<LogEmptyState*>() };
            CHECK(empty != nullptr);
            while ((empty != nullptr) && empty->isHidden())
            {
                QApplication::processEvents(QEventLoop::ProcessEventsFlag::WaitForMoreEvents);
            }

            CHECK(collector.send(model, tip + 10u));
            CHECK((empty != nullptr) && empty->isHidden());
            CHECK(holdsRun(*model, tip + 1u, tip + 10u));
            bar->ctrlMoveTop()->click();
            QApplication::processEvents();
            CHECK(holdsRun(*model, tip + 1u, tip + 10u));
            CHECK(collector.send(model, tip + 20u));
            bar->setFollowing(true);
            QApplication::processEvents();
            CHECK(holdsRun(*model, tip + 1u, tip + 20u));

            // More new logs than the window keeps aside: it reads the log file again, from after the cleared rows.
            const uint32_t newest{ tip + 30u + LiveLogsModel::LIVE_LOG_TAIL };
            bar->ctrlMoveTop()->click();
            QApplication::processEvents();
            CHECK(collector.send(model, newest));
            bar->setFollowing(true);
            QApplication::processEvents();
            CHECK(holdsRun(*model, tip + 1u, newest));
        }

        model->removeChildRows(notes);

        std::printf("[last row] a click on the last row follows the logs and stays on the last row\n");
        {
            uint32_t tip{ collector.lastId() };
            const auto more = [&](uint32_t count) {
                    tip += count;
                    CHECK(collector.send(model, tip));
                    LusanTest::letPass(100);
                };

            bar->setFollowing(true);
            table->clearSelection();
            more(3u);
            CHECK(bar->isFollowing() && (table->selectionModel()->hasSelection() == false));

            clickRow(*table, table->model()->rowCount() - 1);
            CHECK(bar->isFollowing() && (currentId(*table) == tip));
            more(5u);
            CHECK(bar->isFollowing() && holdsLastRow(*table) && (currentId(*table) == tip));

            // Any other row stops it, and stays selected.
            clickRow(*table, table->model()->rowCount() - 3);
            const uint32_t picked{ currentId(*table) };
            CHECK((bar->isFollowing() == false) && model->isParked() && (picked == tip - 2u));
            more(4u);
            CHECK((bar->isFollowing() == false) && (currentId(*table) == picked));

            // The last row that is shown takes the table to the newest log.
            clickRow(*table, table->model()->rowCount() - 1);
            CHECK(bar->isFollowing() && holdsLastRow(*table) && (currentId(*table) == tip));

            // The selected row is clicked again after the table was scrolled away and back.
            bar->setFollowing(false);
            clickRow(*table, table->model()->rowCount() - 1);
            CHECK(bar->isFollowing());

            // Several rows are a selection to work with.
            clickRow(*table, table->model()->rowCount() - 4, Qt::KeyboardModifier::ControlModifier);
            CHECK((bar->isFollowing() == false) && (table->selectionModel()->selectedRows().size() == 2));

            // Down to the last row with the keyboard is the same as a click.
            clickRow(*table, table->model()->rowCount() - 2);
            CHECK(bar->isFollowing() == false);
            QKeyEvent down(QEvent::Type::KeyPress, Qt::Key::Key_Down, Qt::KeyboardModifier::NoModifier);
            QApplication::sendEvent(table, &down);
            QApplication::processEvents();
            CHECK(bar->isFollowing() && holdsLastRow(*table));

            // The cleared window goes on with the last row, and a row the window was asked to show stays.
            bar->ctrlClear()->click();
            more(6u);
            CHECK(bar->isFollowing() && holdsLastRow(*table) && (currentId(*table) == tip));
            CHECK(live->showLogRow(tip));
            QApplication::processEvents();
            CHECK((bar->isFollowing() == false) && (currentId(*table) == tip));
        }

        live->close();
        QApplication::processEvents();

        std::printf("[titles] a tab tells live from offline and names the log file\n");
        {
            const QString file{ QFileInfo(path).fileName() };
            const auto titleOf = [&window](const char* viewer) {
                    for (const QMdiSubWindow* tab : window.findChildren<QMdiSubWindow*>())
                    {
                        if ((tab->widget() != nullptr) && tab->widget()->inherits(viewer))
                            return tab->windowTitle();
                    }

                    return QString();
                };

            LiveLogsModel* logs{ window.setupLiveLogging() };
            QApplication::processEvents();
            CHECK(titleOf("LiveLogViewer").contains(QStringLiteral("Live")));
            window.logDatabaseCreated(path);
            CHECK(collector.send(logs, collector.lastId() + 5u));
            CHECK(titleOf("LiveLogViewer").contains(QStringLiteral("Live")) && titleOf("LiveLogViewer").contains(file));

            // The collector is gone: the logs stay in an offline window.
            window.logCollecttorConnected(false, QString(), 0u, logs->getDatabasePath());
            QApplication::processEvents();
            CHECK(titleOf("LiveLogViewer").isEmpty());
            CHECK(titleOf("OfflineLogViewer").contains(QStringLiteral("Offline")) && titleOf("OfflineLogViewer").contains(file));

            LogSessionBar* offline{ window.findChild<OfflineLogViewer*>() != nullptr ? window.findChild<OfflineLogViewer*>()->getSessionBar() : nullptr };
            CHECK(offline != nullptr);
            if (offline != nullptr)
            {
                offline->ctrlReload()->click();
                CHECK(titleOf("OfflineLogViewer").contains(file));
                offline->ctrlClose()->click();
                QApplication::processEvents();
                CHECK(titleOf("OfflineLogViewer").contains(QStringLiteral("Offline")) && (titleOf("OfflineLogViewer").contains(file) == false));
            }
        }
    }

    std::printf("\n%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
