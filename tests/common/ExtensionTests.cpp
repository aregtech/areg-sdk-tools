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
 *  \file        tests/common/ExtensionTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       What the extension registry and the anchors of the main window promise:
 *
 *                 1. The registry calls only initialized extensions, in the order of their
 *                    priority, once per extension, and shuts them down in reverse order.
 *                    An extension that refuses to initialize takes no part.
 *                 2. Each extension keeps its state in its own settings group.
 *                 3. With no extension the main window carries nothing more than before.
 *                    With one, every anchor carries exactly what the extension added, at
 *                    the place the anchor names.
 *                 4. The title, the style sheet and the settings dialog take what the
 *                    extension supplies, and a page of the extension can refuse OK.
 *                 5. The pages of an extension are the last tabs of the Output Window and
 *                    live as long as the main window, which tells when a window becomes active.
 *                 6. The filter panel and the row test of an extension replace those of the
 *                    Duration column.
 *
 *  Usage: lusan_extension_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/app/NEAppEdition.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/ext/IELusanExtension.hpp"
#include "lusan/ext/LusanExtensions.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/OptionPageBase.hpp"
#include "lusan/view/common/OutputDock.hpp"
#include "lusan/view/common/ProjectSettings.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMGraphicsView.hpp"
#include "lusan/view/sm/SMScene.hpp"
#include "lusan/view/sm/SMStateItem.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/log/LiveLogViewer.hpp"
#include "lusan/view/log/LogFilterWidgets.hpp"
#include "lusan/view/log/LogTableHeader.hpp"
#include "lusan/view/log/LogViewerBase.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"

#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include "tests/common/MenuTestEnv.hpp"
#include "tests/common/TestFolder.hpp"
#include "tests/common/UiTestEnv.hpp"

#include <QAbstractItemModel>
#include <QAction>
#include <QApplication>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QListView>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QPointer>
#include <QPushButton>
#include <QSettings>
#include <QStackedWidget>
#include <QStandardPaths>
#include <QStatusBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QUrl>

#include <cstdio>
#include <cstring>
#include <vector>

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

    //!< The text of the entry the test extension adds at an anchor.
    QString anchorText(NELusanExt::eAnchor anchor)
    {
        return QStringLiteral("ext-anchor-%1").arg(static_cast<int>(anchor));
    }

    //!< The text of the entry the test extension adds to the menu of a log row.
    const QString RowEntry{ QStringLiteral("ext-log-row") };

    //!< The text of the entry the test extension adds to the menu of the diagram.
    const QString CanvasEntry{ QStringLiteral("ext-canvas") };

    //!< Writes a log file with one process and one log.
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

        areg::LogEntry entry{ };
        entry.logMsgType     = areg::LogMessageType::MessageText;
        entry.logMessagePrio = areg::LogPriority::PrioInfo;
        entry.logDataType    = areg::LogDataType::Remote;
        entry.logCookie      = Process;
        entry.logModuleId    = Process;
        entry.logThreadId    = 2u;
        entry.logTimestamp   = 1000;
        entry.logReceived    = 1000;
        entry.logMessageLen  = 4u;
        entry.logModuleLen   = 3u;
        entry.logThreadLen   = 6u;
        std::memcpy(entry.logMessage, "line"  , 5);
        std::memcpy(entry.logModule , "app"   , 4);
        std::memcpy(entry.logThread , "worker", 7);
        db.log_message(entry);
        db.commit(true);
        db.disconnect();
        return true;
    }

    //!< A settings page that counts what the dialog asks of it.
    class TestPage : public OptionPageBase
    {
    public:
        explicit TestPage(QDialog* parent)
            : OptionPageBase(parent)
        {
        }

        void applyChanges() override
        {
            ++applied;
        }

        void warnMessage() override
        {
            ++warned;
        }

        int applied{ 0 };
        int warned{ 0 };
    };

    //!< A Duration filter that refuses every text but a number.
    class TestDurationPanel : public LogTextFilterBase
    {
    public:
        explicit TestDurationPanel(QWidget* parent)
            : LogTextFilterBase(false, parent)
        {
        }

    protected:
        bool acceptsText(const QString& text) override
        {
            bool isNumber{ false };
            text.toUInt(&isNumber);
            return isNumber;
        }
    };

    //!< A log model with three logs that last 10, 20 and 30 microseconds.
    class ThreeLogsModel : public LiveLogsModel
    {
    public:
        ThreeLogsModel()
        {
            std::vector<areg::SharedBuffer> logs;
            for (uint32_t duration : { 10u, 20u, 30u })
            {
                areg::LogEntry entry{ };
                entry.logMsgType     = areg::LogMessageType::MessageText;
                entry.logMessagePrio = areg::LogPriority::PrioInfo;
                entry.logDataType    = areg::LogDataType::Remote;
                entry.logDuration    = duration;
                areg::SharedBuffer buffer;
                buffer.reserve(static_cast<uint32_t>(sizeof(areg::LogEntry)), false);
                buffer.set_size_used(static_cast<uint32_t>(sizeof(areg::LogEntry)));
                buffer.move_to_begin();
                std::memcpy(buffer.buffer(), &entry, areg::log_entry_size(entry));
                logs.push_back(buffer);
            }

            std::vector<uint32_t> ids(logs.size(), 0u);
            appendLogBatch(std::move(logs), std::move(ids), mLoadGeneration);
        }
    };

    //!< An extension that records every call and, when asked, adds one entry at each anchor.
    class TestExtension : public IELusanExtension
    {
    public:
        TestExtension(const QString& name, int priority, bool accept, QStringList& journal)
            : mName(name)
            , mPriority(priority)
            , mAccept(accept)
            , mJournal(journal)
        {
        }

        QString name() const override
        {
            return mName;
        }

        int priority() const override
        {
            return mPriority;
        }

        bool initialize(LusanApplication& /*app*/) override
        {
            mJournal.append(QStringLiteral("init:") + mName);
            return mAccept;
        }

        void shutdown() override
        {
            mJournal.append(QStringLiteral("down:") + mName);
        }

        void populateMenu(NELusanExt::eAnchor anchor, QMenu& menu, MdiMainWindow& /*mainWindow*/) override
        {
            ++menuCalls;
            if (addEntries)
            {
                QAction* entry{ menu.addAction(anchorText(anchor)) };
                if (anchor == NELusanExt::eAnchor::HelpEnd)
                {
                    entry->setShortcut(helpKey);
                }
            }
        }

        void populateToolBar(NELusanExt::eAnchor anchor, QToolBar& toolBar, MdiMainWindow& /*mainWindow*/) override
        {
            if (addEntries)
            {
                toolBar.addAction(anchorText(anchor));
            }
        }

        void populateStatusBar(NELusanExt::eAnchor /*anchor*/, QStatusBar& statusBar, MdiMainWindow& /*mainWindow*/) override
        {
            if (addEntries)
            {
                QLabel* label = new QLabel(QStringLiteral("ext"), &statusBar);
                label->setObjectName(QStringLiteral("extStatus"));
                statusBar.addPermanentWidget(label);
            }
        }

        QList<NELusanExt::sOptionPage> optionPages(QDialog& dialog) override
        {
            if (addEntries == false)
                return QList<NELusanExt::sOptionPage>();

            page = new TestPage(&dialog);
            return QList<NELusanExt::sOptionPage>{ NELusanExt::sOptionPage{ QStringLiteral("Extension Page"), page } };
        }

        QList<NELusanExt::sOutputPage> outputPages(OutputDock& dock, MdiMainWindow& /*mainWindow*/) override
        {
            ++outputCalls;
            if (addEntries == false)
                return QList<NELusanExt::sOutputPage>();

            outputPage = new QLabel(QStringLiteral("output"), &dock);
            return QList<NELusanExt::sOutputPage>{ NELusanExt::sOutputPage{ QStringLiteral("Extension Output"), outputPage, isLogPage }
                                                 , NELusanExt::sOutputPage{ QStringLiteral("No Page"), nullptr } };
        }

        QString themeOverlay(OptionsManager::eAppTheme /*theme*/) const override
        {
            return overlay;
        }

        QString editionInfo() const override
        {
            return edition;
        }

        QStringList aboutDetails() const override
        {
            return about;
        }

        void saveSessionState(QSettings& settings) const override
        {
            settings.setValue(QStringLiteral("value"), state);
        }

        void restoreSessionState(const QSettings& settings) override
        {
            restoredGroup = settings.group();
            restored = settings.value(QStringLiteral("value")).toString();
        }

        void attachLogViewer(LogViewerBase& viewer, MdiMainWindow& /*mainWindow*/) override
        {
            attached.append(&viewer);
        }

        void populateLogRowMenu(QMenu& menu, const NELusanExt::sLogRow& row) override
        {
            rows.append(row);
            if (addEntries)
            {
                menu.addAction(RowEntry);
            }
        }

        void populateCanvasMenu(QMenu& menu, const NELusanExt::sCanvasPlace& place) override
        {
            places.append(place);
            if (addEntries)
            {
                menu.addAction(CanvasEntry);
            }
        }

        LogFilterBase* createDurationFilter(QWidget& parent) override
        {
            return addEntries ? new TestDurationPanel(&parent) : nullptr;
        }

        NELusanExt::LogTest durationFilterTest(const QString& text) const override
        {
            if (addEntries == false)
                return NELusanExt::LogTest();

            const uint32_t wanted{ text.toUInt() };
            return [wanted](const areg::LogEntry& log) { return log.logDuration == wanted; };
        }

        bool        addEntries{ false };
        QKeySequence helpKey;   //!< The key of the entry in the Help menu.
        int         menuCalls{ 0 };
        QString     overlay;
        QString     edition;
        QStringList about;
        QString     state;
        QString     restored;
        QString     restoredGroup;
        TestPage*   page{ nullptr };
        int         outputCalls{ 0 };
        QPointer<QWidget> outputPage;
        bool    isLogPage{ false };
        QList<LogViewerBase*> attached;
        QList<NELusanExt::sLogRow> rows;
        QList<NELusanExt::sCanvasPlace> places;

    private:
        QString         mName;
        int             mPriority;
        bool            mAccept;
        QStringList&    mJournal;
    };

    //!< The top level menu of the main window with the given title.
    QMenu* topMenu(MdiMainWindow& window, const QString& title)
    {
        const QList<QAction*> actions{ window.menuBar()->actions() };
        for (QAction* action : actions)
        {
            if ((action->menu() != nullptr) && (action->text() == title))
                return action->menu();
        }

        return nullptr;
    }

    //!< The toolbar of the main window with the given title.
    QToolBar* mainToolBar(MdiMainWindow& window, const QString& title)
    {
        const QList<QToolBar*> bars{ window.findChildren<QToolBar*>(QString(), Qt::FindDirectChildrenOnly) };
        for (QToolBar* bar : bars)
        {
            if (bar->windowTitle() == title)
                return bar;
        }

        return nullptr;
    }

    int actionCount(QWidget* widget)
    {
        return (widget != nullptr ? static_cast<int>(widget->actions().size()) : -1);
    }

    //!< The position of the action with the text, or -1.
    int indexOf(QWidget* widget, const QString& text)
    {
        if (widget == nullptr)
            return -1;

        const QList<QAction*> actions{ widget->actions() };
        for (int i = 0; i < static_cast<int>(actions.size()); ++i)
        {
            if (actions[i]->text() == text)
                return i;
        }

        return -1;
    }

    int countOf(QWidget* widget, const QString& text)
    {
        int result{ 0 };
        if (widget != nullptr)
        {
            const QList<QAction*> actions{ widget->actions() };
            for (QAction* action : actions)
            {
                result += (action->text() == text) ? 1 : 0;
            }
        }

        return result;
    }

    //!< The texts of the tabs of the Output Window, in their order.
    QStringList outputTabs(MdiMainWindow& window)
    {
        QStringList result;
        OutputDock* dock{ window.findChild<OutputDock*>() };
        for (int i = 0; (dock != nullptr) && (i < dock->getTabWidget().count()); ++i)
        {
            result.append(dock->getTabWidget().tabText(i));
        }

        return result;
    }

    //!< The number of entries of each surface of the main window that holds an anchor.
    struct sSurfaceCounts
    {
        int file{ 0 };
        int edit{ 0 };
        int view{ 0 };
        int tools{ 0 };
        int help{ 0 };
        int barFile{ 0 };
        int barEdit{ 0 };
        int barView{ 0 };
        int status{ 0 };
    };

    sSurfaceCounts countSurfaces(MdiMainWindow& window)
    {
        sSurfaceCounts counts;
        counts.file     = actionCount(topMenu(window, QStringLiteral("&File")));
        counts.edit     = actionCount(topMenu(window, QStringLiteral("&Edit")));
        counts.view     = actionCount(topMenu(window, QStringLiteral("&View")));
        counts.tools    = actionCount(topMenu(window, QStringLiteral("&Tools")));
        counts.help     = actionCount(topMenu(window, QStringLiteral("&Help")));
        counts.barFile  = actionCount(mainToolBar(window, QStringLiteral("File")));
        counts.barEdit  = actionCount(mainToolBar(window, QStringLiteral("Edit")));
        counts.barView  = actionCount(mainToolBar(window, QStringLiteral("View")));
        counts.status   = static_cast<int>(window.statusBar()->findChildren<QWidget*>(QString(), Qt::FindDirectChildrenOnly).size());
        return counts;
    }

    //!< Checks the entry of a page: present with the address, or absent if there is no address.
    void checkHelpPage(QMenu* help, const QString& text, const QString& address)
    {
        const int index{ indexOf(help, text) };
        if (address.isEmpty())
        {
            check(index < 0, "a Help page without an address has no entry");
            return;
        }

        check(index >= 0, "a Help page with an address has an entry");
        if (index >= 0)
        {
            const QUrl url{ help->actions().at(index)->data().toUrl() };
            check(url == QUrl(address), "the Help entry opens the configured address");
            check(url.isValid() && (url.scheme() == QStringLiteral("https")), "the Help page is a secure web address");
        }
    }

    void testHelpMenu()
    {
        std::printf("[help menu] the pages, the shortcut and the About entries\n");

        MdiMainWindow window;
        QMenu* help{ topMenu(window, QStringLiteral("&Help")) };
        check(help != nullptr, "the main window has a Help menu");
        if (help == nullptr)
            return;

        checkHelpPage(help, QStringLiteral("&Documentation"), NEAppEdition::documentationUrl());
        checkHelpPage(help, QStringLiteral("&Getting Started"), NEAppEdition::gettingStartedUrl());
        checkHelpPage(help, QStringLiteral("Release &Notes"), NEAppEdition::releaseNotesUrl());
        checkHelpPage(help, QStringLiteral("&Report an Issue") + QChar(0x2026), NEAppEdition::issuesUrl());

        check(NEAppEdition::documentationUrl().isEmpty() == false, "the build names a documentation page");
        const int documentation{ indexOf(help, QStringLiteral("&Documentation")) };
        check((documentation >= 0) && (help->actions().at(documentation)->shortcut() == QKeySequence(Qt::Key_F1)), "F1 opens the documentation");

        check(indexOf(help, QStringLiteral("About &Qt")) == actionCount(help) - 2, "About Qt comes before About Lusan");
        check(indexOf(help, QStringLiteral("&About Lusan")) == actionCount(help) - 1, "About Lusan is the last entry");
    }

    //!< Returns the texts of the Help entries that have the key F1.
    QStringList helpKeyEntries()
    {
        MdiMainWindow window;
        QStringList result;
        const QMenu* help{ topMenu(window, QStringLiteral("&Help")) };
        if (help != nullptr)
        {
            for (const QAction* action : help->actions())
            {
                if (action->shortcuts().contains(QKeySequence(Qt::Key_F1)))
                {
                    result.append(action->text());
                }
            }
        }

        return result;
    }

    void testHelpKey(LusanApplication& app)
    {
        std::printf("[help key] one entry of the Help menu has F1\n");

        const QStringList documentation{ QStringLiteral("&Documentation") };
        check(helpKeyEntries() == documentation, "without an extension F1 opens the documentation");

        QStringList journal;
        TestExtension ext(QStringLiteral("test"), 0, true, journal);
        ext.addEntries = true;
        LusanExtensions::registerExtension(ext);
        LusanExtensions::initialize(app);
        check(helpKeyEntries() == documentation, "an entry without a key leaves F1 to the documentation");

        ext.helpKey = QKeySequence(Qt::Key_F1);
        check(helpKeyEntries() == QStringList{ anchorText(NELusanExt::eAnchor::HelpEnd) }, "an entry with F1 takes the key from the documentation");
        LusanExtensions::unregisterExtension(ext);
        check(helpKeyEntries() == documentation, "after the extension is removed F1 opens the documentation again");
    }

    void testRegistry(LusanApplication& app)
    {
        std::printf("[registry] order, participation and life cycle\n");

        QStringList journal;
        TestExtension alpha(QStringLiteral("alpha"), 10, true, journal);
        TestExtension beta(QStringLiteral("beta"), -5, true, journal);
        TestExtension gamma(QStringLiteral("gamma"), 0, false, journal);
        alpha.overlay = QStringLiteral("A{}");
        alpha.edition = QStringLiteral("Alpha Edition");
        beta.overlay  = QStringLiteral("B{}");
        beta.edition  = QStringLiteral("Beta Edition");
        gamma.overlay = QStringLiteral("C{}");
        gamma.edition = QStringLiteral("Gamma Edition");
        alpha.about   = QStringList{ QStringLiteral("Alpha <1> & co") };
        beta.about    = QStringList{ QStringLiteral("Beta 1"), QStringLiteral("Beta 2") };
        gamma.about   = QStringList{ QStringLiteral("Gamma 1") };

        QMenu menu;
        QDialog dialog;
        MdiMainWindow window;

        check(LusanExtensions::hasExtensions() == false, "an empty registry has no extension");
        check(LusanExtensions::themeOverlay(OptionsManager::eAppTheme::ModernLight).isEmpty(), "an empty registry adds no style rule");
        check(LusanExtensions::editionInfo().isEmpty(), "an empty registry names no edition");
        check(LusanExtensions::aboutDetails().isEmpty(), "an empty registry adds no About line");
        check(MdiMainWindow::aboutText().startsWith(QStringLiteral("<b>Lusan</b>")), "without an edition the About box is headed by the application name");
        {
            const QString about{ MdiMainWindow::aboutText() };
            check(NEAppEdition::copyright().contains(QStringLiteral("Artak Avetyan")), "the copyright notice names the holder");
            check(about.contains(NEAppEdition::copyright().toHtmlEscaped()), "the About box shows the copyright notice");
            check(about.contains(NEAppEdition::license().toHtmlEscaped()) && (NEAppEdition::license().isEmpty() == false), "the About box names the license");
            check(about.contains(QStringLiteral("<a href=\"%1\">").arg(NEAppEdition::homepage())) && (NEAppEdition::homepage().isEmpty() == false), "the About box links the website");
            check(about.contains(QStringLiteral("Qt %1").arg(QString::fromLatin1(qVersion()))) && about.contains(QStringLiteral("The Qt Company Ltd.")), "the About box names Qt with its version and copyright");
            check(about.contains(QStringLiteral("Qt Advanced Docking System")) && about.contains(QStringLiteral("Uwe Kindler")), "the About box names the docking library with its copyright");
            check(about.count(QStringLiteral("LGPL version")) == 2, "the About box names the license of both libraries");
            check(about.contains(QStringLiteral("/licenses\"")), "the About box links the folder of the license texts");
        }
        check(LusanExtensions::optionPages(dialog).isEmpty(), "an empty registry adds no settings page");

        check(LusanExtensions::isRegistered(alpha) == false, "an extension is not registered before it is added");
        LusanExtensions::registerExtension(alpha);
        LusanExtensions::registerExtension(beta);
        LusanExtensions::registerExtension(gamma);
        LusanExtensions::registerExtension(alpha);
        check(LusanExtensions::isRegistered(alpha) && LusanExtensions::isRegistered(gamma), "added extensions are registered");

        check(LusanExtensions::hasExtensions() == false, "a registered extension takes no part before it is initialized");
        check(LusanExtensions::themeOverlay(OptionsManager::eAppTheme::ModernLight).isEmpty(), "no style rule before initialization");
        LusanExtensions::populateMenu(NELusanExt::eAnchor::ToolsEnd, menu, window);
        check(alpha.menuCalls == 0, "no anchor call before initialization");

        LusanExtensions::initialize(app);
        check(journal == QStringList{ QStringLiteral("init:beta"), QStringLiteral("init:gamma"), QStringLiteral("init:alpha") }
             , "extensions are initialized once each, lowest priority value first");
        check(LusanExtensions::hasExtensions(), "an initialized extension takes part");
        check(LusanExtensions::themeOverlay(OptionsManager::eAppTheme::ModernLight) == QStringLiteral("B{}\nA{}")
             , "style rules are joined in priority order, without the extension that refused");
        check(LusanExtensions::editionInfo() == QStringLiteral("Beta Edition"), "the first edition in priority order wins");
        check(LusanExtensions::aboutDetails() == QStringList{ QStringLiteral("Beta 1"), QStringLiteral("Beta 2"), QStringLiteral("Alpha <1> & co") }
             , "About lines are joined in priority order, without the extension that refused");
        {
            const QString about{ MdiMainWindow::aboutText() };
            check(about.startsWith(QStringLiteral("<b>Beta Edition</b>")), "the About box is headed by the edition");
            check(about.contains(QStringLiteral("Beta 1<br>Beta 2<br>Alpha &lt;1&gt; &amp; co")), "the About box lists the lines of the extensions as plain text");
            check(about.contains(QStringLiteral("Gamma 1")) == false, "the About box has no line of the extension that refused");
            check(about.indexOf(QStringLiteral("Alpha &lt;1&gt;")) < about.indexOf(QStringLiteral("<ul>")), "the lines of the extensions come before the document formats");
        }

        LusanExtensions::populateMenu(NELusanExt::eAnchor::ToolsEnd, menu, window);
        check(alpha.menuCalls == 1, "an extension registered twice is called once");
        check(beta.menuCalls == 1, "every active extension is called at an anchor");
        check(gamma.menuCalls == 0, "an extension that refused to initialize is never called");

        LusanExtensions::initialize(app);
        check(journal.size() == 3, "a second initialization does not initialize an extension again");

        QTemporaryDir dir;
        check(dir.isValid(), "a temporary directory for the settings file");
        {
            QSettings settings(dir.filePath(QStringLiteral("ext.ini")), QSettings::IniFormat);
            alpha.state = QStringLiteral("a1");
            beta.state  = QStringLiteral("b1");
            LusanExtensions::saveSessionState(settings);
            settings.sync();

            check(settings.value(QStringLiteral("ext.alpha/value")).toString() == QStringLiteral("a1"), "an extension saves in its own group");
            check(settings.value(QStringLiteral("ext.beta/value")).toString() == QStringLiteral("b1"), "every active extension saves its state");
            check(settings.contains(QStringLiteral("ext.gamma/value")) == false, "an inactive extension saves nothing");
            check(settings.group().isEmpty(), "the settings leave the registry in the root group");

            LusanExtensions::restoreSessionState(settings);
            check(alpha.restored == QStringLiteral("a1"), "an extension reads back what it saved");
            check(alpha.restoredGroup == LusanExtensions::settingsGroup(QStringLiteral("alpha")), "an extension reads inside its own group");
        }

        LusanExtensions::shutdown();
        check(journal.mid(3) == QStringList{ QStringLiteral("down:alpha"), QStringLiteral("down:beta") }
             , "active extensions shut down in reverse order, the refused one is not shut down");
        check(LusanExtensions::hasExtensions() == false, "after shutdown no extension takes part");

        LusanExtensions::initialize(app);
        check(journal.mid(5) == QStringList{ QStringLiteral("init:beta"), QStringLiteral("init:alpha") }
             , "a shut down extension initializes again, the refused one does not");

        LusanExtensions::unregisterExtension(alpha);
        check(journal.last() == QStringLiteral("down:alpha"), "removing an active extension shuts it down");
        LusanExtensions::unregisterExtension(beta);
        LusanExtensions::unregisterExtension(gamma);
        check(LusanExtensions::hasExtensions() == false, "the registry is empty again");
        check(LusanExtensions::isRegistered(alpha) == false, "a removed extension is not registered");
        check(LusanExtensions::editionInfo().isEmpty(), "a removed extension names no edition");
        check(LusanExtensions::aboutDetails().isEmpty(), "a removed extension adds no About line");
    }

    void testMainWindow(LusanApplication& app)
    {
        std::printf("[main window] an empty registry adds nothing, every anchor adds in place\n");

        NEAppThemes::applyTheme(OptionsManager::eAppTheme::ModernLight);
        sSurfaceCounts plain;
        QStringList plainTabs;
        {
            MdiMainWindow window;
            QApplication::processEvents();
            plain = countSurfaces(window);
            plainTabs = outputTabs(window);
            check(plainTabs.size() >= 2, "the Output Window has the tabs of the application");
            check(window.windowTitle() == QStringLiteral("Lusan"), "without an extension the title is the application name");
            check(window.statusBar()->findChild<QLabel*>(QStringLiteral("extStatus")) == nullptr, "without an extension the status bar is unchanged");
        }

        QStringList journal;
        TestExtension ext(QStringLiteral("test"), 0, true, journal);
        ext.addEntries = true;
        ext.overlay = QStringLiteral("QLabel#extStatus { font-weight: bold; }");
        ext.edition = QStringLiteral("Lusan Test Edition");
        LusanExtensions::registerExtension(ext);
        LusanExtensions::initialize(app);
        NEAppThemes::applyTheme(OptionsManager::eAppTheme::ModernLight);

        {
            MdiMainWindow window;
            QApplication::processEvents();
            const sSurfaceCounts counts{ countSurfaces(window) };

            check(counts.file  == plain.file  + 2, "the File menu carries the two File anchors");
            check(counts.edit  == plain.edit  + 1, "the Edit menu carries one anchor");
            check(counts.view  == plain.view  + 1, "the View menu carries one anchor");
            check(counts.tools == plain.tools + 2, "the Tools menu carries two anchors");
            check(counts.help  == plain.help  + 1, "the Help menu carries one anchor");
            check(counts.barFile == plain.barFile + 1, "the File toolbar carries one anchor");
            check(counts.barEdit == plain.barEdit + 1, "the Edit toolbar carries one anchor");
            check(counts.barView == plain.barView + 1, "the View toolbar carries one anchor");
            check(counts.status  == plain.status  + 1, "the status bar carries one anchor");

            check(ext.outputCalls == 1, "the extension is asked once for its Output Window pages");
            check(outputTabs(window) == plainTabs + QStringList{ QStringLiteral("Extension Output") }, "the page of the extension is the last tab of the Output Window, and a page that is null is left out");
            OutputDock* dock{ window.findChild<OutputDock*>() };
            check((dock != nullptr) && (ext.outputPage != nullptr) && (dock->getTabWidget().indexOf(ext.outputPage) == dock->getTabWidget().count() - 1), "the last tab shows the page of the extension");

            QMenu* file{ topMenu(window, QStringLiteral("&File")) };
            const int fileOpen{ indexOf(file, anchorText(NELusanExt::eAnchor::FileOpen)) };
            const int fileEnd{ indexOf(file, anchorText(NELusanExt::eAnchor::FileEnd)) };
            check((fileOpen >= 0) && (fileOpen < fileEnd), "the open entries come before the end of the File menu");
            check((fileEnd >= 0) && (fileEnd < actionCount(file) - 1), "the File menu still ends with Exit");

            QMenu* edit{ topMenu(window, QStringLiteral("&Edit")) };
            check(indexOf(edit, anchorText(NELusanExt::eAnchor::EditEnd)) == actionCount(edit) - 1, "the Edit anchor is the last entry");

            QMenu* view{ topMenu(window, QStringLiteral("&View")) };
            check(indexOf(view, anchorText(NELusanExt::eAnchor::ViewPanels)) >= 0, "the View menu carries the panels anchor");

            QMenu* tools{ topMenu(window, QStringLiteral("&Tools")) };
            check(indexOf(tools, anchorText(NELusanExt::eAnchor::ToolsBegin)) == 0, "the first Tools anchor comes before Options");
            check(indexOf(tools, anchorText(NELusanExt::eAnchor::ToolsEnd)) == actionCount(tools) - 1, "the last Tools anchor comes after Options");

            QMenu* help{ topMenu(window, QStringLiteral("&Help")) };
            check(indexOf(help, anchorText(NELusanExt::eAnchor::HelpEnd)) == actionCount(help) - 3, "the Help anchor comes before the two About entries");

            QToolBar* barFile{ mainToolBar(window, QStringLiteral("File")) };
            QToolBar* barEdit{ mainToolBar(window, QStringLiteral("Edit")) };
            QToolBar* barView{ mainToolBar(window, QStringLiteral("View")) };
            check(indexOf(barFile, anchorText(NELusanExt::eAnchor::ToolbarFile)) == actionCount(barFile) - 1, "the File toolbar anchor is the last button");
            check(indexOf(barEdit, anchorText(NELusanExt::eAnchor::ToolbarEdit)) == actionCount(barEdit) - 1, "the Edit toolbar anchor is the last button");
            check(indexOf(barView, anchorText(NELusanExt::eAnchor::ToolbarView)) == actionCount(barView) - 1, "the View toolbar anchor is the last button");
            check(window.statusBar()->findChild<QLabel*>(QStringLiteral("extStatus")) != nullptr, "the status bar holds the widget of the extension");

            QMenu* design{ topMenu(window, QStringLiteral("&Design")) };
            check(design != nullptr, "the main window has a Design menu");
            if (design != nullptr)
            {
                emit design->aboutToShow();
                emit design->aboutToShow();
                const QString text{ anchorText(NELusanExt::eAnchor::DesignEnd) };
                check(countOf(design, text) == 1, "the rebuilt Design menu carries its anchor once");
                check(indexOf(design, text) == actionCount(design) - 1, "the Design anchor is the last entry");
            }

            check(window.windowTitle() == ext.edition, "the title shows the edition of the extension");
            check(window.styleSheet().endsWith(QChar('\n') + ext.overlay), "the style rules of the extension follow the theme");
            check(ext.restoredGroup == LusanExtensions::settingsGroup(QStringLiteral("test")), "the main window restores the extension in its group");

            ProjectSettings settings(&window);
            QListView* list{ settings.findChild<QListView*>(QStringLiteral("settingsList")) };
            QStackedWidget* stack{ settings.findChild<QStackedWidget*>() };
            check((list != nullptr) && (list->model() != nullptr), "the settings dialog has its page list");
            check(ext.page != nullptr, "the extension created its page");
            if ((list != nullptr) && (list->model() != nullptr) && (stack != nullptr) && (ext.page != nullptr))
            {
                const QAbstractItemModel* model{ list->model() };
                const int last{ model->rowCount() - 1 };
                check(model->data(model->index(last, 0)).toString() == QStringLiteral("Extension Page"), "the page of the extension is listed last");
                check(stack->indexOf(ext.page) == stack->count() - 1, "the page of the extension is the last in the stack");
                check(model->rowCount() == stack->count(), "the list and the stack hold the same pages");

                ext.page->setDataModified(true);
                ext.page->setCanSave(false);
                QDialogButtonBox* buttons{ settings.findChild<QDialogButtonBox*>() };
                QPushButton* ok{ buttons != nullptr ? buttons->button(QDialogButtonBox::Ok) : nullptr };
                check(ok != nullptr, "the settings dialog has an OK button");
                if (ok != nullptr)
                {
                    ok->click();
                    check(settings.result() != QDialog::Accepted, "a page that cannot accept keeps the dialog open");
                    check(ext.page->warned == 1, "the page that cannot accept is asked to warn");
                    check(ext.page->applied == 0, "nothing is applied while a page cannot accept");
                }
            }

            const QString archive{ QDir(LusanTest::testFolder()).filePath(QStringLiteral("lusan-extension-attach.sqlog")) };
            QFile::remove(archive);
            {
                check(writeLogFile(archive), "the test log file is written");
            }

            QList<MdiChild*> activated;
            QObject::connect(&window, &MdiMainWindow::signalMdiWindowActivated, &window, [&activated](MdiChild* child) { activated.append(child); });
            window.show();
            QApplication::processEvents();

            window.resize(1200, 1000);
            QApplication::processEvents();
            if ((dock != nullptr) && (ext.outputPage != nullptr))
            {
                window.showOutputPage(*ext.outputPage);
                QApplication::processEvents();
                const int before{ dock->height() };
                check(dock->getTabWidget().currentWidget() == ext.outputPage, "the page is brought forward");
                window.showOutputPage(*ext.outputPage, before + 120);
                QApplication::processEvents();
                const int grown{ dock->height() };
                check((grown > before) && (grown <= before + 120), "a low Output Window grows for a page that asks for more");
                window.showOutputPage(*ext.outputPage, 20);
                QApplication::processEvents();
                check(dock->height() == grown, "an Output Window that is high enough keeps its height");
                window.showOutputPage(*ext.outputPage, 5000);
                QApplication::processEvents();
                check(dock->height() <= window.height() / 2, "the documents keep at least half of the height");
            }

            check(ext.attached.isEmpty(), "no log window is attached before one is opened");
            check(window.openFile(archive), "the log file opens in a window");
            check((ext.attached.size() == 1) && (qobject_cast<OfflineLogViewer*>(ext.attached.value(0)) != nullptr), "the offline log window is attached once");
            check(QMetaObject::invokeMethod(&window, "onFileNewLiveLog"), "a live log window is asked for");
            check((ext.attached.size() == 2) && (ext.attached.value(1) == window.getLiveLogViewer()), "the live log window is attached once");
            check(QMetaObject::invokeMethod(&window, "onFileNewLiveLog"), "the live log window is asked for again");
            check(ext.attached.size() == 2, "the live log window that exists is not attached again");
            if (dock != nullptr)
            {
                check(dock->getTabWidget().currentWidget() == static_cast<QWidget*>(&dock->getScopeLogsView()), "a page that shows no logs gives way to the scope logs when a log opens");
            }

            OfflineLogViewer* offline{ qobject_cast<OfflineLogViewer*>(ext.attached.value(0)) };
            check(activated.contains(offline) && (activated.value(activated.size() - 1) == window.getLiveLogViewer()), "the main window tells which window became active, the last opened one at last");
            QMdiArea* area{ window.findChild<QMdiArea*>() };
            QMdiSubWindow* offlineFrame{ (offline != nullptr) && (area != nullptr) ? qobject_cast<QMdiSubWindow*>(offline->parentWidget()) : nullptr };
            check(offlineFrame != nullptr, "the offline log window has its frame in the window area");
            if (offlineFrame != nullptr)
            {
                activated.clear();
                area->setActiveSubWindow(offlineFrame);
                check(activated == QList<MdiChild*>{ offline }, "the window chosen again is told once as the active one");
            }
            QTableView* table{ offline != nullptr ? offline->getLoggingTable() : nullptr };
            LusanTest::waitFor([table]() { return (table != nullptr) && (table->model()->rowCount() > 0); });
            check((table != nullptr) && (table->model()->rowCount() > 0), "the log file shows its log");
            if ((table != nullptr) && (table->model()->rowCount() > 0))
            {
                ext.addEntries = false;
                ext.rows.clear();
                const QStringList without{ LusanTest::rowMenuEntries(*table, 0) };
                check(ext.rows.size() == 1, "the extension is asked once for the menu of a log row");
                const NELusanExt::sLogRow asked{ ext.rows.value(0) };
                check(asked.place == NELusanExt::eLogRowPlace::LogWindow, "the menu is said to be in a log window");
                check(asked.viewer == offline, "the menu names the log window of the row");
                const uint32_t rowId{ table->model()->index(0, 0).data(LoggingModelBase::RowIdRole).toUInt() };
                check((rowId != 0u) && (asked.rowId == rowId), "the menu names the database id of the row");

                ext.addEntries = true;
                const QStringList with{ LusanTest::rowMenuEntries(*table, 0) };
                QStringList expected{ without };
                const int wrap{ static_cast<int>(without.indexOf(QStringLiteral("Word wrap"))) };
                check(wrap > 0, "the menu of a log row has the word wrap entry");
                expected.insert(wrap - 1, RowEntry);
                expected.insert(wrap - 1, QStringLiteral("|"));
                check(with == expected, "the entries of an extension stand in their own section before the view entries, and adding none leaves the menu as it is");
            }

            if ((offline != nullptr) && (table != nullptr))
            {
                check(offline->getSideSplitter() == nullptr, "a log window without a side panel has no splitter");
                const int alone{ table->width() };
                QPointer<QLabel> side{ new QLabel(QStringLiteral("Side")) };
                offline->setSidePanel(side);
                LusanTest::waitFor([&side, table, alone]() { return side->isVisible() && (table->width() < alone); }, 20000);
                check(side->isVisible() && table->isVisible() && (table->width() < alone), "the side panel stands beside the logs");
                check(side->mapToGlobal(QPoint(0, 0)).x() >= table->mapToGlobal(QPoint(table->width(), 0)).x(), "the side panel is at the right");

                offline->setSidePanel(nullptr);
                LusanTest::waitFor([table, alone]() { return table->width() == alone; }, 20000);
                check(table->width() == alone, "without the panel the logs take the whole width again");
                check((side.isNull() == false) && (side->parentWidget() == nullptr), "a panel taken away belongs to the caller");
                offline->setSidePanel(side);
                delete side;
                check(offline->getLoggingTable()->isVisible(), "the panel may be deleted while it is shown");
            }

            if (area != nullptr)
            {
                activated.clear();
                for (MdiChild* child : ext.attached)
                {
                    child->setModified(false);
                }

                area->closeAllSubWindows();
                QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
                QApplication::processEvents();
                check(area->subWindowList().isEmpty() && (activated.isEmpty() == false) && (activated.value(activated.size() - 1) == nullptr), "with every window closed the main window tells that none is active");
            }
        }

        check(ext.outputPage.isNull(), "the page of the extension is deleted with its main window");

        LusanExtensions::shutdown();
        LusanExtensions::unregisterExtension(ext);
        check(journal == QStringList{ QStringLiteral("init:test"), QStringLiteral("down:test") }, "the extension was initialized and shut down once");
    }

    void testLogPage(LusanApplication& app)
    {
        std::printf("[log page] a page that shows logs stays in front when a log opens\n");
        QStringList journal;
        TestExtension ext(QStringLiteral("test"), 0, true, journal);
        ext.addEntries = true;
        ext.isLogPage  = true;
        LusanExtensions::registerExtension(ext);
        LusanExtensions::initialize(app);
        {
            const QTemporaryDir folder;
            const QString archive{ folder.filePath(QStringLiteral("page.sqlog")) };
            check(folder.isValid() && writeLogFile(archive), "the test log file is written");

            MdiMainWindow window;
            window.show();
            QApplication::processEvents();
            OutputDock* dock{ window.findChild<OutputDock*>() };
            check((dock != nullptr) && (ext.outputPage != nullptr), "the page is in the Output Window");
            if ((dock != nullptr) && (ext.outputPage != nullptr))
            {
                QTabWidget& tabs{ dock->getTabWidget() };
                QWidget* const scopes{ &dock->getScopeLogsView() };
                window.showOutputPage(*ext.outputPage);
                check(window.openFile(archive) && (tabs.currentWidget() == ext.outputPage), "the page stays when a log file opens");
                check(QMetaObject::invokeMethod(&window, "onFileNewLiveLog") && (tabs.currentWidget() == ext.outputPage), "the page stays when the live log window opens");

                tabs.setCurrentWidget(scopes);
                check(QMetaObject::invokeMethod(&window, "onFileNewLiveLog") && (tabs.currentWidget() == scopes), "the scope logs stay when they are in front");

                tabs.setCurrentIndex(0);
                check(tabs.currentWidget() != scopes, "the Validation tab is in front");
                check(QMetaObject::invokeMethod(&window, "onFileNewLiveLog") && (tabs.currentWidget() == scopes), "the scope logs come forward over the Validation tab");
            }

            for (MdiChild* child : ext.attached)
            {
                child->setModified(false);
            }
        }

        LusanExtensions::shutdown();
        LusanExtensions::unregisterExtension(ext);
    }

    void testDurationFilter(LusanApplication& app)
    {
        std::printf("the Duration column takes the filter of an extension\n");
        ThreeLogsModel model;
        const LoggingModelBase::eColumn column{ LoggingModelBase::eColumn::LogColumnTimeDuration };

        // Without an extension the text is the shortest duration.
        {
            LogViewerFilter filter(&model);
            filter.setTextFilter(column, QStringLiteral("20"), false, false, false);
            check(filter.rowCount() == 2, "without an extension the text is the shortest duration");
            QTableView table;
            LogTableHeader header(&table, &model);
            check(header.findChild<LogDurationEditFilter*>() != nullptr, "without an extension the column has the panel of the application");
        }

        QStringList journal;
        TestExtension ext(QStringLiteral("duration"), 0, true, journal);
        ext.addEntries = true;
        LusanExtensions::registerExtension(ext);
        LusanExtensions::initialize(app);
        {
            LogViewerFilter filter(&model);
            filter.setTextFilter(column, QStringLiteral("20"), false, false, false);
            check(filter.rowCount() == 1, "the test of the extension chooses the rows");
            QTableView table;
            LogTableHeader header(&table, &model);
            TestDurationPanel* panel{ nullptr };
            for (LogTextFilterBase* found : header.findChildren<LogTextFilterBase*>())
            {
                panel = (panel != nullptr ? panel : dynamic_cast<TestDurationPanel*>(found));
            }

            check(panel != nullptr, "the panel of the extension stands in the column");
            check(header.findChild<LogDurationEditFilter*>() == nullptr, "the panel of the application is not created beside it");
            if (panel != nullptr)
            {
                panel->setDataString(QStringLiteral("20"));
                panel->setDataString(QStringLiteral("20x"));
                check((panel->getSelectedData().size() == 1) && (panel->getSelectedData().first().text == QStringLiteral("20")), "a refused text leaves the last filter on");
                panel->setDataString(QString());
                check(panel->getSelectedData().isEmpty(), "an empty text drops the filter");
            }
        }

        LusanExtensions::shutdown();
        LusanExtensions::unregisterExtension(ext);
    }
}

namespace
{
    //!< A window of an extension. It has no file.
    class TestToolView : public MdiChild
    {
    public:
        explicit TestToolView(MdiMainWindow& window)
            : MdiChild(MdiChild::MdiToolView, &window)
        {
        }
    };

    //!< Opens the menu of the diagram at a point of the scene and returns its entries, a separator as "|".
    QStringList canvasMenuEntries(SMDesign& design, const QPointF& where)
    {
        QStringList result;
        QTimer::singleShot(0, &design, [&result]()
            {
                QMenu* menu{ qobject_cast<QMenu*>(QApplication::activePopupWidget()) };
                if (menu != nullptr)
                {
                    for (const QAction* action : menu->actions())
                    {
                        result.append(action->isSeparator() ? QStringLiteral("|") : action->text());
                    }

                    menu->close();
                }
            });
        emit design.getView().signalContextMenuRequested(design.getView().mapFromScene(where));
        QApplication::processEvents();
        return result;
    }

    void testCanvasMenu(LusanApplication& app)
    {
        std::printf("[canvas menu] an extension adds to the menu of the diagram, and adding none leaves it as it is\n");
        StateMachineModel model;
        check(model.loadFromFile(QStringLiteral(LUSAN_TEST_DATA_DIR "/TrafficLight.fsml")), "the state machine is read");
        SMDesign design(model);
        design.resize(1200, 800);
        design.show();
        QApplication::processEvents();

        SMStateEntry* entry{ model.getData().findState(QStringLiteral("LightOff")) };
        SMStateItem* item{ entry != nullptr ? design.getScene().stateItem(entry->getId()) : nullptr };
        check(item != nullptr, "the diagram shows the state");
        if (item == nullptr)
            return;

        design.getView().centerOn(item);
        QApplication::processEvents();
        const QPointF onState{ item->sceneBoundingRect().center() };
        const QPointF outside{ design.getScene().contentBounds().topLeft() - QPointF(60.0, 60.0) };
        const QStringList plainState{ canvasMenuEntries(design, onState) };
        const QStringList plainEmpty{ canvasMenuEntries(design, outside) };
        check((plainState.size() > 3) && (plainEmpty.isEmpty() == false) && (plainState != plainEmpty), "the state and the free area have their own menus");

        QStringList journal;
        TestExtension ext(QStringLiteral("canvas"), 0, true, journal);
        LusanExtensions::registerExtension(ext);
        LusanExtensions::initialize(app);
        check(canvasMenuEntries(design, onState) == plainState, "an extension that adds nothing leaves the menu as it is");
        check(ext.places.size() == 1, "the extension is asked once for a menu");
        const NELusanExt::sCanvasPlace place{ ext.places.value(0) };
        check((place.model == &model) && (place.levelId == design.getScene().getLevelId()), "the menu names the document and its level");
        check((place.element == NELusanExt::eCanvasElement::State) && (place.elementId == entry->getId()), "the menu names the state");

        ext.addEntries = true;
        const QStringList with{ canvasMenuEntries(design, onState) };
        QStringList expected{ plainState };
        const int view{ static_cast<int>(plainState.indexOf(SMDesign::tr("View"))) };
        check(view > 0, "the menu of the diagram has the entries of the view");
        expected.insert(view - 1, CanvasEntry);
        expected.insert(view - 1, QStringLiteral("|"));
        check(with == expected, "the entries of the extension stand in their own section before the entries of the view");

        check(canvasMenuEntries(design, outside).contains(CanvasEntry), "the menu of the free area carries the entry too");
        const NELusanExt::sCanvasPlace empty{ ext.places.isEmpty() ? place : ext.places.last() };
        check((empty.element == NELusanExt::eCanvasElement::Canvas) && (empty.elementId == 0u), "the free area is named as such");
        LusanExtensions::shutdown();
        LusanExtensions::unregisterExtension(ext);
    }

    void testToolView(void)
    {
        std::printf("[tool view] a window of an extension is a tab that is never saved\n");
        MdiMainWindow window;
        window.show();
        QApplication::processEvents();
        QMdiArea* area{ window.findChild<QMdiArea*>() };
        check(area != nullptr, "the main window has its window area");
        if (area == nullptr)
            return;

        QPointer<TestToolView> view{ new TestToolView(window) };
        window.showToolView(*view, QStringLiteral("My Tool"), QIcon());
        QApplication::processEvents();
        QMdiSubWindow* frame{ area->activeSubWindow() };
        check((area->subWindowList().size() == 1) && (frame != nullptr) && (frame->widget() == view), "the window stands in the area and is the active one");
        check((frame != nullptr) && (frame->windowTitle() == QStringLiteral("My Tool")), "the tab shows the title");
        check((window.getActiveWindow() == view) && view->isToolViewWindow() && view->currentFile().isEmpty(), "the window is active and has no file");
        for (const QAction* action : window.findChildren<QAction*>())
        {
            if ((action->shortcut() == QKeySequence(QKeySequence::Save)) || (action->shortcut() == QKeySequence(QKeySequence::SaveAs)))
            {
                check(action->isEnabled() == false, "a window without a file cannot be saved");
            }
        }

        view->setWindowTitle(QStringLiteral("Other"));
        check((frame != nullptr) && (frame->windowTitle() == QStringLiteral("Other")), "the tab follows the title of the window");
        const QString file{ QStringLiteral(LUSAN_TEST_DATA_DIR "/TrafficLight.fsml") };
        check(window.openFile(file) && (area->subWindowList().size() == 2), "a document opens beside the window");
        if (frame != nullptr)
        {
            area->setActiveSubWindow(frame);
            check(frame->close(), "the window closes without a question");
        }

        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        check(view.isNull() && (area->subWindowList().size() == 1), "the closed window is deleted and the document stays");
        area->closeAllSubWindows();
    }
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    LusanApplication::setOrganizationName(QStringLiteral("AregtechTests"));
    LusanApplication::setApplicationName(QStringLiteral("lusan_extension_tests"));

    testHelpMenu();
    testHelpKey(app);
    testRegistry(app);
    testMainWindow(app);
    testLogPage(app);
    testDurationFilter(app);
    testCanvasMenu(app);
    testToolView();

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
