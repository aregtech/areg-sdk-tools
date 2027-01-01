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
 *  \file        tests/common/KeyTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The keys of the main window and of its panels.
 *
 *                 1. No key belongs to two commands of the main window, with documents open.
 *                 2. One command closes a document, and the panels of the navigation have keys.
 *                 3. The keys of a list work in the list and not in a text field.
 *                 4. The keys of the sections work inside the sections only.
 *
 *  Usage: lusan_key_tests
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/common/DataTypeListView.hpp"
#include "lusan/view/common/DataTypePage.hpp"
#include "lusan/view/common/DocValidationPanel.hpp"
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviFileSystem.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/common/NaviOfflineLogsScopes.hpp"
#include "lusan/view/sm/SMSectionChrome.hpp"

#include "tests/common/KeyScan.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <DockManager.h>
#include <DockWidget.h>

#include <QClipboard>
#include <QComboBox>
#include <QLineEdit>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTableView>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeView>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <cstdio>
#include <cstring>

namespace
{
    int gChecks  { 0 };
    int gFailures{ 0 };

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    void testMainWindow(void)
    {
        std::printf("[main window] every key belongs to one command\n");
        MdiMainWindow window;
        window.show();
        QApplication::processEvents();
        QMdiArea* area{ window.findChild<QMdiArea*>() };
        check(area != nullptr, "the main window has its area");
        if (area == nullptr)
            return;

        for (const char* create : { "onFileNewSI", "onFileNewDT", "onFileNewFSM", "onFileNewSI" })
        {
            check(QMetaObject::invokeMethod(&window, create), "a document is created");
            QApplication::processEvents();
            const QStringList shared{ LusanTest::sharedKeys(window) };
            check(shared.isEmpty(), "no key belongs to two commands");
            for (const QString& line : shared)
            {
                std::printf("         %s\n", qPrintable(line));
            }

            const QStringList overlaps{ LusanTest::overlappingKeys(window, window.getNaviOfflineScopes()) };
            check(overlaps.isEmpty(), "the scope panel shares no key with a command that runs");
            for (const QString& line : overlaps)
            {
                std::printf("         %s\n", qPrintable(line));
            }

            check(LusanTest::pressKey(window.getNaviOfflineScopes(), Qt::Key_F, Qt::ControlModifier), "the scope panel takes Ctrl+F");
        }

        const QMap<QString, QStringList> commands{ LusanTest::commandsByKey(window, true) };
        check(commands.value(QStringLiteral("Ctrl+W")) == QStringList{ QStringLiteral("Close") }, "Ctrl+W closes a document");
        for (const char* key : { "Alt+1", "Alt+2", "Alt+3", "Alt+4", "Alt+5", "Alt+6" })
        {
            check(commands.value(QString::fromLatin1(key)).size() == 1, "every panel of the navigation has its key");
        }

        for (QMdiSubWindow* sub : area->subWindowList())
        {
            qobject_cast<MdiChild*>(sub->widget())->setModified(false);
        }

        const qsizetype before{ area->subWindowList().size() };
        for (QAction* action : window.findChildren<QAction*>())
        {
            if (action->shortcuts().contains(QKeySequence(QStringLiteral("Ctrl+W"))))
            {
                action->trigger();
                break;
            }
        }

        QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        QApplication::processEvents();
        check(area->subWindowList().size() == before - 1, "the command of Ctrl+W closes one document");
    }

    void testList(void)
    {
        std::printf("[list] the keys of a list work in the list and not in a text field\n");
        StateMachineModel model;
        DataTypeModel& types{ model.getDataTypeModel() };
        types.createDataType(QStringLiteral("First"), DataTypeBase::eCategory::Structure);
        types.createDataType(QStringLiteral("Second"), DataTypeBase::eCategory::Structure);
        DataTypePage page(types, QStringLiteral("Data Types"));
        page.resize(1200, 800);
        page.show();
        page.activateWindow();
        QApplication::processEvents();

        QTreeWidget& table{ *page.getList()->ctrlTableList() };
        table.setCurrentItem(table.topLevelItem(0));
        QApplication::processEvents();

        QLineEdit field(&page);
        field.show();
        field.setFocus();
        for (const Qt::Key key : { Qt::Key_A, Qt::Key_D, Qt::Key_T, Qt::Key_Up, Qt::Key_Down })
        {
            QKeyEvent press(QEvent::KeyPress, key, Qt::ControlModifier);
            QApplication::sendEvent(&field, &press);
        }

        check(LusanTest::commandsByKey(page, true).contains(QStringLiteral("Ctrl+D")) == false, "no button of the page listens to Ctrl+D");
        check(table.topLevelItemCount() == 2, "a text field leaves the list alone");

        table.setFocus();
        check(table.hasFocus(), "the list has the focus");
        check(LusanTest::pressKey(table, Qt::Key_D, Qt::ControlModifier), "the list takes Ctrl+D");
        check(table.topLevelItemCount() == 1, "Ctrl+D in the list deletes the selected entry");
        check(LusanTest::pressKey(table, Qt::Key_A, Qt::ControlModifier), "the list takes Ctrl+A");
        check(table.topLevelItemCount() == 2, "Ctrl+A in the list adds an entry");
        table.setFocus();
        check(LusanTest::pressKey(table, Qt::Key_W, Qt::ControlModifier) == false, "other keys are left to the window");

        table.editItem(table.topLevelItem(0), 0);
        QApplication::processEvents();
        QWidget* editor{ QApplication::focusWidget() };
        check((editor != nullptr) && (editor != &table) && table.isAncestorOf(editor), "a cell of the list is edited");
        if (editor != nullptr)
        {
            check(LusanTest::pressKey(*editor, Qt::Key_D, Qt::ControlModifier) == false, "the list takes no key while a cell is edited");
            QKeyEvent press(QEvent::KeyPress, Qt::Key_D, Qt::ControlModifier);
            QApplication::sendEvent(editor, &press);
            check(table.topLevelItemCount() == 2, "Ctrl+D in the edited cell deletes nothing");
        }
    }

    void testSections(void)
    {
        std::printf("[sections] Alt and a digit open a section only while the focus is inside\n");
        QWidget window;
        QVBoxLayout layout(&window);
        QLineEdit outside(&window);
        SMSectionChrome chrome(&window);
        QLineEdit* first{ new QLineEdit };
        QLineEdit* second{ new QLineEdit };
        chrome.addSection(QIcon(), QStringLiteral("First"), first);
        chrome.addSection(QIcon(), QStringLiteral("Second"), second);
        layout.addWidget(&outside);
        layout.addWidget(&chrome);
        chrome.setCurrentSection(0);
        window.show();
        window.activateWindow();
        QApplication::processEvents();

        outside.setFocus();
        check(LusanTest::pressKey(outside, Qt::Key_2, Qt::AltModifier) == false, "outside the key is left to the window");
        check(chrome.sectionButton(1)->isChecked() == false, "outside no section opens");

        first->setFocus();
        check(first->hasFocus(), "the focus is in the first section");
        check(LusanTest::pressKey(*first, Qt::Key_2, Qt::AltModifier), "inside the sections take the key");
        check(chrome.sectionButton(1)->isChecked(), "Alt+2 opens the second section");
        check(first->text().isEmpty(), "the key writes nothing into the field");
        first->setFocus();
        check(LusanTest::pressKey(*first, Qt::Key_5, Qt::AltModifier) == false, "a digit without a section is left to the window");
        outside.setFocus();
        check(LusanTest::pressKey(outside, Qt::Key_1, Qt::AltModifier) == false, "the key is free again after the focus has left");
    }

    bool writeSmallLogArchive(const QString& path)
    {
        constexpr ITEM_ID Process{ 256 };
        areg::logger::LogSqliteDatabase db;
        if (!db.connect(areg::String(path.toUtf8().constData()), areg::DatabaseRole::Recorder))
            return false;
        const areg::DateTime now{ areg::DateTime::now() };
        areg::ConnectedInstance inst;
        inst.ciSource = areg::MessageSource::SourceClient; inst.ciBitness = areg::InstanceBitness::Bitness64;
        inst.ciCookie = Process; inst.ciTimestamp = 1; inst.ciInstance = "app"; inst.ciLocation = "app";
        db.log_instance_connected(inst, now);
        db.log_scope_activate("app_main_first", 11u, static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs), Process, now);
        areg::LogEntry e{ };
        e.logMsgType = areg::LogMessageType::MessageText; e.logMessagePrio = areg::LogPriority::PrioInfo;
        e.logDataType = areg::LogDataType::Remote; e.logCookie = Process; e.logModuleId = Process;
        e.logThreadId = 2u; e.logScopeId = 11u; e.logTimestamp = 1000; e.logReceived = 1000;
        e.logMessageLen = 9u; e.logModuleLen = 3u; e.logThreadLen = 6u;
        std::memcpy(e.logMessage, "hello log", 10); std::memcpy(e.logModule, "app", 4); std::memcpy(e.logThread, "worker", 7);
        db.log_message(e);
        db.commit(true);
        db.disconnect();
        return true;
    }

    QAction* findMenuAction(QMenu& menu, const QKeySequence& key)
    {
        for (QAction* action : menu.actions())
            if (action->shortcuts().contains(key))
                return action;
        return nullptr;
    }

    void testEditMenu(void)
    {
        std::printf("[edit menu] unified Edit actions, enablement, and clipboard routing\n");
        MdiMainWindow window;
        window.show();
        window.activateWindow();
        QApplication::processEvents();

        QMenu* editMenu{ nullptr };
        for (QAction* top : window.menuBar()->actions())
            if ((top->menu() != nullptr) && (top->text().remove(QChar('&')) == QStringLiteral("Edit")))
                editMenu = top->menu();
        QMdiArea* area{ window.findChild<QMdiArea*>() };
        check((editMenu != nullptr) && (area != nullptr), "the main window has Edit menu and MDI area");
        if (!editMenu || !area)
            return;

        QAction* actCut      { findMenuAction(*editMenu, QKeySequence::Cut) };
        QAction* actCopy     { findMenuAction(*editMenu, QKeySequence::Copy) };
        QAction* actPaste    { findMenuAction(*editMenu, QKeySequence::Paste) };
        QAction* actFind     { findMenuAction(*editMenu, QKeySequence::Find) };
        QAction* actFindNext { findMenuAction(*editMenu, QKeySequence(Qt::Key_F3)) };
        QAction* actFindPrev { findMenuAction(*editMenu, QKeySequence(Qt::SHIFT | Qt::Key_F3)) };
        QAction* actNextProb { findMenuAction(*editMenu, QKeySequence(Qt::Key_F8)) };
        QAction* actPrevProb { findMenuAction(*editMenu, QKeySequence(Qt::SHIFT | Qt::Key_F8)) };
        check(actCut && actCopy && actPaste && actFind && actFindNext && actFindPrev && actNextProb && actPrevProb
              , "Edit has Cut/Copy/Paste, Find/F3/Shift+F3, and F8/Shift+F8");
        if (!actCut || !actCopy || !actPaste || !actFind || !actFindNext || !actFindPrev || !actNextProb || !actPrevProb)
            return;

        struct DocCase { const char* slot; bool canFind; };
        for (const DocCase& dc : { DocCase{ "onFileNewSI", false }, DocCase{ "onFileNewDT", false }, DocCase{ "onFileNewFSM", true } })
        {
            check(QMetaObject::invokeMethod(&window, dc.slot), "document opens");
            QApplication::processEvents();
            check((actFind->isEnabled() == dc.canFind) && (actFindNext->isEnabled() == dc.canFind) && (actFindPrev->isEnabled() == dc.canFind)
                  , "Find/Find Next/Find Previous match document capability");
            check(actNextProb->isEnabled() && actPrevProb->isEnabled(), "document enables Next/Previous Problem");
        }

        // Focused QLineEdit: Cut/Copy/Paste follow selection and clipboard, and execute on the input.
        QApplication::clipboard()->clear();
        QLineEdit field(&window);
        field.setText(QStringLiteral("alpha"));
        field.show();
        field.setFocus();
        QApplication::processEvents();
        check(!actCut->isEnabled() && !actCopy->isEnabled() && !actPaste->isEnabled(), "unselected QLineEdit with empty clipboard disables Cut/Copy/Paste");
        field.selectAll();
        QApplication::processEvents();
        check(actCut->isEnabled() && actCopy->isEnabled(), "selected QLineEdit enables Cut and Copy");
        actCopy->trigger();
        QApplication::processEvents();
        check((QApplication::clipboard()->text() == QStringLiteral("alpha")) && actPaste->isEnabled(), "Edit > Copy copies QLineEdit and enables Paste");
        actCut->trigger();
        QApplication::processEvents();
        check(field.text().isEmpty(), "Edit > Cut cuts from focused QLineEdit");
        actPaste->trigger();
        QApplication::processEvents();
        check(field.text() == QStringLiteral("alpha"), "Edit > Paste pastes into focused QLineEdit");
        field.hide();

        // OfflineLogViewer: Find + Problem enabled; Copy enabled, Cut/Paste disabled; no key overlaps.
        QTemporaryDir dir;
        const QString archive{ dir.filePath(QStringLiteral("edit-menu-test.sqlog")) };
        check(writeSmallLogArchive(archive) && window.openFile(archive), "offline log viewer opens");
        QApplication::processEvents();
        MdiChild* logChild{ area->activeSubWindow() ? qobject_cast<MdiChild*>(area->activeSubWindow()->widget()) : nullptr };
        QTableView* logTable{ logChild ? logChild->findChild<QTableView*>() : nullptr };
        check(logChild && logChild->isOfflineLogViewerWindow() && logTable, "active window is an offline log viewer");
        if (logTable != nullptr)
        {
            check(LusanTest::waitFor([&]() { return logTable->model() && (logTable->model()->rowCount() >= 1); }), "offline log viewer loads rows");
            logTable->setFocus();
            logTable->selectRow(0);
            QApplication::processEvents();
            check(actFind->isEnabled() && actFindNext->isEnabled() && actFindPrev->isEnabled(), "Log viewer enables Find/Find Next/Find Previous");
            check(actNextProb->isEnabled() && actPrevProb->isEnabled(), "Log viewer enables Next/Previous Problem");
            check(actCopy->isEnabled() && !actCut->isEnabled() && !actPaste->isEnabled(), "Log viewer enables Copy and disables Cut/Paste");
            QApplication::clipboard()->clear();
            actCopy->trigger();
            QApplication::processEvents();
            check(QApplication::clipboard()->text() == QStringLiteral("hello log"), "Edit > Copy copies selected log message");
            check(LusanTest::sharedKeys(window).isEmpty(), "no shared window keys with FSM and Log windows open");
            check(LusanTest::overlappingKeys(window, window.getNaviOfflineScopes()).isEmpty(), "no overlapping keys on NaviOfflineLogsScopes");
            check(LusanTest::pressKey(window.getNaviOfflineScopes(), Qt::Key_F3, Qt::NoModifier), "scope panel takes F3");
            check(LusanTest::pressKey(window.getNaviOfflineScopes(), Qt::Key_F3, Qt::ShiftModifier), "scope panel takes Shift+F3");

            // Regression 1: focus in an unrelated panel (Workspace Explorer) must not act on the active document.
            window.showNaviPanel(NavigationDock::NaviWorkspace);
            QApplication::processEvents();
            if (QTreeView* wsTree = window.getNaviFileSystem().findChild<QTreeView*>())
            {
                wsTree->setFocus();
                QApplication::processEvents();
                check(!actCut->isEnabled() && !actCopy->isEnabled() && !actPaste->isEnabled(), "focus in Workspace tree disables document Cut/Copy/Paste");
                QApplication::clipboard()->clear();
                actCopy->trigger();
                QApplication::processEvents();
                check(QApplication::clipboard()->text().isEmpty(), "Copy in Workspace tree does not copy active log message");
            }
        }

        // Regression 2: editable QComboBox and QSpinBox route Cut/Copy/Paste to their inner QLineEdit.
        QApplication::clipboard()->clear();
        QComboBox combo(&window);
        combo.setEditable(true);
        combo.setEditText(QStringLiteral("150%"));
        combo.show();
        combo.setFocus();
        combo.lineEdit()->selectAll();
        QApplication::processEvents();
        check(actCut->isEnabled() && actCopy->isEnabled(), "selected editable QComboBox enables Cut and Copy");
        actCut->trigger();
        QApplication::processEvents();
        check((QApplication::clipboard()->text() == QStringLiteral("150%")) && combo.currentText().isEmpty(), "Edit > Cut cuts from editable QComboBox");
        combo.hide();

        QApplication::clipboard()->clear();
        QSpinBox spin(&window);
        spin.setRange(0, 999);
        spin.setValue(42);
        spin.show();
        spin.setFocus();
        spin.selectAll();
        QApplication::processEvents();
        check(actCut->isEnabled() && actCopy->isEnabled(), "selected QSpinBox enables Cut and Copy");
        actCopy->trigger();
        QApplication::processEvents();
        check(QApplication::clipboard()->text() == QStringLiteral("42"), "Edit > Copy copies from QSpinBox");
        actCut->trigger();
        QApplication::processEvents();
        QLineEdit* spinEdit{ spin.findChild<QLineEdit*>() };
        check((spinEdit != nullptr) && spinEdit->text().isEmpty(), "Edit > Cut cuts from QSpinBox");
        spin.hide();

        // Regression 3: Copy uses ApplicationShortcut and works in undocked Navigation & Output panels.
        check(actCopy->shortcutContext() == Qt::ApplicationShortcut, "Edit > Copy uses ApplicationShortcut for undocked panels");
        ads::CDockManager* docks{ window.findChild<ads::CDockManager*>() };
        ads::CDockWidget* naviDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("NavigationDock")) : nullptr };
        ads::CDockWidget* outDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("OutputDock")) : nullptr };
        if (naviDock != nullptr)
        {
            window.showNaviPanel(NavigationDock::NaviOfflineLogs);
            naviDock->setFloating();
            QApplication::processEvents();
            QTreeView* scopeTree{ window.getNaviOfflineScopes().findChild<QTreeView*>() };
            check(scopeTree != nullptr, "offline scopes panel has tree view");
            if (scopeTree != nullptr)
            {
                check(LusanTest::waitFor([&]() { return scopeTree->model() && (scopeTree->model()->rowCount() >= 1); }), "offline scopes tree populates");
                QModelIndex idx{ scopeTree->model()->index(0, 0) };
                while (scopeTree->model()->rowCount(idx) > 0)
                {
                    scopeTree->expand(idx);
                    idx = scopeTree->model()->index(0, 0, idx);
                }
                scopeTree->setFocus();
                scopeTree->setCurrentIndex(idx);
                QApplication::processEvents();
                check(actCopy->isEnabled(), "Copy enables in undocked Offline Scopes panel");
                QApplication::clipboard()->clear();
                actCopy->trigger();
                QApplication::processEvents();
                check(QApplication::clipboard()->text().isEmpty() == false, "Edit > Copy copies scope path in undocked Navigation dock");
            }
        }
        if (outDock != nullptr)
        {
            window.showValidationOutput(0);
            outDock->setFloating();
            QApplication::processEvents();
            DocValidationPanel* valPanel{ outDock->findChild<DocValidationPanel*>() };
            QTreeWidget* valTree{ valPanel != nullptr ? valPanel->findChild<QTreeWidget*>() : nullptr };
            check(valTree != nullptr, "Validation panel has tree widget");
            if (valTree != nullptr)
            {
                QTreeWidgetItem* item{ new QTreeWidgetItem(valTree, QStringList{ QStringLiteral("sample finding") }) };
                valTree->setFocus();
                valTree->setCurrentItem(item);
                item->setSelected(true);
                QApplication::processEvents();
                check(actCopy->isEnabled(), "Copy enables in undocked Validation panel");
                QApplication::clipboard()->clear();
                actCopy->trigger();
                QApplication::processEvents();
                check(QApplication::clipboard()->text().contains(QStringLiteral("sample finding")), "Edit > Copy copies finding in undocked Output dock");
            }
        }

        for (QMdiSubWindow* sub : area->subWindowList())
            if (MdiChild* child = qobject_cast<MdiChild*>(sub->widget()))
                child->setModified(false);
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    LusanApplication::setOrganizationName(QStringLiteral("AregtechTests"));
    LusanApplication::setApplicationName(QStringLiteral("lusan_key_tests"));
    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();

    testMainWindow();
    testEditMenu();
    testList();
    testSections();

    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
