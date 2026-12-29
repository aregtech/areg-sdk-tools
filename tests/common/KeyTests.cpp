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
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviOfflineLogsScopes.hpp"
#include "lusan/view/sm/SMSectionChrome.hpp"

#include "tests/common/KeyScan.hpp"
#include "tests/common/UiTestEnv.hpp"

#include <QLineEdit>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <cstdio>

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
    testList();
    testSections();

    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
