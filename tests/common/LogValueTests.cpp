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
 *  \file        tests/common/LogValueTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The mark that keeps the values of an element out of the logs.
 *
 *                 1. An absent mark means logged, and only a hidden value is written to the file.
 *                 2. A file states the lowest format version that carries its content.
 *                 3. Each change is one undo step, also the change of the whole list.
 *                 4. Only a row with something to log has a check box in the list.
 *                 5. A click in the list, in the form and in the menu change the document.
 *                 6. A read only document cannot be changed by a click.
 *
 *  Usage: lusan_log_value_tests [picture directory [dark]]
 *
 ************************************************************************/

#include "lusan/app/NEAppThemes.hpp"
#include "lusan/data/common/AttributeEntry.hpp"
#include "lusan/data/common/MethodEntry.hpp"
#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/data/si/ServiceInterfaceData.hpp"
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/si/ServiceInterfaceModel.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/common/AttributeListView.hpp"
#include "lusan/view/common/AttributePage.hpp"
#include "lusan/view/common/LogValueCheck.hpp"
#include "lusan/view/common/MethodListView.hpp"
#include "lusan/view/common/MethodPage.hpp"
#include "lusan/view/sm/SMEvent.hpp"
#include "lusan/view/sm/SMEventList.hpp"
#include "lusan/view/sm/SMMethod.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QStyle>
#include <QStyleOptionViewItem>
#include <QTemporaryDir>
#include <QTreeWidget>

#include <cstdio>

namespace
{
    int gChecks  { 0 };
    int gFailures{ 0 };
    QString gPictures;

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    void pump(void)
    {
        QApplication::processEvents();
        QApplication::processEvents();
    }

    QByteArray readAll(const QString& path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    void writeAll(const QString& path, const QByteArray& content)
    {
        QFile file(path);
        check(file.open(QIODevice::WriteOnly) && (file.write(content) == content.size()), "the file of the test is written");
    }

    void show(QWidget& page)
    {
        page.resize(1100, 640);
        page.show();
        page.activateWindow();
        pump();
    }

    void picture(QWidget& page, const QString& name)
    {
        if (gPictures.isEmpty() == false)
        {
            page.grab().save(gPictures + QLatin1Char('/') + name + QStringLiteral(".png"));
        }
    }

    QTreeWidgetItem* rowOf(const ElementListView& list, const QString& name)
    {
        const QList<QTreeWidgetItem*> rows = list.ctrlTableList()->findItems(name, Qt::MatchExactly | Qt::MatchRecursive, 0);
        return rows.isEmpty() ? nullptr : rows.first();
    }

    //!< The check box of a row: 1 if checked, 0 if not, -1 if the row has none.
    int boxOf(const ElementListView& list, const QString& name)
    {
        const QTreeWidgetItem* row = rowOf(list, name);
        const QVariant state = (row != nullptr) ? row->data(list.logValueColumn(), Qt::CheckStateRole) : QVariant();
        return state.isValid() ? (state.toInt() == Qt::Checked ? 1 : 0) : -1;
    }

    //!< Clicks the place of the check box of a row the way the mouse does.
    void clickBox(ElementListView& list, const QString& name)
    {
        QTreeWidget* table = list.ctrlTableList();
        QTreeWidgetItem* row = rowOf(list, name);
        check(row != nullptr, "the list shows the row to click");
        if (row == nullptr)
            return;

        table->scrollToItem(row);
        QStyleOptionViewItem option;
        option.initFrom(table);
        option.widget = table;
        option.features = QStyleOptionViewItem::HasCheckIndicator;
        option.rect = table->visualRect(table->indexFromItem(row, list.logValueColumn()));
        const QPointF pos = table->style()->subElementRect(QStyle::SE_ItemViewItemCheckIndicator, &option, table).center();
        const QPointF global = table->viewport()->mapToGlobal(pos);
        QMouseEvent press(QEvent::MouseButtonPress, pos, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(table->viewport(), &press);
        QMouseEvent release(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(table->viewport(), &release);
        pump();
    }

    //!< Selects a row and picks the entry of its menu.
    void pickEntry(ElementListView& list, const QString& row, const QString& entry)
    {
        list.ctrlTableList()->setCurrentItem(rowOf(list, row));
        pump();
        QMenu menu;
        list.buildContextMenu(menu);
        for (QAction* action : menu.actions())
        {
            if (action->text() == entry)
            {
                check(action->isEnabled(), "the entry of the menu can be picked");
                action->trigger();
                pump();
                return;
            }
        }

        check(false, "the menu has the entry");
    }

    const QByteArray ServiceSource
    {
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<ServiceInterface FormatVersion=\"1.1.0\">\n"
        "    <Overview ID=\"1\" Name=\"Pump\" Version=\"1.0.0\" Category=\"Public\"/>\n"
        "    <AttributeList>\n"
        "        <Attribute ID=\"2\" Name=\"level\" DataType=\"uint32\" Notify=\"OnChange\"/>\n"
        "    </AttributeList>\n"
        "    <MethodList>\n"
        "        <Method ID=\"3\" Name=\"login\" MethodType=\"Request\">\n"
        "            <ParamList><Parameter ID=\"4\" Name=\"password\" DataType=\"String\"/></ParamList>\n"
        "        </Method>\n"
        "    </MethodList>\n"
        "</ServiceInterface>\n"
    };

    const QByteArray MachineSource
    {
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<StateMachine FormatVersion=\"1.1.0\">\n"
        "    <Overview ID=\"1\" Name=\"Pump\" Version=\"1.0.0\"/>\n"
        "    <AttributeList>\n"
        "        <Attribute ID=\"2\" Name=\"level\" DataType=\"uint32\" Value=\"0\"/>\n"
        "    </AttributeList>\n"
        "    <EventList>\n"
        "        <Event ID=\"3\" Name=\"Full\"><ParamList><Parameter ID=\"4\" Name=\"volume\" DataType=\"uint32\"/></ParamList></Event>\n"
        "    </EventList>\n"
        "    <MethodList>\n"
        "        <Method ID=\"5\" Name=\"start\" MethodType=\"Trigger\"><ParamList><Parameter ID=\"6\" Name=\"speed\" DataType=\"uint32\"/></ParamList></Method>\n"
        "        <Method ID=\"7\" Name=\"open\" MethodType=\"Action\"><ParamList><Parameter ID=\"8\" Name=\"valve\" DataType=\"uint32\"/></ParamList></Method>\n"
        "    </MethodList>\n"
        "</StateMachine>\n"
    };

    QByteArray withMark(const QByteArray& source, const QByteArray& element, const QByteArray& value)
    {
        QByteArray result = source;
        result.replace("Name=\"" + element + "\"", "Name=\"" + element + "\" LogValue=\"" + value + "\"");
        return result;
    }

    void testServiceFile(const QString& dir)
    {
        std::printf("--- service interface file\n");
        const QString in = dir + QStringLiteral("/in.siml");
        const QString out = dir + QStringLiteral("/out.siml");
        const QString again = dir + QStringLiteral("/again.siml");

        writeAll(in, ServiceSource);
        ServiceInterfaceData plain(in);
        check(plain.openSucceeded(), "a file without the mark opens");
        check(plain.getMethodData().findMethod(QStringLiteral("login"))->getLogValue(), "an absent mark means logged");
        check(plain.getAttributeData().findElement(QStringLiteral("level"))->getLogValue(), "an absent mark of an attribute means logged");
        check(plain.writeToFile(out), "the file is saved");
        const QByteArray unmarked = readAll(out);
        check(unmarked.contains("LogValue") == false, "logged values are not mentioned in the file");
        check(unmarked.contains("FormatVersion=\"1.1.0\""), "a file without the mark keeps the version 1.1.0");

        for (const char* element : { "login", "level" })
        {
            QByteArray source = withMark(ServiceSource, element, "false");
            source.replace("FormatVersion=\"1.1.0\"", "FormatVersion=\"1.2.0\"");
            writeAll(in, source);
            ServiceInterfaceData marked(in);
            check(marked.openSucceeded(), "a file with the mark opens");
            check(marked.writeToFile(out), "the file with the mark is saved");
            const QByteArray written = readAll(out);
            check(written.count("LogValue=\"false\"") == 1, "the mark is written once");
            check(written.contains("FormatVersion=\"1.2.0\""), "the mark needs the version 1.2.0");
            ServiceInterfaceData reread(out);
            check(reread.writeToFile(again) && (readAll(again) == written), "the second save changes nothing");
        }

        writeAll(in, withMark(ServiceSource, "login", "true"));
        ServiceInterfaceData spelled(in);
        check(spelled.writeToFile(out) && (readAll(out) == unmarked), "a mark that says true is not kept");

        writeAll(in, withMark(ServiceSource, "login", "0"));
        ServiceInterfaceData zero(in);
        check(zero.getMethodData().findMethod(QStringLiteral("login"))->getLogValue() == false, "the number 0 means not logged");
    }

    void testMachineFile(const QString& dir)
    {
        std::printf("--- state machine file\n");
        const QString in = dir + QStringLiteral("/in.fsml");
        const QString out = dir + QStringLiteral("/out.fsml");
        const QString again = dir + QStringLiteral("/again.fsml");

        writeAll(in, MachineSource);
        StateMachineData plain;
        check(plain.readFromFile(in) && plain.writeToFile(out), "a file without the mark is read and saved");
        const QByteArray unmarked = readAll(out);
        check((unmarked.contains("LogValue") == false) && unmarked.contains("FormatVersion=\"1.1.0\""), "a file without the mark keeps the version 1.1.0");

        for (const char* element : { "level", "Full", "start" })
        {
            QByteArray source = withMark(MachineSource, element, "false");
            source.replace("FormatVersion=\"1.1.0\"", "FormatVersion=\"1.3.0\"");
            writeAll(in, source);
            StateMachineData marked;
            check(marked.readFromFile(in) && marked.writeToFile(out), "a file with the mark is read and saved");
            const QByteArray written = readAll(out);
            check(written.count("LogValue=\"false\"") == 1, "the mark is written once");
            check(written.contains("FormatVersion=\"1.3.0\""), "the mark needs the version 1.3.0");
            StateMachineData reread;
            check(reread.readFromFile(out) && reread.writeToFile(again) && (readAll(again) == written), "the second save changes nothing");
        }

        writeAll(in, withMark(MachineSource, "open", "false"));
        StateMachineData action;
        check(action.readFromFile(in) && action.writeToFile(out) && (readAll(out) == unmarked), "an action has no values to log and no mark");
    }

    void testServicePages(void)
    {
        std::printf("--- service interface pages\n");
        ServiceInterfaceModel model;
        MethodModel& methods = model.getMethodsModel();
        MethodEntry* login = methods.createMethod(QStringLiteral("login"), 0);
        methods.createParam(login, QStringLiteral("password"));
        MethodEntry* accepted = methods.createMethod(QStringLiteral("accepted"), 1);
        methods.createParam(accepted, QStringLiteral("name"));
        methods.createMethod(QStringLiteral("logout"), 0);
        model.getAttributeModel().createAttribute(QStringLiteral("level"));
        model.getAttributeModel().createAttribute(QStringLiteral("owner"));

        MethodPage page(methods, MethodPageConfig{ QStringLiteral("Methods"), QStringLiteral("Methods:"), false });
        show(page);
        ElementListView& list = *page.getList();
        DocUndoStack& stack = model.getUndoStack();
        check(list.ctrlTableList()->headerItem()->text(MethodListView::ColReply) == QStringLiteral("Reply:"), "the reply column keeps its place");
        check(boxOf(list, QStringLiteral("login")) == 1, "a method with parameters has a checked box");
        check(boxOf(list, QStringLiteral("logout")) == -1, "a method without parameters has no box");
        check(boxOf(list, QStringLiteral("password")) == -1, "a parameter has no box");

        int steps = stack.count();
        clickBox(list, QStringLiteral("login"));
        check(login->getLogValue() == false, "a click hides the values");
        check(boxOf(list, QStringLiteral("login")) == 0, "the box is not checked");
        check(stack.count() == steps + 1, "a click is one undo step");
        LogValueCheck* form = page.findChild<LogValueCheck*>();
        list.ctrlTableList()->setCurrentItem(rowOf(list, QStringLiteral("login")));
        pump();
        check((form != nullptr) && form->isEnabled() && (form->isChecked() == false), "the form shows the hidden values");
        picture(page, QStringLiteral("log-value-service-methods"));
        if (form != nullptr)
        {
            const QString hidden = form->ctrlHint()->text();
            form->click();
            pump();
            check(login->getLogValue() && (boxOf(list, QStringLiteral("login")) == 1), "a click in the form logs the values again");
            check(form->ctrlHint()->text() != hidden, "the text of the form follows the state");
            list.ctrlTableList()->setCurrentItem(rowOf(list, QStringLiteral("logout")));
            pump();
            check(form->isEnabled() == false, "without parameters the form has nothing to change");
        }

        steps = stack.count();
        pickEntry(list, QStringLiteral("logout"), QStringLiteral("Log Values of None"));
        check((login->getLogValue() == false) && (accepted->getLogValue() == false), "the menu hides the values of all methods");
        check(stack.count() == steps + 1, "the change of all methods is one undo step");
        stack.undo();
        pump();
        check(login->getLogValue() && accepted->getLogValue() && (boxOf(list, QStringLiteral("accepted")) == 1), "one undo restores all methods");
        stack.redo();
        pump();
        pickEntry(list, QStringLiteral("logout"), QStringLiteral("Log Values of All"));
        check(login->getLogValue() && accepted->getLogValue(), "the menu logs the values of all methods");
        pickEntry(list, QStringLiteral("password"), QStringLiteral("Log Values"));
        check((login->getLogValue() == false) && accepted->getLogValue(), "on a parameter the menu changes its method");

        AttributePage attributes(model.getAttributeModel(), QStringLiteral("Attributes"));
        show(attributes);
        ElementListView& rows = *attributes.getList();
        clickBox(rows, QStringLiteral("owner"));
        const AttributeModel& data = model.getAttributeModel();
        check((data.findAttribute(QStringLiteral("owner"))->getLogValue() == false) && data.findAttribute(QStringLiteral("level"))->getLogValue(), "a click hides the value of one attribute");
        check((boxOf(rows, QStringLiteral("owner")) == 0) && (boxOf(rows, QStringLiteral("level")) == 1), "the boxes show it");
        picture(attributes, QStringLiteral("log-value-service-attributes"));
        stack.undo();
        pump();
        check(boxOf(rows, QStringLiteral("owner")) == 1, "undo shows the box checked again");
    }

    void testMachinePages(void)
    {
        std::printf("--- state machine pages\n");
        StateMachineModel model;
        MethodModel& methods = model.getMethodModel();
        for (int kind = 0; kind < 3; ++kind)
        {
            MethodEntry* method = methods.createMethod(QStringLiteral("method%1").arg(kind), kind);
            methods.createParam(method, QStringLiteral("value"));
        }

        SMMethod page(methods, model);
        show(page);
        ElementListView& list = *page.getList();
        check((boxOf(list, QStringLiteral("method0")) == 1) && (boxOf(list, QStringLiteral("method1")) == -1) && (boxOf(list, QStringLiteral("method2")) == -1)
             , "only a trigger has a box");
        const LogValueCheck* form = page.findChild<LogValueCheck*>();
        list.ctrlTableList()->setCurrentItem(rowOf(list, QStringLiteral("method0")));
        pump();
        check((form != nullptr) && form->isVisible(), "the form of a trigger has the row");
        list.ctrlTableList()->setCurrentItem(rowOf(list, QStringLiteral("method1")));
        pump();
        check((form != nullptr) && (form->isVisible() == false) && (form->ctrlHint()->isVisible() == false), "the form of an action does not have it");
        picture(page, QStringLiteral("log-value-machine-methods"));

        SMEventEntry* full = model.getEventModel().createEvent(QStringLiteral("Full"));
        model.getEventModel().createParam(full, QStringLiteral("volume"));
        model.getEventModel().createEvent(QStringLiteral("Empty"));
        model.getTimerModel().createTimer(QStringLiteral("Tick"));
        SMEvent events(model.getEventModel(), model.getTimerModel());
        show(events);
        ElementListView& rows = *events.getList();
        check((boxOf(rows, QStringLiteral("Empty")) == -1) && (boxOf(rows, QStringLiteral("Tick")) == -1), "an event without parameters and a timer have no box");
        clickBox(rows, QStringLiteral("Full"));
        check((full->getLogValue() == false) && (boxOf(rows, QStringLiteral("Full")) == 0), "a click hides the values of the event");
        picture(events, QStringLiteral("log-value-machine-events"));

        // The document is only shown from now on.
        model.setReadOnly(true, QStringLiteral("Other"));
        const int steps = model.getUndoStack().count();
        clickBox(rows, QStringLiteral("Full"));
        check((full->getLogValue() == false) && (boxOf(rows, QStringLiteral("Full")) == 0), "a read only document keeps its box in the list");
        check(model.getUndoStack().count() == steps, "a read only document gets no undo step");
        LogValueCheck* eventForm = events.findChild<LogValueCheck*>();
        rows.ctrlTableList()->setCurrentItem(rowOf(rows, QStringLiteral("Full")));
        pump();
        if (eventForm != nullptr)
        {
            eventForm->click();
            pump();
            check((full->getLogValue() == false) && (eventForm->isChecked() == false), "a read only document keeps its box in the form");
        }
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QApplication app(argc, argv);
    if (argc > 1)
    {
        gPictures = QString::fromLocal8Bit(argv[1]);
        QDir().mkpath(gPictures);
        NEAppThemes::applyTheme((argc > 2) ? OptionsManager::eAppTheme::ModernDark : OptionsManager::eAppTheme::ModernLight);
    }

    QTemporaryDir dir;
    testServiceFile(dir.path());
    testMachineFile(dir.path());
    testServicePages();
    testMachinePages();

    std::printf("Done: %d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
