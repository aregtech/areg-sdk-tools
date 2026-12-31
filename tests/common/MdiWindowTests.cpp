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
 *  \file        tests/common/MdiWindowTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       What the assembled main window promises its document and log windows:
 *
 *                 1. Every document window keeps its page tabs inside the editor area,
 *                    whatever height the Output dock leaves for it. The three document
 *                    kinds behave the same way.
 *                 2. Switching documents neither restores nor resizes any document window,
 *                    and the Properties panel of a Design page keeps the width dragged for it,
 *                    also after a narrow main window squeezed it.
 *                 3. Closing the active window activates the window active before it,
 *                    closing another window keeps the active one, also after a tab move.
 *                 4. The live log window stops following the newest log as soon as the
 *                    user picks a row that is not the last one, and follows again when the
 *                    last row is picked or the end button is pressed.
 *                 5. Hiding a scope keeps the picked row and starts the search again.
 *                 6. A double click on the current navigator opens a collapsed navigation panel
 *                    and collapses an open one, however long the panel takes to open.
 *                 7. A document of a newer format is not opened, and the message says why.
 *                 8. The tab of a changed document has the mark of unsaved changes, for all
 *                    three document kinds, until the document is saved or the edit is undone.
 *                 9. Saving an opened log file keeps its bytes, under every name of the file,
 *                    and saving it to another file writes an equal copy.
 *
 *  Usage: lusan_mdi_window_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/model/common/IEDocumentModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/model/sm/SMSelectionModel.hpp"
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviDesignPanel.hpp"
#include "lusan/view/common/NaviTabRail.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/common/OutputDock.hpp"
#include "lusan/view/common/SearchLineEdit.hpp"
#include "lusan/view/log/LiveLogViewer.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMPropertiesPanel.hpp"

#include "tests/common/TestFolder.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QDockWidget>
#include <QHash>
#include <QIcon>
#include <QImage>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QMainWindow>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QSet>
#include <QSettings>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabBar>
#include <QTabWidget>
#include <QTableView>
#include <QTemporaryDir>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QUndoCommand>

#include <DockAreaWidget.h>
#include <DockManager.h>
#include <DockWidget.h>

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <system_error>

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

    //!< Checks that the layout reaches a state.
    void checkArrives(const std::function<bool()>& done, const char* what)
    {
        check(LusanTest::waitFor(done), what);
    }

    //!< The tab bar a document window carries under its pages.
    QTabBar* pageTabs(MdiChild* child)
    {
        QTabWidget* tabs{ child != nullptr
                          ? child->findChild<QTabWidget*>(QString(), Qt::FindDirectChildrenOnly)
                          : nullptr };
        return (tabs != nullptr ? tabs->tabBar() : nullptr);
    }

    //!< True when the whole tab bar lies inside what the editor area shows.
    bool tabsInSight(MdiChild* child, QMdiArea& area)
    {
        QTabBar* bar{ pageTabs(child) };
        if (bar == nullptr)
        {
            return false;
        }

        const int top{ bar->mapTo(area.viewport(), QPoint(0, 0)).y() };
        return (top >= 0) && ((top + bar->height()) <= area.viewport()->height());
    }

    //!< The splitter that stacks the editor area and the Output dock. The item is the child
    //!< of the splitter that holds the editor area.
    QSplitter* editorRows(ads::CDockManager* docks, QWidget*& item)
    {
        ads::CDockWidget* central{ docks != nullptr ? docks->centralWidget() : nullptr };
        item = (central != nullptr ? central->dockAreaWidget() : nullptr);
        while (item != nullptr)
        {
            QSplitter* splitter{ qobject_cast<QSplitter*>(item->parentWidget()) };
            if ((splitter != nullptr) && (splitter->orientation() == Qt::Orientation::Vertical))
            {
                return splitter;
            }

            item = item->parentWidget();
        }

        return nullptr;
    }

    //!< Writes a small archive of text logs, so a window has rows to select.
    bool writeArchive(const QString& path, int count)
    {
        areg::logger::LogSqliteDatabase db;
        if (db.connect(areg::String(path.toUtf8().constData()), areg::DatabaseRole::Recorder) == false)
        {
            return false;
        }

        for (int i = 0; i < count; ++i)
        {
            areg::LogEntry entry{ };
            entry.logMsgType     = areg::LogMessageType::MessageText;
            entry.logMessagePrio = areg::LogPriority::PrioInfo;
            entry.logDataType    = areg::LogDataType::Remote;
            entry.logCookie      = 1u;
            entry.logModuleId    = 1u;
            entry.logThreadId    = 2u;
            entry.logScopeId     = 3u + static_cast<uint32_t>(i % 2);
            entry.logSessionId   = 0u;
            entry.logTimestamp   = 1000 + i;
            entry.logReceived    = 1000 + i;

            char text[64];
            std::snprintf(text, sizeof(text), "line %d", i);
            const uint32_t len{ static_cast<uint32_t>(std::strlen(text)) };
            std::memcpy(entry.logMessage, text, len);
            entry.logMessage[len] = '\0';
            entry.logMessageLen = len;
            std::memcpy(entry.logModule, "target", 7);
            entry.logModuleLen = 6u;
            std::memcpy(entry.logThread, "worker", 7);
            entry.logThreadLen = 6u;

            db.log_message(entry);
        }

        db.commit(true);
        db.disconnect();
        return true;
    }

    //!< Reaches the window's model, which the window itself owns and keeps to itself.
    class ArchiveLiveViewer : public LiveLogViewer
    {
    public:
        explicit ArchiveLiveViewer(MdiMainWindow* wndMain)
            : LiveLogViewer(wndMain)
        {
        }

        LoggingModelBase* logModel(void)
        {
            return mLogModel;
        }

        //!< Starts the search of the text in the search box.
        void search(void)
        {
            onSearchClicked(true);
        }
    };

    //!< Drags the separator on the left edge of a dock by the given distance, as a mouse does.
    void dragDockEdge(QMainWindow& page, QDockWidget& dock, int distance)
    {
        const int before{ dock.width() };
        const QPointF from(dock.x() - 1, dock.y() + 40);
        const QPointF to(from.x() + distance, from.y());
        QMouseEvent press(QEvent::Type::MouseButtonPress, from, page.mapToGlobal(from), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&page, &press);
        QMouseEvent move(QEvent::Type::MouseMove, to, page.mapToGlobal(to), Qt::NoButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(&page, &move);
        // The page moves the separator on a later event loop turn, not on the move itself.
        LusanTest::waitFor([&]() { return dock.width() != before; });
        QMouseEvent release(QEvent::Type::MouseButtonRelease, to, page.mapToGlobal(to), Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(&page, &release);
        LusanTest::letPass(100);
    }

    //!< Closes a document window without the question about unsaved changes.
    void closeWindow(QMdiSubWindow* sub)
    {
        MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
        if (child != nullptr)
        {
            child->setModified(false);
        }

        sub->close();
        QApplication::processEvents();
    }

    //!< The part of an icon that has the colour of the unsaved changes marker, in percent.
    int markedPart(const QIcon& icon)
    {
        const QImage image{ icon.pixmap(QSize(32, 32), 1.0).toImage().convertToFormat(QImage::Format_ARGB32) };
        const QRgb mark{ NEAppThemes::unsavedMarkColor().rgb() };
        int count{ 0 };
        for (int y = 0; y < image.height(); ++y)
        {
            for (int x = 0; x < image.width(); ++x)
            {
                count += (image.pixel(x, y) == mark ? 1 : 0);
            }
        }

        return (image.isNull() ? 0 : (count * 100) / (image.width() * image.height()));
    }

    //!< The text on the tab of a document window.
    QString tabTextOf(const QMdiArea& area, QMdiSubWindow* sub)
    {
        const QTabBar* bar{ area.findChild<QTabBar*>(QString(), Qt::FindDirectChildrenOnly) };
        const int index{ static_cast<int>(area.subWindowList().indexOf(sub)) };
        return ((bar != nullptr) && (index >= 0) ? bar->tabText(index) : QString());
    }

    //!< The icon the tab of a document window shows.
    QIcon tabIconOf(const QMdiArea& area, QMdiSubWindow* sub)
    {
        const QTabBar* bar{ area.findChild<QTabBar*>(QString(), Qt::FindDirectChildrenOnly) };
        const int index{ static_cast<int>(area.subWindowList().indexOf(sub)) };
        return ((bar != nullptr) && (index >= 0) ? bar->tabIcon(index) : QIcon());
    }

    //!< Types a letter into the description on the first page of a document.
    bool typeDescription(MdiChild& child)
    {
        const QList<QPlainTextEdit*> fields{ child.findChildren<QPlainTextEdit*>() };
        for (QPlainTextEdit* field : fields)
        {
            if (field->isReadOnly() || (field->isVisible() == false))
                continue;

            field->setFocus();
            QKeyEvent press(QEvent::Type::KeyPress, Qt::Key_A, Qt::NoModifier, QStringLiteral("a"));
            QApplication::sendEvent(field, &press);
            QApplication::processEvents();
            return true;
        }

        return false;
    }

    //!< Runs the loop until the table has rows.
    bool waitForRows(QTableView& table)
    {
        return LusanTest::waitFor([&]() { return (table.model() != nullptr) && (table.model()->rowCount() > 0); });
    }

    QAction* findAction(const QList<QAction*>& actions, const QString& text)
    {
        for (QAction* act : actions)
            if (act->text() == text)
                return act;
        return nullptr;
    }

    void testMainWindowMenusAndToolbars(MdiMainWindow& window, QMdiArea* area)
    {
        std::printf("[main window] menus, shortcuts, log save state, and toolbars\n");
        const auto subMenu = [](const QList<QAction*>& acts, const QString& title) -> QMenu* {
            QAction* act{ findAction(acts, title) };
            return (act != nullptr ? act->menu() : nullptr);
        };
        const auto hasKey = [](const QAction* act, const QKeySequence& seq) { return (act != nullptr) && (act->shortcut() == seq); };
        const QList<QAction*> topActs{ window.menuBar()->actions() };

        // File menu shortcuts and New/Switch Workspace ordering below Recent...
        QMenu* fileMenu{ subMenu(topActs, QStringLiteral("&File")) };
        const QList<QAction*> fileActs{ fileMenu != nullptr ? fileMenu->actions() : QList<QAction*>{} };
        QAction* actSave{ findAction(fileActs, QStringLiteral("&Save")) };
        QAction* actSaveAs{ findAction(fileActs, QStringLiteral("Save &As...")) };
        QAction* actClose{ findAction(fileActs, QStringLiteral("Clos&e")) };
        QAction* actNewWs{ findAction(fileActs, QStringLiteral("New &Workspace")) };
        check(hasKey(findAction(fileActs, QStringLiteral("New Service &Interface")), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_I)), "New SI uses Ctrl+Shift+I");
        check(hasKey(findAction(fileActs, QStringLiteral("New &Data Types")), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T)), "New DT uses Ctrl+Shift+T");
        check(hasKey(actSaveAs, QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S)), "Save As uses Ctrl+Shift+S");
        check((actClose != nullptr) && actClose->shortcuts().contains(QKeySequence(Qt::CTRL | Qt::Key_W)) && actClose->shortcuts().contains(QKeySequence(Qt::CTRL | Qt::Key_F4)), "Close carries Ctrl+W and Ctrl+F4");
        check(hasKey(actNewWs, QKeySequence()), "New Workspace has no shortcut");
        const int idxRecent{ static_cast<int>(fileActs.indexOf(findAction(fileActs, QStringLiteral("Recent...")))) };
        const int idxNewWs{ static_cast<int>(fileActs.indexOf(actNewWs)) };
        check((idxRecent >= 0) && (idxNewWs > idxRecent) && (fileActs.indexOf(findAction(fileActs, QStringLiteral("S&witch Workspace"))) > idxNewWs), "New and Switch Workspace sit below Recent...");

        // View > Navigation, Output, Design Page, Toolbars; Tools > Options; Window menu.
        QMenu* viewMenu{ subMenu(topActs, QStringLiteral("&View")) };
        const QList<QAction*> viewActs{ viewMenu != nullptr ? viewMenu->actions() : QList<QAction*>{} };
        QMenu* navMenu{ subMenu(viewActs, QStringLiteral("&Navigation")) };
        const QList<QAction*> navActs{ navMenu != nullptr ? navMenu->actions() : QList<QAction*>{} };
        QAction* actNavWs{ findAction(navActs, QStringLiteral("Wor&kspace Explorer")) };
        QAction* actNavLive{ findAction(navActs, QStringLiteral("&Live Logs")) };
        QAction* actNavOff{ findAction(navActs, QStringLiteral("&Offline Logs")) };
        QAction* actNavToolbar{ findAction(navActs, QStringLiteral("&Design Toolbar")) };
        QAction* actNavProps{ findAction(navActs, QStringLiteral("State Machine &Properties")) };
        QAction* actNavOutline{ findAction(navActs, QStringLiteral("State Machine &Outline")) };
        check(hasKey(actNavWs, NavigationDock::panelShortcut(NavigationDock::NaviWorkspace)) && actNavWs->icon().isNull(), "Navigation Workspace Explorer has Alt+1 and no icon");
        check(hasKey(actNavLive, NavigationDock::panelShortcut(NavigationDock::NaviLiveLogs)) && actNavLive->icon().isNull(), "Navigation Live Logs has Alt+2 and no icon");
        check(hasKey(actNavOff, NavigationDock::panelShortcut(NavigationDock::NaviOfflineLogs)) && actNavOff->icon().isNull(), "Navigation Offline Logs has Alt+3 and no icon");
        check(OutputDock::TabNameLogging == QStringLiteral("Scope Analysis"), "OutputDock logging tab is named Scope Analysis");
        QMenu* outputMenu{ subMenu(viewActs, QStringLiteral("&Output")) };
        QMenu* dsgPageMenu{ subMenu(viewActs, QStringLiteral("Design &Page")) };
        QMenu* toolbarsMenu{ subMenu(viewActs, QStringLiteral("Tool&bars")) };
        check((dsgPageMenu != nullptr) && (subMenu(viewActs, QStringLiteral("&Design")) == nullptr) && (findAction(dsgPageMenu->actions(), QStringLiteral("&Validation Results")) == nullptr), "View > Design Page renamed and drops Validation Results");
        check((toolbarsMenu != nullptr) && (toolbarsMenu->actions().size() == 3), "View > Toolbars has three toolbar toggles");
        QMenu* toolsMenu{ subMenu(topActs, QStringLiteral("&Tools")) };
        check(hasKey(toolsMenu != nullptr ? findAction(toolsMenu->actions(), QStringLiteral("&Options")) : nullptr, QKeySequence()), "Tools > Options has no shortcut");

        QMenu* windowMenu{ subMenu(topActs, QStringLiteral("&Window")) };
        QAction* actCloseOthers{ nullptr };
        if (windowMenu != nullptr)
        {
            emit windowMenu->aboutToShow();
            const QList<QAction*> winActs{ windowMenu->actions() };
            actCloseOthers = findAction(winActs, QStringLiteral("Close &Others"));
            check((findAction(winActs, QStringLiteral("Clos&e")) == actClose) && (actCloseOthers != nullptr) && (actCloseOthers->isEnabled() == false), "Window shares Close and starts Close Others disabled");
            check((findAction(winActs, QStringLiteral("Close &All")) != nullptr) && (findAction(winActs, QStringLiteral("&Tile")) == nullptr) && (findAction(winActs, QStringLiteral("&Cascade")) == nullptr), "Window keeps Close All and drops Tile/Cascade");
        }

        // Main toolbars, checkable dock toggles, Alt+1/2/3 open/reopen, and View > Output tab activation.
        const QList<QToolBar*> bars{ window.findChildren<QToolBar*>(QString(), Qt::FindDirectChildrenOnly) };
        QSet<QString> barNames;
        QToolBar* viewBar{ nullptr };
        bool allMarked{ bars.size() == 3 };
        for (QToolBar* bar : bars)
        {
            barNames.insert(bar->objectName());
            allMarked = allMarked && bar->property("lusanMainToolBar").toBool();
            if (bar->windowTitle() == QStringLiteral("View"))
                viewBar = bar;
        }
        check((bars.size() == 3) && (barNames.size() == 3) && (barNames.contains(QString()) == false) && allMarked, "three main toolbars have distinct objectNames and lusanMainToolBar=true");

        ads::CDockManager* docks{ window.findChild<ads::CDockManager*>() };
        ads::CDockWidget* naviDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("NavigationDock")) : nullptr };
        ads::CDockWidget* outDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("OutputDock")) : nullptr };
        const auto checkDockToggle = [](QAction* act, ads::CDockWidget* dock, const char* label) {
            check((act != nullptr) && act->isCheckable() && (dock != nullptr) && (act->isChecked() != dock->isClosed()), label);
            if ((act == nullptr) || (dock == nullptr))
                return;
            const bool wasOpen{ dock->isClosed() == false };
            act->trigger(); QApplication::processEvents();
            check((dock->isClosed() == wasOpen) && (act->isChecked() != wasOpen), label);
            act->trigger(); QApplication::processEvents();
            check((dock->isClosed() != wasOpen) && (act->isChecked() == wasOpen), label);
        };
        if (viewBar != nullptr)
        {
            checkDockToggle(findAction(viewBar->actions(), QStringLiteral("&Navigation Window")), naviDock, "Navigation toolbar button toggles dock");
            checkDockToggle(findAction(viewBar->actions(), QStringLiteral("&Output Window")), outDock, "Output toolbar button toggles dock");
        }
        if ((actNavLive != nullptr) && (naviDock != nullptr))
        {
            naviDock->toggleView(false); QApplication::processEvents();
            actNavLive->trigger(); QApplication::processEvents();
            check((naviDock->isClosed() == false) && actNavLive->isChecked(), "Alt+2 reopens closed Navigation dock");
        }
        // The key of a panel opens it and never hides it, whatever is shown at the moment.
        NavigationDock* navi{ window.findChild<NavigationDock*>() };
        NaviTabRail* rail{ navi != nullptr ? navi->findChild<NaviTabRail*>() : nullptr };
        if ((navi != nullptr) && (rail != nullptr) && (actNavWs != nullptr) && (actNavLive != nullptr) && (actNavOff != nullptr))
        {
            const auto opens = [navi](QAction* act, NavigationDock::eNaviWindow panel) {
                act->trigger();
                QApplication::processEvents();
                return navi->isPanelVisible(panel) && (navi->currentPanel() == panel) && act->isChecked();
            };

            navi->showPanel(NavigationDock::NaviLiveLogs);
            navi->showPanel(NavigationDock::NaviOfflineLogs);
            navi->showPanel(NavigationDock::NaviWorkspace);
            emit navMenu->aboutToShow();
            check(opens(actNavOff, NavigationDock::NaviOfflineLogs), "Alt+3 opens Offline Logs");
            check(opens(actNavWs, NavigationDock::NaviWorkspace), "Alt+1 opens Workspace Explorer");
            check(opens(actNavLive, NavigationDock::NaviLiveLogs), "Alt+2 opens Live Logs");
            check(opens(actNavLive, NavigationDock::NaviLiveLogs), "a second Alt+2 keeps Live Logs open");

            emit rail->signalItemVisibilityToggled(static_cast<int>(NavigationDock::NaviLiveLogs), false);
            QApplication::processEvents();
            check(opens(actNavLive, NavigationDock::NaviLiveLogs), "Alt+2 opens Live Logs hidden in the rail menu");

            if ((actNavToolbar != nullptr) && (actNavProps != nullptr) && (actNavOutline != nullptr))
            {
                const MdiMainWindow::eDesignPlace origToolbar{ window.designWidgetPlacement(MdiMainWindow::eDesignWidget::Toolbar) };
                const MdiMainWindow::eDesignPlace origProps{ window.designWidgetPlacement(MdiMainWindow::eDesignWidget::Properties) };
                const MdiMainWindow::eDesignPlace origOutline{ window.designWidgetPlacement(MdiMainWindow::eDesignWidget::Outline) };

                check(opens(actNavToolbar, NavigationDock::NaviDesignToolbar), "Alt+4 opens Design Toolbar");
                check(opens(actNavProps, NavigationDock::NaviDesignProperties), "Alt+5 opens State Machine Properties");
                check(opens(actNavOutline, NavigationDock::NaviDesignOutline), "Alt+6 opens State Machine Outline");
                check(opens(actNavProps, NavigationDock::NaviDesignProperties), "Alt+5 switches to State Machine Properties");
                check(opens(actNavProps, NavigationDock::NaviDesignProperties), "a second Alt+5 keeps State Machine Properties open");

                emit rail->signalItemVisibilityToggled(static_cast<int>(NavigationDock::NaviDesignProperties), false);
                QApplication::processEvents();
                check(opens(actNavProps, NavigationDock::NaviDesignProperties), "Alt+5 opens State Machine Properties hidden in the rail menu");

                window.setDesignWidgetPlacement(MdiMainWindow::eDesignWidget::Toolbar, origToolbar);
                window.setDesignWidgetPlacement(MdiMainWindow::eDesignWidget::Properties, origProps);
                window.setDesignWidgetPlacement(MdiMainWindow::eDesignWidget::Outline, origOutline);
                QApplication::processEvents();
            }
        }
        if ((outputMenu != nullptr) && (outDock != nullptr))
        {
            emit outputMenu->aboutToShow();
            const QList<QAction*> outActs{ outputMenu->actions() };
            QAction* actOutWnd{ findAction(outActs, QStringLiteral("&Output Window")) };
            QAction* actOutVal{ findAction(outActs, QStringLiteral("Validation")) };
            check(hasKey(actOutWnd, QKeySequence(Qt::CTRL | Qt::Key_J)) && actOutWnd->isCheckable() && (findAction(outActs, QStringLiteral("Scope Analysis")) != nullptr) && (actOutVal != nullptr), "View > Output lists Output Window (Ctrl+J) and dynamic tabs");
            if (actOutVal != nullptr)
            {
                outDock->toggleView(false); QApplication::processEvents();
                actOutVal->trigger(); QApplication::processEvents();
                OutputDock* outWidget{ qobject_cast<OutputDock*>(outDock->widget()) };
                check((outDock->isClosed() == false) && (outWidget != nullptr) && (outWidget->getTabWidget().tabText(outWidget->getTabWidget().currentIndex()) == QStringLiteral("Validation")), "View > Output tab entry reopens Output dock and switches tab");
            }
        }

        // Log window Save disabled / Save a Copy As..., restored on non-log, and Close Others.
        if ((area != nullptr) && (actSave != nullptr) && (actSaveAs != nullptr))
        {
            const QTemporaryDir dir;
            const QString archive{ dir.filePath(QStringLiteral("menu-test.sqlog")) };
            check(writeArchive(archive, 5) && window.openFile(archive), "menu test log archive opens");
            QApplication::processEvents();
            check((actSave->isEnabled() == false) && actSaveAs->isEnabled() && (actSaveAs->text() == QStringLiteral("Save a &Copy As...")), "log window disables Save and renames Save As");
            QMetaObject::invokeMethod(&window, "onFileNewSI"); QApplication::processEvents();
            check(actSave->isEnabled() && (actSaveAs->text() == QStringLiteral("Save &As...")), "non-log document re-enables Save and restores Save As");
            if (actCloseOthers != nullptr)
            {
                QMdiSubWindow* activeBefore{ area->activeSubWindow() };
                check(actCloseOthers->isEnabled() && (area->subWindowList().size() == 2), "Close Others enables with two open windows");
                actCloseOthers->trigger(); QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); QApplication::processEvents();
                check((area->subWindowList().size() == 1) && (area->activeSubWindow() == activeBefore) && (actCloseOthers->isEnabled() == false), "Close Others keeps only the active window and disables");
            }
            while (area->subWindowList().isEmpty() == false) closeWindow(area->subWindowList().first());
            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete); QApplication::processEvents();
        }
    }
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);

    MdiMainWindow window;
    window.resize(1600, 1000);
    window.show();
    QApplication::processEvents();

    QMdiArea* area{ window.findChild<QMdiArea*>() };
    check(area != nullptr, "the main window carries an editor area");

    testMainWindowMenusAndToolbars(window, area);

    std::printf("[document windows] the page tabs stay in sight while the editor area shrinks\n");
    if (area != nullptr)
    {
        // One document of each kind, with every page built: the design page of a state machine
        // is the tallest thing any of them holds.
        QMetaObject::invokeMethod(&window, "onFileNewSI");
        QMetaObject::invokeMethod(&window, "onFileNewFSM");
        QMetaObject::invokeMethod(&window, "onFileNewDT");
        QApplication::processEvents();

        const QList<QMdiSubWindow*> windows{ area->subWindowList() };
        check(windows.size() == 3, "three document windows are open");

        for (QMdiSubWindow* sub : windows)
        {
            area->setActiveSubWindow(sub);
            QApplication::processEvents();

            MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
            QTabWidget* tabs{ child != nullptr
                              ? child->findChild<QTabWidget*>(QString(), Qt::FindDirectChildrenOnly)
                              : nullptr };
            if (tabs != nullptr)
            {
                // Reach every page, so no page is left unbuilt and out of the measurement.
                for (int i = 0; i < tabs->count(); ++i)
                {
                    tabs->setCurrentIndex(i);
                    QApplication::processEvents();
                }

                tabs->setCurrentIndex(0);
                QApplication::processEvents();
            }
        }

        // The most height a document window may ask for, so the Output dock can still grow.
        const int shortest{ LusanTest::roomFor(0, 300).height() };
        for (QMdiSubWindow* sub : windows)
        {
            MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
            const int wanted{ child != nullptr ? child->minimumSizeHint().height() : -1 };
            std::printf("  %-18s asks for at least %d px\n", sub->widget()->metaObject()->className(), wanted);
            check((wanted > 0) && (wanted <= shortest), "the document window fits a short editor area");
        }

        // The Navigation dock beside the editor area has a floor of its own, so it is closed:
        // then only the documents can stop the Output dock dragged up as far as it goes.
        ads::CDockManager* docks{ window.findChild<ads::CDockManager*>() };
        ads::CDockWidget* navi{ docks != nullptr ? docks->findDockWidget(QStringLiteral("NavigationDock")) : nullptr };
        check(navi != nullptr, "the main window carries the Navigation dock");
        if (navi != nullptr)
        {
            navi->toggleView(false);
            QApplication::processEvents();
        }

        QWidget* editorItem{ nullptr };
        QSplitter* rows{ editorRows(docks, editorItem) };
        check(rows != nullptr, "the editor area and the Output dock share a splitter");
        const QList<int> restore{ rows != nullptr ? rows->sizes() : QList<int>() };
        if (rows != nullptr)
        {
            QList<int> dragged;
            for (int i = 0; i < rows->count(); ++i)
            {
                dragged.append(rows->widget(i) == editorItem ? 1 : 5000);
            }

            rows->setSizes(dragged);
            QApplication::processEvents();
        }

        for (QMdiSubWindow* sub : windows)
        {
            area->setActiveSubWindow(sub);
            QApplication::processEvents();
            MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
            const bool inSight{ tabsInSight(child, *area) };
            check(inSight, "the page tabs are inside the editor area");
            QTabBar* bar{ pageTabs(child) };
            if ((inSight == false) && (bar != nullptr))
            {
                const int top{ bar->mapTo(area->viewport(), QPoint(0, 0)).y() };
                std::printf("    %s: the tabs take %d to %d px, the editor area is %d px and shows %d px\n"
                           , sub->widget()->metaObject()->className(), top, top + bar->height()
                           , area->height(), area->viewport()->height());
            }
        }

        if (rows != nullptr)
        {
            rows->setSizes(restore);
        }

        if (navi != nullptr)
        {
            navi->toggleView(true);
        }

        QApplication::processEvents();
    }

    std::printf("[document windows] switching documents leaves every window and the Properties panel as they were\n");
    if (area != nullptr)
    {
        const QList<QMdiSubWindow*> windows{ area->subWindowList() };
        QMdiSubWindow* fsm{ nullptr };
        for (QMdiSubWindow* sub : windows)
        {
            if (sub->widget()->inherits("StateMachine"))
            {
                fsm = sub;
            }
        }

        check(fsm != nullptr, "a state machine window is open");
        if (fsm != nullptr)
        {
            area->setActiveSubWindow(fsm);
            QTabWidget* tabs{ fsm->widget()->findChild<QTabWidget*>(QString(), Qt::FindDirectChildrenOnly) };
            if (tabs != nullptr)
            {
                tabs->setCurrentIndex(tabs->count() - 1);
            }

            QDockWidget* dock{ fsm->findChild<QDockWidget*>(QStringLiteral("SMPropertiesDock")) };
            QMainWindow* page{ dock != nullptr ? qobject_cast<QMainWindow*>(dock->parentWidget()) : nullptr };
            LusanTest::letPass(500);
            const bool docked{ (page != nullptr) && dock->isVisible() };
            if (docked)
            {
                const int before{ dock->width() };
                dragDockEdge(*page, *dock, -80);
                checkArrives([&]() { return dock->width() == (before + 80); }, "dragging the separator widens the Properties panel");
            }
            else
            {
                std::printf("  the Properties panel is placed outside the Design page, its width is not checked\n");
            }

            QHash<QMdiSubWindow*, QSize> sizes;
            for (QMdiSubWindow* sub : windows)
            {
                sizes.insert(sub, sub->size());
            }

            const int panelWidth{ docked ? dock->width() : -1 };
            for (QMdiSubWindow* sub : windows)
            {
                if (sub == fsm)
                    continue;

                area->setActiveSubWindow(sub);
                LusanTest::letPass(100);
                bool unchanged{ true };
                for (QMdiSubWindow* other : windows)
                {
                    unchanged = unchanged && other->isMaximized() && (other->size() == sizes.value(other));
                }

                check(unchanged, "activating a document neither restores nor resizes another window");

                area->setActiveSubWindow(fsm);
                LusanTest::letPass(100);
                checkArrives([&]() { return (docked == false) || (dock->width() == panelWidth); }, "the Properties panel keeps the width it was given");
            }

            if (docked)
            {
                const QSize full{ window.size() };
                window.resize(700, full.height());
                checkArrives([&]() { return dock->width() < panelWidth; }, "a narrow main window squeezes the Properties panel");

                window.resize(full);
                checkArrives([&]() { return dock->width() == panelWidth; }, "the Properties panel gets its width back when the window grows");
            }
        }
    }

    std::printf("[document windows] closing a window returns to the one active before it\n");
    if (area != nullptr)
    {
        QMetaObject::invokeMethod(&window, "onFileNewSI");
        QMetaObject::invokeMethod(&window, "onFileNewSI");
        QApplication::processEvents();

        // Creation order is SI, FSM, DT, SI, SI.
        const QList<QMdiSubWindow*> windows{ area->subWindowList() };
        check(windows.size() == 5, "five document windows are open");
        if (windows.size() == 5)
        {
            area->setActiveSubWindow(windows.at(0));
            area->setActiveSubWindow(windows.at(2));
            closeWindow(windows.at(2));
            check(area->activeSubWindow() == windows.at(0), "closing the active window activates the one active before it");

            closeWindow(windows.at(3));
            check(area->activeSubWindow() == windows.at(0), "closing an inactive window keeps the active one");

            // Open: SI0, FSM1, SI4. A tab drag moves the active window to the end.
            QTabBar* bar{ area->findChild<QTabBar*>(QString(), Qt::FindDirectChildrenOnly) };
            check(bar != nullptr, "the editor area shows its windows as tabs");
            if (bar != nullptr)
            {
                area->setActiveSubWindow(windows.at(4));
                area->setActiveSubWindow(windows.at(0));
                bar->moveTab(0, 2);
                QApplication::processEvents();
                closeWindow(windows.at(1));
                check(area->activeSubWindow() == windows.at(0), "closing an inactive window after a tab move keeps the active one");

                closeWindow(windows.at(0));
                check(area->activeSubWindow() == windows.at(4), "the order of activation survives a tab move");
            }
        }
    }

    std::printf("[properties] a name typed in the navigation panel is kept when the document is left\n");
    if (area != nullptr)
    {
        QTemporaryDir dir;
        const QString data{ QStringLiteral(LUSAN_TEST_DATA_DIR) + QStringLiteral("/FullFeature.fsml") };
        const QStringList files{ dir.filePath(QStringLiteral("one.fsml")), dir.filePath(QStringLiteral("two.fsml")) };
        QList<QMdiSubWindow*> windows;
        for (const QString& file : files)
        {
            check(QFile::copy(data, file) && window.openFile(file), "the document opens");
            QApplication::processEvents();
            windows.append(area->activeSubWindow());
            QTabWidget* tabs{ windows.last()->widget()->findChild<QTabWidget*>(QString(), Qt::FindDirectChildrenOnly) };
            check(tabs != nullptr, "the document has pages");
            if (tabs != nullptr)
            {
                tabs->setCurrentIndex(tabs->count() - 1);
            }
        }

        // The place of the panel is a setting, so the settings of the reader stay out of it.
        const QString appName{ QCoreApplication::applicationName() };
        QCoreApplication::setApplicationName(QStringLiteral("lusan-window-test"));
        window.setDesignWidgetPlacement(MdiMainWindow::eDesignWidget::Properties, MdiMainWindow::eDesignPlace::InNavigation);
        window.activateWindow();
        const auto typeName{ [&](QMdiSubWindow* sub, const QString& name) {
                window.activateWindow();
                area->setActiveSubWindow(sub);
                LusanTest::letPass(0);
                SMDesign* design{ sub->widget()->findChild<SMDesign*>() };
                NaviDesignPanel* host{ window.findChild<NaviDesignPanel*>() };
                const SMStateEntry* state{ design != nullptr ? design->getModel().getData().findState(QStringLiteral("Operational")) : nullptr };
                check((host != nullptr) && (state != nullptr), "the navigation shows the Properties panel, the document has the state");
                if ((host == nullptr) || (state == nullptr))
                    return 0u;

                const uint32_t id{ state->getId() };
                design->getModel().getSelectionModel().setSelection(QList<uint32_t>{ id });
                LusanTest::letPass(0);
                QLineEdit* field{ nullptr };
                for (QLineEdit* edit : window.findChildren<QLineEdit*>())
                {
                    field = (edit->isVisible() && (edit->text() == QStringLiteral("Operational")) ? edit : field);
                }

                check(field != nullptr, "the panel shows the name of the state");
                if (field != nullptr)
                {
                    field->setFocus();
                    field->selectAll();
                    field->insert(name);
                    check(field->hasFocus(), "the cursor is in the name");
                }

                return id;
            } };

        const uint32_t first{ typeName(windows[0], QStringLiteral("Working")) };
        SMDesign* design{ windows[0]->widget()->findChild<SMDesign*>() };
        area->setActiveSubWindow(windows[1]);
        LusanTest::letPass(0);
        const SMStateEntry* renamed{ design->getModel().getData().findStateById(first) };
        check((renamed != nullptr) && (renamed->getName() == QStringLiteral("Working")), "the name typed before the switch is in the document");

        // A panel of its own goes with the cursor in the name of the state.
        {
            SMPropertiesPanel panel(design->getModel());
            panel.show();
            panel.activateWindow();
            QApplication::processEvents();
            QLineEdit* field{ nullptr };
            for (QLineEdit* edit : panel.findChildren<QLineEdit*>())
            {
                field = (edit->isVisible() && (edit->text() == QStringLiteral("Working")) ? edit : field);
            }

            check((field != nullptr) && (panel.currentPage() == SMPropertiesPanel::PageState), "the panel shows the state");
            if (field != nullptr)
            {
                field->setFocus();
                check(field->hasFocus(), "the cursor is in the panel");
            }
        }

        // The document goes with the cursor still in the panel that shows it.
        typeName(windows[1], QStringLiteral("Leaving"));
        closeWindow(windows[1]);
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        LusanTest::letPass(0);
        check(area->subWindowList().contains(windows[1]) == false, "the document closes while its state is edited");
        closeWindow(windows[0]);
        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        LusanTest::letPass(0);
        window.setDesignWidgetPlacement(MdiMainWindow::eDesignWidget::Properties, MdiMainWindow::eDesignPlace::InDesign);
        QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
        QCoreApplication::setApplicationName(appName);
    }

    std::printf("[live logs] picking a row stops the table following the newest log\n");
    {
        const QString archive{ QDir(LusanTest::testFolder()).filePath(QStringLiteral("lusan-follow-test.sqlog")) };
        QFile::remove(archive);
        check(writeArchive(archive, 40), "the test archive is written");

        ArchiveLiveViewer live(&window);
        live.resize(1200, 600);
        QApplication::processEvents();

        LogSessionBar* bar{ live.findChild<LogSessionBar*>() };
        QTableView* table{ live.findChild<QTableView*>() };
        check(bar != nullptr, "the live window carries a session bar");
        check(table != nullptr, "the live window carries a table");

        if ((bar != nullptr) && (table != nullptr) && (live.logModel() != nullptr))
        {
            live.logModel()->openDatabase(archive, true);
            live.logModel()->readLogsAsynchronous();
            check(waitForRows(*table), "the window shows the archived rows");

            // The window opens holding the end of the log.
            check(bar->isFollowing(), "a new live window follows the newest log");

            table->selectRow(0);
            QApplication::processEvents();
            check(bar->isFollowing() == false, "a picked row releases the follow");

            QToolButton* toEnd{ bar->ctrlMoveBottom() };
            check(toEnd != nullptr, "the session bar carries the end button");
            if (toEnd != nullptr)
            {
                toEnd->click();
                QApplication::processEvents();
                check(bar->isFollowing(), "the end button takes the follow back");
                const QModelIndexList picked{ table->selectionModel()->selectedRows() };
                check((picked.size() == 1) && (picked.first().row() == table->model()->rowCount() - 1), "the selection moves to the last row");
            }

            std::printf("[live logs] hiding a scope keeps the picked row and starts the search again\n");
            SearchLineEdit* search{ live.findChild<SearchLineEdit*>() };
            QLabel* counter{ search != nullptr ? search->findChild<QLabel*>(QStringLiteral("searchCounter")) : nullptr };
            check(counter != nullptr, "the search box carries a counter");
            if (counter != nullptr)
            {
                const int rows{ table->model()->rowCount() };
                search->setText(QStringLiteral("line 2"));
                live.search();
                QApplication::processEvents();
                check(counter->text().isEmpty() == false, "the search reports its hits");

                // The odd lines are written by the scope 4 and the even ones by the scope 3.
                int picked{ -1 };
                int hidden{ 0 };
                const int message{ static_cast<int>(live.logModel()->getActiveColumns().indexOf(LoggingModelBase::eColumn::LogColumnMessage)) };
                for (int row = 0; row < live.logModel()->rowCount(); ++row)
                {
                    const areg::LogEntry* entry{ live.logModel()->getLogData(row) };
                    hidden += (entry->logScopeId == 4u) ? 1 : 0;
                    picked = (std::strcmp(entry->logMessage, "line 30") == 0) ? row : picked;
                }

                check(hidden == 20, "half of the lines belong to the scope to hide");
                table->selectRow(picked);
                live.logModel()->setScopesRefused(1u, QSet<uint32_t>{ 4u }, true, 0);
                QApplication::processEvents();

                const QModelIndexList selected{ table->selectionModel()->selectedRows(message) };
                check(table->model()->rowCount() == (rows - hidden), "only the rows of the scope are hidden");
                check((selected.size() == 1) && (selected.first().data().toString() == QStringLiteral("line 30")), "the picked row stays picked");
                check(counter->text().isEmpty(), "a search walked before the change starts again");

                live.logModel()->setScopesRefused(1u, QSet<uint32_t>{ 4u }, false, 0);
                QApplication::processEvents();
                check(table->model()->rowCount() == rows, "the rows come back with the scope");
            }
        }

        live.logModel()->closeDatabase();
        QFile::remove(archive);
    }

    std::printf("[log archive] saving an opened log file keeps the logs\n");
    if (area != nullptr)
    {
        const auto bytesOf = [](const QString& path) {
                QFile file(path);
                return (file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
            };

        const QTemporaryDir dir;
        const QString archive{ dir.filePath(QStringLiteral("kept.sqlog")) };
        check(writeArchive(archive, 40), "the archive to save is written");
        const QByteArray before{ bytesOf(archive) };
        check(before.startsWith("SQLite format 3"), "the archive is a database");

        MdiChild* child{ window.openFile(archive) ? qobject_cast<MdiChild*>(area->activeSubWindow()->widget()) : nullptr };
        check((child != nullptr) && child->isOfflineLogViewerWindow(), "the archive opens in a log window");
        if (child != nullptr)
        {
            check(child->save(), "saving an archive succeeds");
            check(bytesOf(archive) == before, "saving an archive keeps its bytes");

            check(child->saveFile(archive), "saving an archive under its own name succeeds");
            check(bytesOf(archive) == before, "saving an archive under its own name keeps its bytes");

            check(QDir(dir.path()).mkdir(QStringLiteral("sub")), "the folder is made");
            check(child->saveFile(dir.filePath(QStringLiteral("sub/../kept.sqlog"))), "another spelling of the path succeeds");
            check(bytesOf(archive) == before, "another spelling of the path keeps the bytes");

            const QString linked{ dir.filePath(QStringLiteral("linked.sqlog")) };
            std::error_code error;
            std::filesystem::create_hard_link(archive.toStdU16String(), linked.toStdU16String(), error);
            if (!error)
            {
                check(child->saveFile(linked), "a second name of the same file succeeds");
                check(bytesOf(archive) == before, "a second name of the same file keeps the bytes");
            }

            const QString copy{ dir.filePath(QStringLiteral("copy.sqlog")) };
            check(child->saveFile(copy), "saving to another file succeeds");
            check(bytesOf(copy) == before, "the other file is an equal copy");
            check(child->saveFile(copy), "saving over an existing copy succeeds");
            check(bytesOf(copy) == before, "the replaced copy is equal");

            const QString named{ dir.filePath(QStringLiteral("gr") + QChar(0x00F6) + QChar(0x0414) + QStringLiteral(".sqlog")) };
            check(child->saveFile(named), "saving to a name with national letters succeeds");
            check(bytesOf(named) == before, "the file with national letters is an equal copy");

            check(QFileInfo(child->currentFile()) == QFileInfo(archive), "the window stays on the opened archive");
            child->setModified(false);
            area->activeSubWindow()->close();
            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            LusanTest::letPass(0);
        }

        check(bytesOf(archive) == before, "the archive is unchanged after its window closes");
    }

    std::printf("[navigation] a double click on the current navigator opens or collapses the panel once\n");
    {
        NavigationDock* dock{ window.findChild<NavigationDock*>() };
        NaviTabRail* rail{ dock != nullptr ? dock->findChild<NaviTabRail*>() : nullptr };
        check(rail != nullptr, "the navigation panel has its rail");
        if (rail != nullptr)
        {
            const QPointF first(rail->width() / 2.0, rail->width() / 2.0);
            const auto click = [rail, first](QEvent::Type type) {
                    QMouseEvent event(type, first, rail->mapToGlobal(first), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
                    QApplication::sendEvent(rail, &event);
                    QApplication::processEvents();
                };

            click(QEvent::Type::MouseButtonPress);
            dock->setContentCollapsed(true);
            click(QEvent::Type::MouseButtonPress);
            check(dock->isContentCollapsed() == false, "the first click opens the panel");
            LusanTest::letPass(1000);
            click(QEvent::Type::MouseButtonDblClick);
            check(dock->isContentCollapsed() == false, "the second click leaves the panel open, also when it is late");

            click(QEvent::Type::MouseButtonPress);
            click(QEvent::Type::MouseButtonDblClick);
            check(dock->isContentCollapsed(), "a double click on an open panel collapses it");
            dock->setContentCollapsed(false);
        }
    }

    std::printf("[document windows] the tab of every document kind shows the mark of unsaved changes\n");
    if (area != nullptr)
    {
        const QTemporaryDir dir;
        for (const auto& created : { qMakePair("onFileNewSI", "siml"), qMakePair("onFileNewFSM", "fsml"), qMakePair("onFileNewDT", "dtml") })
        {
            QMetaObject::invokeMethod(&window, created.first);
            QApplication::processEvents();
            QMdiSubWindow* sub{ area->subWindowList().last() };
            MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
            check(child != nullptr, "the new document has a window");
            if (child == nullptr)
                continue;

            const QByteArray kind{ child->metaObject()->className() };
            const QString name{ QStringLiteral("marked.") + QLatin1String(created.second) };
            const QString path{ dir.filePath(name) };
            const QString newTitle{ tabTextOf(*area, sub) };
            check((newTitle.isEmpty() == false) && newTitle.contains(QLatin1Char('.') + QLatin1String(created.second)), (kind + ": the tab of a new document has a file name").constData());
            check(markedPart(tabIconOf(*area, sub)) > 5, (kind + ": a new document has the mark").constData());
            if (child->documentModel() != nullptr)
            {
                child->documentModel()->getUndoStack().push(new QUndoCommand(QStringLiteral("edit")));
                child->undo();
                QApplication::processEvents();
                check(markedPart(tabIconOf(*area, sub)) > 5, (kind + ": a document without a file keeps the mark when its edit is undone").constData());
            }

            check(child->saveFile(path), "the document is saved");
            QApplication::processEvents();
            check(markedPart(tabIconOf(*area, sub)) == 0, (kind + ": a saved document has no mark").constData());
            check(tabTextOf(*area, sub).contains(name), (kind + ": the tab of a saved document names its file").constData());

            check(typeDescription(*child), "the first page has a description to type in");
            check(child->isModified(), (kind + ": typing changes the document").constData());
            check(markedPart(tabIconOf(*area, sub)) > 5, (kind + ": the tab of a changed document has the mark").constData());

            check(child->saveFile(path), "the changed document is saved");
            QApplication::processEvents();
            check(markedPart(tabIconOf(*area, sub)) == 0, (kind + ": saving takes the mark away").constData());
            closeWindow(sub);

            check(window.openFile(path), "the document opens from its file");
            QApplication::processEvents();
            sub = area->subWindowList().last();
            child = qobject_cast<MdiChild*>(sub->widget());
            check(markedPart(tabIconOf(*area, sub)) == 0, (kind + ": an opened document has no mark").constData());
            check(tabTextOf(*area, sub).contains(name), (kind + ": the tab of an opened document names its file").constData());
            if ((child != nullptr) && (child->documentModel() != nullptr))
            {
                child->documentModel()->getUndoStack().push(new QUndoCommand(QStringLiteral("edit")));
                QApplication::processEvents();
                check(markedPart(tabIconOf(*area, sub)) > 5, (kind + ": an edit of an opened document sets the mark").constData());
                check(tabTextOf(*area, sub).contains(name), (kind + ": the tab of a changed document names its file").constData());
                child->undo();
                QApplication::processEvents();
                check(markedPart(tabIconOf(*area, sub)) == 0, (kind + ": undoing the edit takes the mark away").constData());
            }

            closeWindow(sub);
        }

        const QString machine{ dir.filePath(QStringLiteral("marked.fsml")) };
        check(window.openStateMachineReadOnly(machine, QStringLiteral("Host : Import")), "the imported state machine opens");
        QApplication::processEvents();
        QMdiSubWindow* sub{ area->subWindowList().last() };
        check(tabTextOf(*area, sub).contains(QStringLiteral("marked.fsml [read only]")), "the tab of an imported state machine names its file and that it is read only");
        check(window.openFile(machine), "the imported state machine opens on its own");
        QApplication::processEvents();
        check(tabTextOf(*area, sub).contains(QStringLiteral("marked.fsml")) && (tabTextOf(*area, sub).contains(QStringLiteral("read only")) == false), "opened on its own, it is not read only");
        closeWindow(sub);
    }

    std::printf("[newer document] the message names the version, and no window is opened\n");
    {
        const QTemporaryDir dir;
        const QMdiArea* area{ window.findChild<QMdiArea*>() };
        check(area != nullptr, "the main window has the area of the documents");
        const qsizetype before{ area != nullptr ? area->subWindowList().size() : 0 };
        const QList<QStringList> documents{ { QStringLiteral("new.siml"), QStringLiteral("ServiceInterface") }
                                          , { QStringLiteral("new.dtml"), QStringLiteral("DataTypeDocument") }
                                          , { QStringLiteral("new.fsml"), QStringLiteral("StateMachine") } };
        for (const QStringList& document : documents)
        {
            const QString path{ dir.filePath(document[0]) };
            QFile file(path);
            check(file.open(QIODevice::WriteOnly) && (file.write(QStringLiteral("<%1 FormatVersion=\"99.0.0\"></%1>").arg(document[1]).toUtf8()) > 0), "the document is written");
            file.close();

            QString text;
            QTimer closer;
            QObject::connect(&closer, &QTimer::timeout, [&text, &closer]() {
                    QMessageBox* box{ qobject_cast<QMessageBox*>(QApplication::activeModalWidget()) };
                    if (box != nullptr)
                    {
                        closer.stop();
                        text = box->text();
                        box->accept();
                    }
                });
            closer.start(0);
            check(window.openFile(path) == false, "the document is not opened");
            check(text.contains(document[0]) && text.contains(QStringLiteral("99.0.0")), "the message names the file and its version");
        }

        check((area != nullptr) && (area->subWindowList().size() == before), "no window is left open");
    }

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
