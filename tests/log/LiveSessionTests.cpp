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
 *  \file        tests/log/LiveSessionTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan tests, a live log session with a real log collector: pause, resume, stop,
 *               restart and the loss of the collector. The collector of the test has its own port.
 *
 *  Usage:  lusan_live_session_tests <path of logcollector> <path of lusan.init>
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/LogCollectorClient.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/data/log/LogObserver.hpp"
#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviLiveLogsScopes.hpp"
#include "lusan/view/log/LiveLogViewer.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "tests/common/TestFolder.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/appbase/Application.hpp"

#include <QApplication>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMap>
#include <QPointer>
#include <QProcess>
#include <QStandardPaths>
#include <QToolButton>

#include <cstdio>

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
            std::fflush(stdout);
        }
    }

    //!< Writes a copy of the configuration under the given name, where the given keys have the given values.
    //!< Returns the path of the copy, or an empty string if it is not written.
    QString writeConfig(const QString& original, const QString& name, const QMap<QByteArray, QByteArray>& values)
    {
        QFile source(original);
        if (source.open(QIODevice::ReadOnly) == false)
            return QString();

        QByteArray content;
        while (source.atEnd() == false)
        {
            const QByteArray line{ source.readLine() };
            if (values.contains(line.left(line.indexOf('=')).trimmed()) == false)
            {
                content += line;
            }
        }

        for (auto it = values.cbegin(); it != values.cend(); ++it)
        {
            content += "\n" + it.key() + " = " + it.value() + "\n";
        }

        const QString path{ QDir(LusanTest::testFolder()).filePath(name) };
        QFile copy(path);
        return (copy.open(QIODevice::WriteOnly) && (copy.write(content) == content.size()) ? path : QString());
    }

    //!< Checks that the live session writes an existing log file in the given folder.
    void checkLogFile(const QString& file, const QString& folder)
    {
        const QFileInfo info(file);
        const bool isWritten{ info.isFile() && (QDir::cleanPath(info.absolutePath()) == QDir::cleanPath(folder)) };
        check(isWritten, "the log file is in the configured folder");
        if (isWritten == false)
        {
            std::printf("         log file: '%s'\n         folder  : '%s'\n", qPrintable(file), qPrintable(folder));
            std::fflush(stdout);
        }
    }

    //!< Handles the events which are already on the way, also the ones other threads still deliver.
    void settle(void)
    {
        LusanTest::letPass(500);
    }
}

#define CHECK(cond)  check((cond), #cond)

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);

    if (argc < 3)
    {
        std::printf("Usage: lusan_live_session_tests <path of logcollector> <path of lusan.init>\n");
        return 2;
    }

    const uint16_t port{ static_cast<uint16_t>(20000 + (QCoreApplication::applicationPid() % 20000)) };
    const QByteArray logs{ QDir(LusanTest::testFolder()).filePath(QStringLiteral("logs")).toUtf8() };
    const QMap<QByteArray, QByteArray> network{ { "logger::*::address::tcpip", "127.0.0.1" }, { "logger::*::port::tcpip", QByteArray::number(port) } };
    QMap<QByteArray, QByteArray> observer{ network };
    observer.insert("log::*::enable::db"  , "true");
    observer.insert("log::*::db::engine"  , "sqlite3");
    observer.insert("log::*::db::name"    , "log_%time%.sqlog");
    observer.insert("log::*::db::location", logs);
    const QString original{ QString::fromLocal8Bit(argv[2]) };
    const QString collectorConfig{ writeConfig(original, QStringLiteral("collector.init"), network) };
    const QString lusanConfig{ writeConfig(original, QStringLiteral("lusan.init"), observer) };
    if (collectorConfig.isEmpty() || lusanConfig.isEmpty())
    {
        std::printf("  [FAIL] the configuration of the test is not written\n");
        return 1;
    }

    QProcess collector;
    collector.setProcessChannelMode(QProcess::ProcessChannelMode::MergedChannels);
    collector.start(QString::fromLocal8Bit(argv[1]), QStringList{ QStringLiteral("--load=") + collectorConfig });
    CHECK(collector.waitForStarted());

    {
        MdiMainWindow window;
        window.resize(1600, 1000);
        window.show();
        QApplication::processEvents();

        NaviLiveLogsScopes& scopes{ window.getNaviLiveScopes() };
        // The first configuration loaded by a program stays, so the application goes on with this one.
        areg::Application::setup(false, true, false, true, false, NELusanCommon::toFrameworkPath(lusanConfig).c_str());
        if (LogCollectorClient::getInstance().config_logger_port() != port)
        {
            // Without its own port the test would reach a collector that is in use.
            std::printf("  [FAIL] the configuration of the test is not loaded\n");
            collector.kill();
            collector.waitForFinished();
            return 1;
        }


        const auto isLive = [&window]() {
                return (window.getLiveLogViewer() != nullptr) && window.getLiveLogViewer()->isServiceConnected() && LogObserver::isConnected();
            };

        std::printf("[connect] the live window records the session\n");
        QToolButton* connectButton{ nullptr };
        for (QToolButton* button : scopes.findChildren<QToolButton*>())
        {
            connectButton = (connectButton == nullptr) && button->isCheckable() && button->toolTip().contains(QStringLiteral("log collector")) ? button : connectButton;
        }

        CHECK(connectButton != nullptr);
        if (connectButton != nullptr)
        {
            connectButton->click();
        }

        const bool connected{ LusanTest::waitFor([&]() { return isLive() && (LogObserver::getActiveDatabase().isEmpty() == false); }, 30000) };
        CHECK(connected);
        if (connected)
        {
            const QPointer<LiveLogViewer> live{ window.getLiveLogViewer() };
            CHECK(LogObserver::getConnectedPort() == port);
            const QString file{ LogObserver::getActiveDatabase() };
            checkLogFile(file, QString::fromUtf8(logs));

            std::printf("[pause] the session stays connected and keeps its log file\n");
            live->getSessionBar()->ctrlPause()->click();
            settle();
            CHECK(live.isNull() == false);
            CHECK(isLive() && (window.getLiveLogViewer() == live));
            CHECK(LogObserver::getActiveDatabase() == file);
            CHECK((live.isNull() == false) && live->getSessionBar()->ctrlPause()->isChecked());

            if (live.isNull() == false)
            {
                std::printf("[resume] the session goes on in the same log file\n");
                live->getSessionBar()->ctrlPause()->click();
                settle();
                CHECK(isLive() && (LogObserver::getActiveDatabase() == file));
                CHECK((live.isNull() == false) && (live->getSessionBar()->ctrlPause()->isChecked() == false));
            }

            if (live.isNull() == false)
            {
                std::printf("[stop] the log file closes, the connection stays\n");
                live->getSessionBar()->ctrlStop()->click();
                settle();
                CHECK(isLive() && (window.getLiveLogViewer() == live));
                CHECK((live.isNull() == false) && live->getSessionBar()->ctrlStop()->isChecked());
                CHECK((live.isNull() == false) && (live->getSessionBar()->ctrlPause()->isEnabled() == false));
            }

            if (live.isNull() == false)
            {
                std::printf("[restart] the session goes on in a new log file\n");
                live->getSessionBar()->ctrlStop()->click();
                settle();
                CHECK(isLive() && (window.getLiveLogViewer() == live));
                CHECK((LogObserver::getActiveDatabase().isEmpty() == false) && (LogObserver::getActiveDatabase() != file));
                CHECK((live.isNull() == false) && live->getSessionBar()->ctrlPause()->isEnabled());
            }

            if (live.isNull() == false)
            {
                std::printf("[toggle] a button switched by a screen reader acts like a pressed one\n");
                live->getSessionBar()->ctrlPause()->toggle();
                settle();
                CHECK(LogObserver::getComponent() != nullptr);
                CHECK(log_observer_is_started() == false);
                if (live.isNull() == false)
                {
                    live->getSessionBar()->ctrlPause()->toggle();
                    settle();
                    CHECK(log_observer_is_started());
                }
            }
        }

        if (connected)
        {
            std::printf("[settings] the next session uses the folder set after the last one\n");
            connectButton->click();
            CHECK(LusanTest::waitFor([&]() { return (window.getLiveLogViewer() == nullptr) && (LogObserver::getComponent() == nullptr); }));
            settle();

            const QString changed{ QDir(LusanTest::testFolder()).filePath(QStringLiteral("changed")) };
            LogCollectorClient::getInstance().set_config_logger_database_location(changed.toStdString());
            connectButton->click();
            CHECK(LusanTest::waitFor(isLive));
            checkLogFile(LogObserver::getActiveDatabase(), changed);
        }

        std::printf("[lost] a session paused by the user still ends when the collector ends\n");
        if (isLive())
        {
            window.getLiveLogViewer()->getSessionBar()->ctrlPause()->click();
            settle();
        }

        collector.kill();
        CHECK(collector.waitForFinished());
        CHECK(LusanTest::waitFor([&]() { return (window.getLiveLogViewer() == nullptr); }, 30000));
        settle();
        CHECK(LogObserver::isConnected() == false);
        window.close();
        QApplication::processEvents();
    }

    std::printf("\n%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
