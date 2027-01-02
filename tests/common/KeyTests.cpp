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
#include "lusan/data/sm/SMClipboard.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/sm/SMSelectionModel.hpp"
#include "lusan/model/sm/SMStateCommands.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/common/DataTypeListView.hpp"
#include "lusan/view/common/DataTypePage.hpp"
#include "lusan/view/common/DocValidationPanel.hpp"
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviFileSystem.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/common/NaviOfflineLogsScopes.hpp"
#include "lusan/view/log/LogViewerBase.hpp"
#include "lusan/view/log/ScopeOutputViewer.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMGraphicsView.hpp"
#include "lusan/view/sm/SMGuardPopout.hpp"
#include "lusan/view/sm/SMSectionChrome.hpp"
#include "lusan/view/sm/StateMachine.hpp"

#include "tests/common/KeyScan.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/DateTime.hpp"
#include "areg/logging/LoggingDefs.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <DockManager.h>
#include <DockWidget.h>

#include <QClipboard>
#include <QComboBox>
#include <QDockWidget>
#include <QLineEdit>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSet>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QTabWidget>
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

    //!< Gives the focus to a widget of an undocked panel, presses Ctrl+C and returns the copied text.
    QString copiedByKey(const QWidget& mainWindow, QWidget& widget)
    {
        widget.window()->activateWindow();
        widget.setFocus();
        QApplication::processEvents();
        check((widget.window() != &mainWindow) && widget.hasFocus(), "the undocked panel has the focus");
        QApplication::clipboard()->clear();
        LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
        return QApplication::clipboard()->text();
    }

    void testDiagramClipboard(void)
    {
        std::printf("[diagram] Cut and Copy reach the selected states only from the document\n");
        MdiMainWindow window;
        window.show();
        window.activateWindow();
        check(QMetaObject::invokeMethod(&window, "onFileNewFSM"), "a state machine is created");
        QApplication::processEvents();

        StateMachine* machine{ window.findChild<StateMachine*>() };
        QTabWidget* pages{ machine != nullptr ? machine->findChild<QTabWidget*>() : nullptr };
        if (pages != nullptr)
        {
            // The diagram is the last page.
            pages->setCurrentIndex(pages->count() - 1);
            QApplication::processEvents();
        }

        SMDesign* design{ machine != nullptr ? machine->findChild<SMDesign*>() : nullptr };
        QMenu* editMenu{ nullptr };
        for (QAction* top : window.menuBar()->actions())
            if ((top->menu() != nullptr) && (top->text().remove(QChar('&')) == QStringLiteral("Edit")))
                editMenu = top->menu();
        QTreeView* files{ window.getNaviFileSystem().findChild<QTreeView*>() };
        check((design != nullptr) && design->isVisible() && (editMenu != nullptr) && (files != nullptr), "the window has the diagram, the Edit menu and the workspace tree");
        if ((design == nullptr) || (editMenu == nullptr) || (files == nullptr))
            return;

        QAction* actCut  { findMenuAction(*editMenu, QKeySequence::Cut) };
        QAction* actCopy { findMenuAction(*editMenu, QKeySequence::Copy) };
        QAction* actPaste{ findMenuAction(*editMenu, QKeySequence::Paste) };
        check(actCut && actCopy && actPaste, "Edit has Cut, Copy and Paste");
        if (!actCut || !actCopy || !actPaste)
            return;

        StateMachineModel& model{ machine->getModel() };
        StateMachineData& data{ model.getData() };
        SMCreateStateCommand* create{ new SMCreateStateCommand(data, model.getNotifier(), data.getStates(), QStringLiteral("Ready")
                                                             , SMStateEntry::eStateKind::Normal, QRectF(200, 200, 160, 80), QStringLiteral("add")) };
        model.getUndoStack().push(create);
        const uint32_t state{ create->getStateId() };
        const auto isThere = [&data, state]() { return data.findStateById(state) != nullptr; };
        const auto holdsStates = []() {
                const QMimeData* mime{ QApplication::clipboard()->mimeData() };
                return (mime != nullptr) && mime->hasFormat(QString::fromLatin1(SMClipboard::MIME_TYPE));
            };
        const auto focus = [](QWidget& widget) {
                widget.window()->activateWindow();
                widget.setFocus();
                QApplication::processEvents();
                check(QApplication::focusWidget() == &widget, "the widget has the focus");
            };
        const auto selectState = [&]() {
                if (isThere() == false)
                    model.getUndoStack().undo();

                focus(design->getView());
                model.getSelectionModel().setSelection(QList<uint32_t>{ state });
                QApplication::clipboard()->setText(QStringLiteral("before"));
                QApplication::processEvents();
            };

        selectState();
        LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
        check(holdsStates(), "Ctrl+C in the diagram copies the state");
        LusanTest::typeKey(Qt::Key_X, Qt::ControlModifier);
        check(isThere() == false, "Ctrl+X in the diagram cuts the state");
        model.getUndoStack().undo();
        check(isThere(), "undo brings the state back");

        // The workspace tree keeps its own copy of the file name.
        selectState();
        window.showNaviPanel(NavigationDock::NaviWorkspace);
        files->setCurrentIndex(files->model()->index(0, 0));
        focus(*files);
        LusanTest::typeKey(Qt::Key_X, Qt::ControlModifier);
        actCut->trigger();
        check(isThere(), "Cut with the focus in the workspace tree keeps the state");
        LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
        check(QApplication::clipboard()->text() == files->currentIndex().data().toString(), "Ctrl+C in the workspace tree copies the file name");

        // The zoom box of the diagram.
        selectState();
        QComboBox* zoom{ design->findChild<QComboBox*>(QStringLiteral("smCanvasZoom")) };
        check(zoom != nullptr, "the diagram has the zoom box");
        if (zoom != nullptr)
        {
            const QString text{ zoom->currentText() };
            focus(*zoom);
            zoom->lineEdit()->selectAll();
            actCut->trigger();
            check(isThere() && (QApplication::clipboard()->text() == text), "Edit > Cut in the zoom box cuts its text and keeps the state");
            zoom->setCurrentText(text);
        }

        // A panel of the document works the same when it floats.
        selectState();
        QDockWidget* outline{ design->findChild<QDockWidget*>(QStringLiteral("SMOutlineDock")) };
        QTreeWidget* elements{ outline != nullptr ? outline->findChild<QTreeWidget*>() : nullptr };
        check(elements != nullptr, "the diagram has the outline");
        if (elements != nullptr)
        {
            outline->setFloating(true);
            QApplication::processEvents();
            check(outline->isWindow(), "the outline floats");
            focus(*elements);
            LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
            check(holdsStates(), "Ctrl+C in the floating outline copies the state");
            outline->setFloating(false);
        }

        // The guard editor is a window of its own.
        selectState();
        SMGuardPopout* guard{ new SMGuardPopout(model, 0u, design) };
        guard->show();
        QPushButton* cancel{ guard->findChild<QPushButton*>(QStringLiteral("smGuardPopoutCancel")) };
        check(cancel != nullptr, "the guard editor has a Cancel button");
        if (cancel != nullptr)
        {
            focus(*cancel);
            check(!actCut->isEnabled() && !actCopy->isEnabled(), "a button of the guard editor has nothing to cut or copy");
            LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
            LusanTest::typeKey(Qt::Key_X, Qt::ControlModifier);
            check(isThere() && (holdsStates() == false), "Ctrl+C and Ctrl+X in the guard editor leave the diagram alone");
        }
        guard->close();

        // The menu bar takes the focus while a menu is opened from the keyboard.
        selectState();
        LusanTest::typeKey(Qt::Key_C, Qt::ControlModifier);
        window.menuBar()->setFocus(Qt::MenuBarFocusReason);
        editMenu->popup(window.mapToGlobal(QPoint(0, 0)));
        QApplication::processEvents();
        check(QApplication::focusWidget() == window.menuBar(), "the menu bar has the focus");
        check(actCut->isEnabled() && actCopy->isEnabled() && actPaste->isEnabled(), "the menu opened from the keyboard offers Cut, Copy and Paste");
        actCut->trigger();
        check(isThere() == false, "Cut of the menu opened from the keyboard cuts the state");
        editMenu->close();

        QPlainTextEdit text(&window);
        text.setPlainText(QStringLiteral("alpha"));
        text.show();
        selectState();
        focus(text);
        text.selectAll();
        window.menuBar()->setFocus(Qt::MenuBarFocusReason);
        editMenu->popup(window.mapToGlobal(QPoint(0, 0)));
        QApplication::processEvents();
        actCut->trigger();
        check(text.toPlainText().isEmpty() && isThere(), "Cut of the menu opened from a text field cuts the text and keeps the state");
        editMenu->close();
        text.hide();

        machine->setModified(false);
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

            // The focus is in a panel that is no part of the document.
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

        // An editable combo box and a spin box cut and copy the text of their field.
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

        // Ctrl+C copies from a panel that is undocked into a window of its own.
        ads::CDockManager* docks{ window.findChild<ads::CDockManager*>() };
        ads::CDockWidget* naviDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("NavigationDock")) : nullptr };
        ads::CDockWidget* outDock{ docks != nullptr ? docks->findDockWidget(QStringLiteral("OutputDock")) : nullptr };
        LogViewerBase* logViewer{ qobject_cast<LogViewerBase*>(logChild) };
        check((naviDock != nullptr) && (outDock != nullptr) && (logViewer != nullptr), "the window has both docks and the log");
        if ((naviDock != nullptr) && (outDock != nullptr) && (logViewer != nullptr))
        {
            window.showNaviPanel(NavigationDock::NaviOfflineLogs);
            naviDock->setFloating();
            QTreeView* scopes{ window.getNaviOfflineScopes().findChild<QTreeView*>() };
            check((scopes != nullptr) && LusanTest::waitFor([&]() { return scopes->model() && (scopes->model()->rowCount() >= 1); }), "the scope tree has entries");
            if (scopes != nullptr)
            {
                QModelIndex scope{ scopes->model()->index(0, 0) };
                while (scopes->model()->rowCount(scope) > 0)
                {
                    scopes->expand(scope);
                    scope = scopes->model()->index(0, 0, scope);
                }

                scopes->setCurrentIndex(scope);
                check(copiedByKey(window, *scopes) == QStringLiteral("app_main.first"), "Ctrl+C in the undocked scope tree copies the path of the scope");
            }

            ScopeOutputViewer& analysis{ window.getOutputScopeLogs() };
            window.showOutputPage(analysis);
            outDock->setFloating();
            LoggingModelBase* logs{ logViewer->getLoggingModel() };
            analysis.analyzeAt(logs, logs->index(0, 0), ScopeLogViewerFilter::eDataFilter::FilterProcess);
            QTableView* rows{ analysis.findChild<QTableView*>() };
            check((rows != nullptr) && (rows->model() != nullptr) && (rows->model()->rowCount() >= 1), "Scope Analysis has rows");
            if (rows != nullptr)
            {
                rows->selectRow(0);
                check(copiedByKey(window, *rows).trimmed() == QStringLiteral("hello log"), "Ctrl+C in the undocked Scope Analysis copies the message");
            }

            window.showValidationOutput(0);
            DocValidationPanel* validation{ outDock->findChild<DocValidationPanel*>() };
            check(validation != nullptr, "the output has the validation list");
            if (validation != nullptr)
            {
                QTreeWidget& findings{ *validation->list() };
                QTreeWidgetItem* finding{ new QTreeWidgetItem(&findings, QStringList{ QStringLiteral("Error"), QStringLiteral("sample finding") }) };
                findings.setCurrentItem(finding);
                check(copiedByKey(window, findings) == QStringLiteral("Error | sample finding"), "Ctrl+C in the undocked validation list copies the whole row");
            }
        }

        for (QMdiSubWindow* sub : area->subWindowList())
            if (MdiChild* child = qobject_cast<MdiChild*>(sub->widget()))
                child->setModified(false);
    }

    void testDesignMenu(void)
    {
        std::printf("[design menu] contextual Design commands for Service Interface, Data Types and State Machine\n");
        MdiMainWindow window;
        window.show();
        window.activateWindow();
        QApplication::processEvents();

        QMenu* designMenu{ nullptr };
        for (QAction* top : window.menuBar()->actions())
        {
            if ((top->menu() != nullptr) && (top->text().remove(QChar('&')) == QStringLiteral("Design")))
                designMenu = top->menu();
        }
        QMdiArea* area{ window.findChild<QMdiArea*>() };
        check((designMenu != nullptr) && (area != nullptr), "the main window has Design menu and MDI area");
        if ((designMenu == nullptr) || (area == nullptr))
            return;

        const auto openDesign = [designMenu]() {
            emit designMenu->aboutToShow();
            QApplication::processEvents();
        };

        const auto findEntry = [designMenu](const QString& prefix) -> QAction* {
            for (QAction* act : designMenu->actions())
            {
                if (act->isSeparator() == false)
                {
                    QString text{ act->text() };
                    text.remove(QChar('&'));
                    if (text.startsWith(prefix))
                        return act;
                }
            }
            return nullptr;
        };

        const auto hasUniqueMnemonics = [designMenu]() -> bool {
            QSet<QChar> used;
            for (QAction* act : designMenu->actions())
            {
                if (act->isSeparator())
                    continue;

                const QString text{ act->text() };
                for (int i = 0; i + 1 < text.size(); ++i)
                {
                    if (text.at(i) == QChar('&'))
                    {
                        if (text.at(i + 1) == QChar('&'))
                        {
                            ++i;
                            continue;
                        }
                        const QChar key{ text.at(i + 1).toLower() };
                        if (used.contains(key))
                            return false;
                        used.insert(key);
                        break;
                    }
                }
            }
            return true;
        };

        // Without a document, Design shows disabled State Machine placeholder submenus.
        openDesign();
        check(findEntry(QStringLiteral("Design")) != nullptr, "empty window falls back to State Machine placeholder submenus");

        // Service Interface (.siml): Overview falls back; Data Types & Includes populate contextual list actions.
        check(QMetaObject::invokeMethod(&window, "onFileNewSI"), "Service Interface opens");
        QApplication::processEvents();
        MdiChild* siChild{ area->activeSubWindow() != nullptr ? qobject_cast<MdiChild*>(area->activeSubWindow()->widget()) : nullptr };
        QTabWidget* siTabs{ siChild != nullptr ? siChild->findChild<QTabWidget*>() : nullptr };
        check((siChild != nullptr) && (siTabs != nullptr) && (siTabs->count() >= 6), "Service Interface has its page tabs");
        if ((siChild != nullptr) && (siTabs != nullptr))
        {
            siTabs->setCurrentIndex(0);
            QApplication::processEvents();
            openDesign();
            check(findEntry(QStringLiteral("Design")) != nullptr, "Service Interface Overview falls back to placeholder submenus");

            // Data Types page: Add, Insert Above, Delete, child entries, Move Up/Down; no Refresh Includes.
            siTabs->setCurrentIndex(1);
            QApplication::processEvents();
            openDesign();
            QAction* actAdd{ findEntry(QStringLiteral("Add ")) };
            QAction* actInsert{ findEntry(QStringLiteral("Insert ")) };
            QAction* actDelete{ findEntry(QStringLiteral("Delete ")) };
            QAction* actUp{ findEntry(QStringLiteral("Move Up")) };
            QAction* actDown{ findEntry(QStringLiteral("Move Down")) };
            check((actAdd != nullptr) && (actInsert != nullptr) && (actDelete != nullptr) && (actUp != nullptr) && (actDown != nullptr)
                  , "Service Interface Data Types fills Design with list edit actions");
            check(findEntry(QStringLiteral("Refresh Includes")) == nullptr, "Data Types page does not show Refresh Includes");
            check(hasUniqueMnemonics(), "Service Interface Data Types Design menu has unique mnemonics");
            check(LusanTest::sharedKeys(window).isEmpty(), "contextual Design menu introduces no shared window keys");

            ElementListView* dtList{ siTabs->currentWidget() != nullptr ? siTabs->currentWidget()->findChild<ElementListView*>() : nullptr };
            check(dtList != nullptr, "Data Types page has an ElementListView");
            if ((dtList != nullptr) && (actAdd != nullptr))
            {
                check(LusanTest::overlappingKeys(window, *dtList).isEmpty(), "contextual Design menu introduces no overlapping list keys");
                const int before{ dtList->ctrlTableList()->topLevelItemCount() };
                if (actAdd->menu() != nullptr && (actAdd->menu()->actions().isEmpty() == false))
                    actAdd->menu()->actions().first()->trigger();
                else
                    actAdd->trigger();
                QApplication::processEvents();
                check(dtList->ctrlTableList()->topLevelItemCount() == before + 1, "triggering Design > Add appends a real row in Service Interface");
            }

            // Includes page: includes Add submenu and Refresh Includes.
            siTabs->setCurrentIndex(5);
            QApplication::processEvents();
            openDesign();
            QAction* actIncAdd{ findEntry(QStringLiteral("Add ")) };
            QAction* actRefresh{ findEntry(QStringLiteral("Refresh Includes")) };
            check((actIncAdd != nullptr) && (actIncAdd->menu() != nullptr) && (actIncAdd->menu()->actions().isEmpty() == false)
                  , "Service Interface Includes exposes the Add kinds submenu");
            check(actRefresh != nullptr, "Service Interface Includes exposes Refresh Includes");
            check(hasUniqueMnemonics(), "Service Interface Includes Design menu has unique mnemonics");
        }

        // Data Type Document (.dtml): Data Types & Includes populate contextual list actions.
        check(QMetaObject::invokeMethod(&window, "onFileNewDT"), "Data Type Document opens");
        QApplication::processEvents();
        MdiChild* dtChild{ area->activeSubWindow() != nullptr ? qobject_cast<MdiChild*>(area->activeSubWindow()->widget()) : nullptr };
        QTabWidget* dtTabs{ dtChild != nullptr ? dtChild->findChild<QTabWidget*>() : nullptr };
        check((dtChild != nullptr) && (dtTabs != nullptr) && (dtTabs->count() >= 3), "Data Type Document has its page tabs");
        if ((dtChild != nullptr) && (dtTabs != nullptr))
        {
            dtTabs->setCurrentIndex(1);
            QApplication::processEvents();
            openDesign();
            QAction* actAdd{ findEntry(QStringLiteral("Add ")) };
            check((actAdd != nullptr) && (findEntry(QStringLiteral("Move Up")) != nullptr) && hasUniqueMnemonics()
                  , "Data Type Document Data Types fills Design with list edit actions");
            ElementListView* list{ dtTabs->currentWidget() != nullptr ? dtTabs->currentWidget()->findChild<ElementListView*>() : nullptr };
            check(list != nullptr, "Data Type Document page has an ElementListView");
            if ((list != nullptr) && (actAdd != nullptr))
            {
                const int before{ list->ctrlTableList()->topLevelItemCount() };
                if (actAdd->menu() != nullptr && (actAdd->menu()->actions().isEmpty() == false))
                    actAdd->menu()->actions().first()->trigger();
                else
                    actAdd->trigger();
                QApplication::processEvents();
                check(list->ctrlTableList()->topLevelItemCount() == before + 1, "triggering Design > Add appends a real row in Data Type Document");
            }

            dtTabs->setCurrentIndex(2);
            QApplication::processEvents();
            openDesign();
            check((findEntry(QStringLiteral("Refresh Includes")) != nullptr) && hasUniqueMnemonics()
                  , "Data Type Document Includes exposes Refresh Includes with unique mnemonics");
        }

        // State Machine (.fsml): keeps its categorized Design submenus unchanged.
        check(QMetaObject::invokeMethod(&window, "onFileNewFSM"), "State Machine opens");
        QApplication::processEvents();
        MdiChild* smChild{ area->activeSubWindow() != nullptr ? qobject_cast<MdiChild*>(area->activeSubWindow()->widget()) : nullptr };
        QTabWidget* smTabs{ smChild != nullptr ? smChild->findChild<QTabWidget*>() : nullptr };
        check((smChild != nullptr) && (smTabs != nullptr), "State Machine has its page tabs");
        if ((smChild != nullptr) && (smTabs != nullptr))
        {
            smTabs->setCurrentIndex(smTabs->count() - 1);
            QApplication::processEvents();
            openDesign();
            check((findEntry(QStringLiteral("Design")) != nullptr) && (findEntry(QStringLiteral("Alignment")) != nullptr)
                  , "State Machine keeps its categorized Design submenus");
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
    testDiagramClipboard();
    testDesignMenu();
    testList();
    testSections();

    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
