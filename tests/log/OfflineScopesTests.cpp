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
 *  \file        tests/log/OfflineScopesTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The priorities picked in the offline scope panel and the logs shown for them.
 *
 *                 1. A scope shows only the logs of the priorities picked for it, also when the
 *                    pick is the first thing done after an archive is opened.
 *                 2. "Refresh and reset filters" shows every log and every scope again.
 *                 3. "Close log file" closes the archive in the window as well.
 *                 4. The menu of a log row offers the entries of the scope panel for its scope.
 *                    A priority picked there applies; a column picked there leaves the priorities alone.
 *                 5. The window hides and shows the rows of a whole process and filters its rows once.
 *
 *  Usage: lusan_offline_scopes_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/model/log/LoggingScopesModelBase.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviOfflineLogsScopes.hpp"
#include "lusan/view/log/LogHitMap.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"

#include "tests/common/MenuTestEnv.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <QApplication>
#include <QDateTime>
#include <QFile>
#include <QMenu>
#include <QPointer>
#include <QStandardPaths>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolButton>
#include <QTreeView>

#include <cstdio>
#include <cstring>
#include <functional>

namespace
{
    int gChecks  { 0 };
    int gFailures{ 0 };

    void check(bool condition, const QString& what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", qPrintable(what));
        }
    }

    using ePrio = areg::LogPriority;

    uint32_t bits(ePrio prio)
    {
        return static_cast<uint32_t>(prio);
    }

    //!< Writes one process with two scopes. Each scope has two information logs, a debug log and
    //!< an error.
    bool writeArchive(const QString& path)
    {
        constexpr ITEM_ID Process{ 256 };
        areg::logger::LogSqliteDatabase db;
        if (db.connect(areg::String(path.toUtf8().constData()), areg::DatabaseRole::Recorder) == false)
            return false;

        const areg::DateTime now{ areg::DateTime::now() };
        areg::ConnectedInstance instance;
        instance.ciSource    = areg::MessageSource::SourceClient;
        instance.ciBitness   = areg::InstanceBitness::Bitness64;
        instance.ciCookie    = Process;
        instance.ciTimestamp = 1;
        instance.ciInstance  = "app";
        instance.ciLocation  = "app";
        db.log_instance_connected(instance, now);
        db.log_scope_activate("app_main_first" , 11u, bits(ePrio::PrioScopeLogs), Process, now);
        db.log_scope_activate("app_main_second", 12u, bits(ePrio::PrioScopeLogs), Process, now);

        TIME64 time{ 1000 };
        for (uint32_t scope : { 11u, 12u })
        {
            for (ePrio prio : { ePrio::PrioInfo, ePrio::PrioInfo, ePrio::PrioDebug, ePrio::PrioError })
            {
                areg::LogEntry entry{ };
                entry.logMsgType     = areg::LogMessageType::MessageText;
                entry.logMessagePrio = prio;
                entry.logDataType    = areg::LogDataType::Remote;
                entry.logCookie      = Process;
                entry.logModuleId    = Process;
                entry.logThreadId    = 2u;
                entry.logScopeId     = scope;
                entry.logTimestamp   = time;
                entry.logReceived    = time++;
                entry.logMessageLen  = 4u;
                entry.logModuleLen   = 3u;
                entry.logThreadLen   = 6u;
                std::memcpy(entry.logMessage, "line"  , 5);
                std::memcpy(entry.logModule , "app"   , 4);
                std::memcpy(entry.logThread , "worker", 7);
                db.log_message(entry);
            }
        }

        db.commit(true);
        db.disconnect();
        return true;
    }

    //!< An archive opened in the main window, with the panel of its scopes.
    struct Archive
    {
        Archive(MdiMainWindow& window, const QString& path)
            : navi  (window.getNaviOfflineScopes())
            , view  (nullptr)
            , logs  (nullptr)
            , scopes(nullptr)
        {
            window.openFile(path);
            LusanTest::waitFor([&]() { view = window.findChild<OfflineLogViewer*>(); return (view != nullptr); });
            logs   = (view != nullptr) ? view->getLoggingModel() : nullptr;
            scopes = qobject_cast<LoggingScopesModelBase*>(navi.findChild<QTreeView*>()->model());
        }

        ~Archive(void)
        {
            if (view != nullptr)
            {
                view->setModified(false);
                view->parentWidget()->close();
                QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                QApplication::processEvents();
            }
        }

        bool isReady(void) const
        {
            return (logs != nullptr) && (scopes != nullptr);
        }

        QModelIndex process(void) const
        {
            return scopes->index(0, 0, scopes->getRootIndex());
        }

        //!< The first scope of the process.
        QModelIndex scope(void) const
        {
            QModelIndex result{ process() };
            while (scopes->rowCount(result) > 0)
            {
                result = scopes->index(0, 0, result);
            }

            return result;
        }

        //!< Counts the logs that belong to a scope. The line that reports the process has none.
        int scopeLogs(void) const
        {
            int result{ 0 };
            for (int row = 0; row < logs->rowCount(); ++row)
            {
                const areg::LogEntry* entry{ logs->getLogData(static_cast<uint32_t>(row)) };
                result += ((entry != nullptr) && (entry->logScopeId != 0u)) ? 1 : 0;
            }

            return result;
        }

        //!< The first row of the table that belongs to a scope, or -1.
        int scopeRow(void) const
        {
            const QAbstractItemModel* shown{ view->getLoggingTable()->model() };
            for (int i = 0; (shown != nullptr) && (i < shown->rowCount()); ++i)
            {
                const areg::LogEntry* entry{ logs->getLogData(static_cast<uint32_t>(LoggingModelBase::toLogModelIndex(shown->index(i, 0)).row())) };
                if ((entry != nullptr) && (entry->logScopeId != 0u))
                    return i;
            }

            return -1;
        }

        QToolButton* tool(const QString& name) const
        {
            for (QToolButton* button : navi.findChildren<QToolButton*>())
            {
                if (button->accessibleName() == name)
                    return button;
            }

            return nullptr;
        }

        void expect(int count, const QString& what) const
        {
            LusanTest::waitFor([&]() { return scopeLogs() == count; });
            const int shown{ scopeLogs() };
            check(shown == count, QStringLiteral("%1: %2 logs shown, %3 expected").arg(what).arg(shown).arg(count));
        }

        NaviOfflineLogsScopes&  navi;
        OfflineLogViewer*       view;
        LoggingModelBase*       logs;
        LoggingScopesModelBase* scopes;
    };
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);

    QTemporaryDir dir;
    const QString path{ dir.filePath(QStringLiteral("scopes.sqlog")) };
    check(writeArchive(path), QStringLiteral("the archive is written"));

    MdiMainWindow window;
    window.resize(1400, 900);
    window.show();
    QApplication::processEvents();

    const auto run = [&](const char* what, const std::function<void(Archive&)>& steps)
    {
        std::printf("--- %s\n", what);
        Archive archive(window, path);
        check(archive.isReady(), QStringLiteral("the archive is open"));
        if (archive.isReady())
        {
            archive.expect(8, QStringLiteral("an archive opens unfiltered"));
            steps(archive);
        }
    };

    run("the process switched off", [](Archive& archive)
    {
        archive.scopes->setLogPriority(archive.process(), bits(ePrio::PrioNotset));
        archive.expect(0, QStringLiteral("no log is left"));
    });

    run("the process limited to errors", [](Archive& archive)
    {
        archive.scopes->setLogPriority(archive.process(), bits(ePrio::PrioError));
        archive.expect(2, QStringLiteral("the error of each scope"));
    });

    run("one scope switched off", [](Archive& archive)
    {
        archive.scopes->setLogPriority(archive.scope(), bits(ePrio::PrioNotset));
        archive.expect(4, QStringLiteral("the logs of the other scope"));
    });

    run("refresh and reset filters", [](Archive& archive)
    {
        archive.scopes->setLogPriority(archive.scope(), bits(ePrio::PrioError));
        archive.expect(5, QStringLiteral("one scope limited to errors"));
        archive.scopes->setScopeShown(archive.scope(), false);
        check(archive.scopes->hasHiddenScopes(), QStringLiteral("a scope is hidden"));

        QToolButton* refresh{ archive.tool(QStringLiteral("Refresh and reset filters")) };
        check(refresh != nullptr, QStringLiteral("the panel offers the refresh button"));
        if (refresh != nullptr)
        {
            check(refresh->isEnabled(), QStringLiteral("the refresh button is enabled while an archive is open"));
            refresh->click();
            archive.expect(8, QStringLiteral("every log is back"));
            check(archive.scopes->hasHiddenScopes() == false, QStringLiteral("every scope is shown"));

            // The panel and the logs have to agree afterwards.
            archive.scopes->removLogPriority(archive.scope(), bits(ePrio::PrioDebug));
            archive.expect(7, QStringLiteral("only the debug log of one scope is removed"));
        }
    });

    run("a whole process hidden and shown through the window", [](Archive& archive)
    {
        constexpr ITEM_ID Process{ 256 };
        int filtered{ 0 };
        QObject::connect(archive.logs, &LoggingModelBase::signalRefusedScopesChanged, archive.view, [&filtered]() { ++filtered; });
        check(archive.view->sourceShownState(Process) == Qt::CheckState::Checked, QStringLiteral("the process is shown first"));

        check(archive.view->setSourcesShown({ { Process, false } }), QStringLiteral("the window finds the process"));
        check(filtered == 1, QStringLiteral("the rows are filtered once: %1").arg(filtered));
        check(archive.scopeRow() == -1, QStringLiteral("no row of the process is drawn"));
        check(archive.view->sourceShownState(Process) == Qt::CheckState::Unchecked, QStringLiteral("the process is hidden"));
        check(archive.process().siblingAtColumn(LoggingScopesModelBase::ColumnShow).data(Qt::CheckStateRole).toInt() == Qt::CheckState::Unchecked, QStringLiteral("the check box of the panel is cleared"));

        archive.scopes->setScopeShown(archive.scope(), true);
        check(archive.view->sourceShownState(Process) == Qt::CheckState::PartiallyChecked, QStringLiteral("one scope shown leaves the process partly shown"));
        check(archive.view->setSourcesShown({ { Process, true } }) && (archive.scopeRow() >= 0), QStringLiteral("the rows are back"));
        check(archive.scopes->hasHiddenScopes() == false, QStringLiteral("every scope is shown again"));
        check(archive.view->setSourcesShown({ { Process + 1, false } }) == false, QStringLiteral("an unknown process is refused"));
    });

    run("all filters of the window read and set at once", [](Archive& archive)
    {
        using eColumn = LoggingModelBase::eColumn;
        int changes{ 0 };
        QObject::connect(archive.view, &LogViewerBase::signalFiltersChanged, archive.view, [&changes]() { ++changes; });
        const LogViewerBase::sViewFilters none{ archive.view->viewFilters() };
        check(none.picked.isEmpty() && none.phrases.isEmpty() && (none.priority == 0) && none.hidden.isEmpty(), QStringLiteral("a new window has no filters"));

        check(archive.logs->refusedScopes().isEmpty(), QStringLiteral("no scope is hidden"));
        archive.scopes->setScopeShown(archive.scope(), false);
        check(archive.logs->refusedScopes().value(256).size() == 1, QStringLiteral("one scope of the process is hidden"));
        const LogViewerBase::sViewFilters scope{ archive.view->viewFilters() };
        check((scope.hidden.size() == 1) && (scope.hidden.value(QStringLiteral("app")).size() == 1), QStringLiteral("the hidden scope is listed under its process"));

        LogViewerBase::sViewFilters all{ scope };
        all.phrases.insert(eColumn::LogColumnMessage, NELusanCommon::FilterString{ QStringLiteral("LINE"), false, false, false });
        all.picked.insert(eColumn::LogColumnSource, NELusanCommon::FilterList{ NELusanCommon::FilterData{ QStringLiteral("app"), std::make_any<NELusanCommon::sLogOwner>(NELusanCommon::sLogOwner{ "app", "" }), true } });
        all.priority = static_cast<uint16_t>(bits(ePrio::PrioError) | bits(ePrio::PrioFatal));
        const auto rows{ [&archive]() { return archive.view->getViewFilter()->rowCount(); } };
        check(archive.view->setViewFilters(all), QStringLiteral("the window sets the filters"));
        check(changes > 0, QStringLiteral("the window reports the change"));
        check(rows() == 1, QStringLiteral("the error of the shown scope is left: %1").arg(rows()));

        const LogViewerBase::sViewFilters back{ archive.view->viewFilters() };
        check((back.hidden == all.hidden) && (back.priority == all.priority), QStringLiteral("scopes and priority are read back"));
        check(back.phrases.value(eColumn::LogColumnMessage).text == QStringLiteral("LINE"), QStringLiteral("the text is read back"));
        check(back.picked.value(eColumn::LogColumnSource).size() == 1, QStringLiteral("the process is read back"));

        check(archive.view->setHiddenNodes({ { QStringLiteral("app"), { QString() } } }), QStringLiteral("the window hides a whole process"));
        check(archive.view->sourceShownState(256) == Qt::CheckState::Unchecked, QStringLiteral("the process is hidden"));
        check(archive.view->setHiddenNodes({ { QStringLiteral("other"), { QString() } } }), QStringLiteral("a process that is not in the log is no error"));
        check(archive.scopes->hasHiddenScopes() == false, QStringLiteral("every scope is shown"));

        check(archive.view->setViewFilters(LogViewerBase::sViewFilters()), QStringLiteral("the window drops all filters"));
        check(rows() == archive.logs->rowCount(), QStringLiteral("every row is back"));
        check(archive.view->getViewFilter()->hasWindowFilters() == false, QStringLiteral("no filter is left"));
    });

    run("the menu of a log row", [](Archive& archive)
    {
        const int row{ archive.scopeRow() };
        check(row >= 0, QStringLiteral("a row of a scope is shown"));
        if (row < 0)
            return;

        bool priority{ false };
        const std::function<void(const QMenu&)> look = [&priority, &look](const QMenu& menu) {
                for (const QAction* action : menu.actions())
                {
                    priority = priority || action->text().startsWith(QStringLiteral("&Priority"));
                    if (action->menu() != nullptr)
                        look(*action->menu());
                }
            };

        const QList<LoggingModelBase::eColumn> before{ archive.logs->getActiveColumns() };
        const QString title{ LoggingModelBase::getHeaderList()[static_cast<int>(LoggingModelBase::eColumn::LogColumnTimestamp)] };
        const bool picked{ LusanTest::chooseInRowMenu(*archive.view->getLoggingTable(), row
                                          , [&title](const QAction& action) { return (action.text() == title) && LusanTest::inMenu(action, QStringLiteral("Columns")); }
                                          , look) };

        check(priority, QStringLiteral("the row menu offers the priority of the scope of the row"));
        check(picked, QStringLiteral("the time column is picked in the row menu"));
        check(archive.logs->getActiveColumns() != before, QStringLiteral("the picked column is shown or hidden"));
        archive.expect(8, QStringLiteral("every log is still shown"));
    });

    run("a priority picked in the menu of a log row", [](Archive& archive)
    {
        const int row{ archive.scopeRow() };
        check(row >= 0, QStringLiteral("a row of a scope is shown"));
        if (row < 0)
            return;

        const bool picked{ LusanTest::chooseInRowMenu(*archive.view->getLoggingTable(), row
                                          , [](const QAction& action) { return (action.text() == QStringLiteral("&Error")) && LusanTest::inMenu(action, QStringLiteral("&Priority")); }) };

        check(picked, QStringLiteral("the error priority is picked in the row menu"));
        archive.expect(5, QStringLiteral("the scope of the row is limited to errors"));
    });

    run("close log file", [](Archive& archive)
    {
        QToolButton* close{ archive.tool(QStringLiteral("Close log file")) };
        check(close != nullptr, QStringLiteral("the panel offers the close button"));
        if (close != nullptr)
        {
            check(close->isEnabled(), QStringLiteral("the close button is enabled while an archive is open"));
            close->click();
            archive.expect(0, QStringLiteral("the window shows no logs"));
            check(archive.logs->isOperable() == false, QStringLiteral("the archive is closed"));
            check(close->isEnabled() == false, QStringLiteral("there is nothing left to close"));
        }
    });

    std::printf("--- a log window closed while another window is active\n");
    {
        QWidget other;
        {
            Archive archive(window, path);
            check(archive.isReady() && (archive.navi.getLoggingModel() == archive.logs), QStringLiteral("the panel shows the logs of the window"));
            other.show();
            other.activateWindow();
            LusanTest::waitFor([&]() { return window.isActiveWindow() == false; });
            check(window.isActiveWindow() == false, QStringLiteral("another window is active"));
        }

        check(window.getNaviOfflineScopes().getLoggingModel() == nullptr, QStringLiteral("the panel lets go of the logs of a closed window"));
        other.hide();
        window.activateWindow();
        Archive again(window, path);
        check(again.isReady() && (again.navi.getLoggingModel() == again.logs), QStringLiteral("the next window gives the panel its logs"));
    }

    std::printf("--- a log file that changes while it is open asks nothing\n");
    {
        Archive archive(window, path);
        check(archive.isReady(), QStringLiteral("the archive is open"));
        QFile file(path);
        const bool touched{ file.open(QIODevice::ReadWrite) && file.setFileTime(QDateTime::currentDateTime().addSecs(120), QFileDevice::FileModificationTime) };
        file.close();
        check(touched, QStringLiteral("the time of the file changes"));

        bool asked{ false };
        QTimer watch;
        QObject::connect(&watch, &QTimer::timeout, &watch, [&asked]()
            {
                QWidget* modal{ QApplication::activeModalWidget() };
                if (modal != nullptr)
                {
                    asked = true;
                    modal->close();
                }
            });
        watch.start(20);
        emit qGuiApp->applicationStateChanged(Qt::ApplicationState::ApplicationActive);
        LusanTest::letPass(1500);
        watch.stop();
        check(asked == false, QStringLiteral("no reload question for a log file"));
    }

    std::printf("--- a closed log window that waits for its deletion ignores new row marks\n");
    {
        Archive archive(window, path);
        check(archive.isReady(), QStringLiteral("the archive is open"));
        QPointer<OfflineLogViewer> closed(archive.view);
        if (closed != nullptr)
        {
            closed->setModified(false);
            closed->parentWidget()->close();
            archive.view = nullptr;
            check(closed != nullptr, QStringLiteral("the closed window is deleted later"));
            if (closed != nullptr)
            {
                closed->setRowMarks(LogHitMap::RowMarks{ { 1u, LogHitMap::sRowMark{ QColor(Qt::red), 1 } } });
                closed->setRowMarks(LogHitMap::RowMarks{ });
            }

            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            QApplication::processEvents();
            check(closed == nullptr, QStringLiteral("the closed window is deleted"));
        }
    }

    std::printf("Done: %d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
