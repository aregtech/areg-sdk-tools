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
 *  \file        tests/common/ListSortTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Sorting the lists of the editor pages by a click on the first header.
 *
 *                 1. The clicks go from the document order to A to Z, to Z to A and back.
 *                 2. Sorting leaves the document and the undo history alone.
 *                 3. Fields and parameters keep their order, headings keep their place.
 *                 4. The selection, the open rows and the text being typed are kept.
 *                 5. A sorted row cannot be moved, and after a delete the next shown row is selected.
 *                 6. Ctrl+Shift+Y inserts a child row only while the list has the focus.
 *
 *  Usage: lusan_list_sort_tests [picture directory]
 *
 ************************************************************************/

#include "lusan/data/common/AttributeEntry.hpp"
#include "lusan/data/common/ConstantEntry.hpp"
#include "lusan/data/common/DataTypeCustom.hpp"
#include "lusan/data/common/IncludeEntry.hpp"
#include "lusan/data/common/MethodEntry.hpp"
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/SMTimerData.hpp"
#include "lusan/model/si/ServiceInterfaceModel.hpp"
#include "lusan/model/sm/SMIncludeModel.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/common/AttributeListView.hpp"
#include "lusan/view/common/ConstantDetailsView.hpp"
#include "lusan/view/common/ConstantListView.hpp"
#include "lusan/view/common/DataTypeListView.hpp"
#include "lusan/view/common/DataTypePage.hpp"
#include "lusan/view/common/IncludeListView.hpp"
#include "lusan/view/common/MethodListView.hpp"
#include "lusan/view/sm/SMAttribute.hpp"
#include "lusan/view/sm/SMConstant.hpp"
#include "lusan/view/sm/SMEvent.hpp"
#include "lusan/view/sm/SMEventList.hpp"
#include "lusan/view/sm/SMInclude.hpp"
#include "lusan/view/sm/SMMethod.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPixmap>
#include <QPlainTextEdit>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTreeWidget>

#include <cstdio>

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

    void checkEqual(const QStringList& actual, const QStringList& expected, const QString& what)
    {
        check(actual == expected, what);
        if (actual != expected)
        {
            std::printf("         shown:    %s\n", qPrintable(actual.join(QStringLiteral(", "))));
            std::printf("         expected: %s\n", qPrintable(expected.join(QStringLiteral(", "))));
        }
    }

    using eOrder = ElementListView::eRowOrder;

    QString gPictures;

    void pump(void)
    {
        QApplication::processEvents();
        QApplication::processEvents();
    }

    //!< Clicks the header of a column the way the mouse does.
    void clickHeader(ElementListView& list, int column = 0)
    {
        QHeaderView* header = list.ctrlTableList()->header();
        const QPointF pos(header->sectionViewportPosition(column) + 12, header->height() / 2);
        const QPointF global = header->viewport()->mapToGlobal(pos);
        QMouseEvent press(QEvent::MouseButtonPress, pos, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
        QApplication::sendEvent(header->viewport(), &press);
        QMouseEvent release(QEvent::MouseButtonRelease, pos, global, Qt::LeftButton, Qt::NoButton, Qt::NoModifier);
        QApplication::sendEvent(header->viewport(), &release);
        pump();
    }

    //!< The names of the rows under a parent, or of the top level rows.
    QStringList names(const ElementListView& list, const QTreeWidgetItem* parent = nullptr)
    {
        const QTreeWidgetItem* rows = (parent != nullptr) ? parent : list.ctrlTableList()->invisibleRootItem();
        QStringList result;
        for (int i = 0; i < rows->childCount(); ++i)
        {
            result.append(rows->child(i)->text(0));
        }

        return result;
    }

    QTreeWidgetItem* rowOf(const ElementListView& list, const QString& name, const QTreeWidgetItem* parent = nullptr)
    {
        const QTreeWidgetItem* rows = (parent != nullptr) ? parent : list.ctrlTableList()->invisibleRootItem();
        for (int i = 0; i < rows->childCount(); ++i)
        {
            if (rows->child(i)->text(0) == name)
                return rows->child(i);
        }

        return nullptr;
    }

    void select(ElementListView& list, const QString& name, const QTreeWidgetItem* parent = nullptr)
    {
        QTreeWidgetItem* row = rowOf(list, name, parent);
        check(row != nullptr, QStringLiteral("the list shows '%1'").arg(name));
        list.ctrlTableList()->setCurrentItem(row);
        pump();
    }

    void removeSelected(ElementListView& list)
    {
        list.ctrlButtonRemove()->click();
        pump();
    }

    QString currentName(const ElementListView& list)
    {
        const QTreeWidgetItem* row = list.ctrlTableList()->currentItem();
        return (row != nullptr) ? row->text(0) : QString();
    }

    void show(QWidget& page)
    {
        page.resize(1000, 600);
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

    //!< The names are added in this order. Digits compare as numbers and the case does not matter.
    const QStringList Added     { "Zeta" , "item10", "Alpha", "Item2" , "beta"  };
    const QStringList Ascending { "Alpha", "beta"  , "Item2", "item10", "Zeta"  };
    const QStringList Descending{ "Zeta" , "item10", "Item2", "beta"  , "Alpha" };

    //!< Walks one list through the three orders by clicks on the header.
    void walkOrders(const char* what, ElementListView& list, const QTreeWidgetItem* parent = nullptr)
    {
        std::printf("--- %s\n", what);
        QHeaderView* header = list.ctrlTableList()->header();
        checkEqual(names(list, parent), Added, QStringLiteral("the list starts in the order of the document"));
        check(header->isSortIndicatorShown() == false, QStringLiteral("the document order shows no sort arrow"));

        clickHeader(list);
        checkEqual(names(list, parent), Ascending, QStringLiteral("the first click sorts A to Z"));
        check(header->isSortIndicatorShown() && (header->sortIndicatorSection() == 0) && (header->sortIndicatorOrder() == Qt::AscendingOrder)
             , QStringLiteral("the arrow shows A to Z"));

        clickHeader(list);
        checkEqual(names(list, parent), Descending, QStringLiteral("the second click sorts Z to A"));
        check(header->isSortIndicatorShown() && (header->sortIndicatorOrder() == Qt::DescendingOrder), QStringLiteral("the arrow shows Z to A"));

        clickHeader(list);
        checkEqual(names(list, parent), Added, QStringLiteral("the third click returns to the order of the document"));
        check(header->isSortIndicatorShown() == false, QStringLiteral("the arrow is gone"));

        clickHeader(list, 1);
        checkEqual(names(list, parent), Added, QStringLiteral("a click on another header changes nothing"));
    }

    QStringList constantNames(StateMachineModel& model)
    {
        QStringList result;
        for (const ConstantEntry& entry : model.getConstantModel().getConstants())
        {
            result.append(entry.getName());
        }

        return result;
    }

    void addConstants(StateMachineModel& model)
    {
        for (const QString& name : Added)
        {
            model.getConstantModel().createConstant(name);
        }
    }

    void testConstants(void)
    {
        StateMachineModel model;
        addConstants(model);
        SMConstant page(model.getConstantModel(), model);
        show(page);
        ElementListView& list = *page.getList();
        const int steps = model.getUndoStack().count();
        walkOrders("constants", list);

        clickHeader(list);
        checkEqual(constantNames(model), Added, QStringLiteral("sorting leaves the document alone"));
        check(model.getUndoStack().count() == steps, QStringLiteral("sorting adds no undo step"));

        std::printf("--- the move buttons\n");
        select(list, QStringLiteral("Item2"));
        check((list.ctrlButtonMoveUp()->isEnabled() == false) && (list.ctrlButtonMoveDown()->isEnabled() == false)
             , QStringLiteral("a sorted row cannot be moved"));
        const QString sortedTip = list.ctrlButtonMoveUp()->toolTip();
        clickHeader(list);
        clickHeader(list);
        check(list.rowOrder() == eOrder::Document, QStringLiteral("the list is back in the order of the document"));
        check(currentName(list) == QStringLiteral("Item2"), QStringLiteral("the selection is kept"));
        check(list.ctrlButtonMoveUp()->isEnabled() && list.ctrlButtonMoveDown()->isEnabled(), QStringLiteral("the row can be moved again"));
        check(list.ctrlButtonMoveUp()->toolTip() != sortedTip, QStringLiteral("the tooltip says why a sorted row cannot be moved"));

        std::printf("--- a delete selects the next row shown\n");
        clickHeader(list);
        select(list, QStringLiteral("beta"));
        removeSelected(list);
        check(currentName(list) == QStringLiteral("Item2"), QStringLiteral("the row below is selected"));
        select(list, QStringLiteral("Zeta"));
        removeSelected(list);
        check(currentName(list) == QStringLiteral("item10"), QStringLiteral("the row above is selected when the last one is deleted"));
        model.getUndoStack().undo();
        model.getUndoStack().undo();
        pump();
        checkEqual(names(list), Ascending, QStringLiteral("the rows put back by undo stand at their sorted place"));
        checkEqual(constantNames(model), Added, QStringLiteral("undo restored the order of the document"));

        std::printf("--- a name changed while the list is sorted\n");
        select(list, QStringLiteral("Alpha"));
        model.getConstantModel().renameConstant(model.getConstantModel().findConstant(QStringLiteral("Alpha"))->getId(), QStringLiteral("Omega"));
        pump();
        checkEqual(names(list), QStringList{ "beta", "Item2", "item10", "Omega", "Zeta" }, QStringLiteral("the row moves to its new place"));
        check(currentName(list) == QStringLiteral("Omega"), QStringLiteral("and stays selected"));
        model.getUndoStack().undo();
        pump();

        std::printf("--- a description that is still typed\n");
        ConstantDetailsView* details = page.findChild<ConstantDetailsView*>();
        select(list, QStringLiteral("Item2"));
        details->ctrlDescription()->setFocus();
        details->ctrlDescription()->setPlainText(QStringLiteral("not handed over yet"));
        clickHeader(list);
        check(details->ctrlDescription()->toPlainText() == QStringLiteral("not handed over yet"), QStringLiteral("sorting keeps the text in the form"));
        check(currentName(list) == QStringLiteral("Item2"), QStringLiteral("and the row it belongs to"));
        picture(page, QStringLiteral("sort-constants"));
    }

    void testCellEditedWhileSorting(void)
    {
        std::printf("--- a cell that is still edited when the header is clicked\n");
        StateMachineModel model;
        addConstants(model);
        SMConstant page(model.getConstantModel(), model);
        show(page);
        ElementListView& list = *page.getList();
        QTreeWidget* table = list.ctrlTableList();
        select(list, QStringLiteral("Zeta"));
        table->edit(table->indexFromItem(table->currentItem(), 0));
        pump();
        QLineEdit* editor = table->viewport()->findChild<QLineEdit*>();
        check(editor != nullptr, QStringLiteral("the name cell opens for editing"));
        if (editor == nullptr)
            return;

        editor->setFocus();
        editor->selectAll();
        QKeyEvent key(QEvent::KeyPress, Qt::Key_C, Qt::NoModifier, QStringLiteral("Cee"));
        QApplication::sendEvent(editor, &key);
        clickHeader(list);
        check(LusanTest::waitFor([&]() { return list.rowOrder() == eOrder::Ascending; }), QStringLiteral("the list is sorted"));
        checkEqual(constantNames(model), QStringList{ "Cee", "item10", "Alpha", "Item2", "beta" }
                  , QStringLiteral("the text goes to the row that was edited and to no other"));
        checkEqual(names(list), QStringList{ "Alpha", "beta", "Cee", "Item2", "item10" }, QStringLiteral("the new name is sorted in"));
    }

    //!< Picks an entry of the sort menu of a row.
    void chooseOrder(ElementListView& list, const QString& text)
    {
        QMenu menu;
        list.buildContextMenu(menu);
        QAction* entry = nullptr;
        for (const QMenu* sub : menu.findChildren<QMenu*>())
        {
            for (QAction* action : sub->actions())
            {
                entry = (action->text() == text) ? action : entry;
            }
        }

        check(entry != nullptr, QStringLiteral("the menu offers '%1'").arg(text));
        if (entry != nullptr)
        {
            entry->trigger();
            pump();
        }
    }

    void testDataTypes(void)
    {
        StateMachineModel model;
        DataTypeModel& types = model.getDataTypeModel();
        for (const QString& name : Added)
        {
            types.createDataType(name, DataTypeBase::eCategory::Structure);
        }

        DataTypeCustom* last = types.getCustomDataTypes().last();
        for (const char* field : { "second", "first", "third" })
        {
            types.createField(last, QString::fromLatin1(field));
        }

        DataTypePage page(types, QStringLiteral("Data Types"));
        show(page);
        ElementListView& list = *page.getList();
        walkOrders("data types", list);

        const QString beta = QStringLiteral("beta");
        const QStringList fields = names(list, rowOf(list, beta));
        check(fields.size() >= 3, QStringLiteral("the type shows its fields"));
        rowOf(list, beta)->setExpanded(true);
        select(list, fields.at(1), rowOf(list, beta));
        clickHeader(list);
        checkEqual(names(list, rowOf(list, beta)), fields, QStringLiteral("the fields keep their order"));
        check(rowOf(list, beta)->isExpanded(), QStringLiteral("the open type stays open"));
        check(rowOf(list, QStringLiteral("Alpha"))->isExpanded() == false, QStringLiteral("the closed type stays closed"));
        check(currentName(list) == fields.at(1), QStringLiteral("the selected field stays selected"));
        check(list.ctrlButtonMoveUp()->isEnabled() && list.ctrlButtonMoveDown()->isEnabled(), QStringLiteral("a field can be moved while the types are sorted"));
        list.ctrlButtonMoveUp()->click();
        pump();
        QStringList moved{ fields };
        moved.swapItemsAt(0, 1);
        checkEqual(names(list, rowOf(list, beta)), moved, QStringLiteral("the field moves"));
        checkEqual(names(list), Ascending, QStringLiteral("the types stay sorted"));
        picture(page, QStringLiteral("sort-data-types"));

        std::printf("--- the order chosen in the row menu\n");
        chooseOrder(list, QStringLiteral("Z to A"));
        checkEqual(names(list), Descending, QStringLiteral("the menu sorts Z to A"));
        chooseOrder(list, QStringLiteral("Document Order"));
        checkEqual(names(list), Added, QStringLiteral("the menu returns to the order of the document"));
    }

    void testInsertChildKey(void)
    {
        std::printf("--- Ctrl+Shift+Y inserts a child row while the list has the focus\n");
        StateMachineModel model;
        DataTypeModel& types = model.getDataTypeModel();
        types.createField(types.createDataType(QStringLiteral("Point"), DataTypeBase::eCategory::Structure), QStringLiteral("x"));
        DataTypePage page(types, QStringLiteral("Data Types"));
        show(page);
        page.activateWindow();
        ElementListView& list = *page.getList();
        const auto fields = [&list]() { return names(list, rowOf(list, QStringLiteral("Point"))); };
        const auto press = [](QWidget* target, Qt::Key key)
        {
            // An accepted override keeps the key away from every shortcut of the window.
            QKeyEvent ask(QEvent::ShortcutOverride, key, Qt::ControlModifier | Qt::ShiftModifier);
            ask.ignore();
            QApplication::sendEvent(target, &ask);
            QKeyEvent down(QEvent::KeyPress, key, Qt::ControlModifier | Qt::ShiftModifier);
            QApplication::sendEvent(target, &down);
            pump();
            return ask.isAccepted();
        };

        select(list, QStringLiteral("x"), rowOf(list, QStringLiteral("Point")));
        list.ctrlTableList()->setFocus();
        check(list.ctrlTableList()->hasFocus(), QStringLiteral("the list has the focus"));
        check(press(list.ctrlTableList(), Qt::Key_T) == false, QStringLiteral("Ctrl+Shift+T is left to the window"));
        check(fields() == QStringList{ QStringLiteral("x") }, QStringLiteral("Ctrl+Shift+T inserts nothing"));
        check(press(list.ctrlTableList(), Qt::Key_Y), QStringLiteral("the list takes Ctrl+Shift+Y"));
        check((fields().size() == 2) && (fields().last() == QStringLiteral("x")), QStringLiteral("one field is inserted above the selected one"));

        QLineEdit other(&page);
        other.show();
        other.setFocus();
        check(press(&other, Qt::Key_Y) == false, QStringLiteral("the key is left to the window while a text field has the focus"));
        check(fields().size() == 2, QStringLiteral("a text field inserts nothing"));
    }

    void testImportedTypes(void)
    {
        std::printf("--- the types of an included document\n");
        QTemporaryDir dir;
        const auto write = [&dir](const QString& name, const char* text)
        {
            QFile file(dir.filePath(name));
            return file.open(QIODevice::WriteOnly) && (file.write(text) > 0);
        };

        const bool written = write(QStringLiteral("Any.dtml"),
                                   "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                   "<DataTypeDocument FormatVersion=\"1.0.0\">\n"
                                   "    <Overview ID=\"50\" Name=\"Any\" Version=\"1.0.0\"/>\n"
                                   "    <DataTypeList>\n"
                                   "        <DataType ID=\"51\" Name=\"Unit\" Type=\"Structure\"/>\n"
                                   "    </DataTypeList>\n"
                                   "</DataTypeDocument>\n")
                          && write(QStringLiteral("Host.siml"),
                                   "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                                   "<ServiceInterface FormatVersion=\"1.1.0\">\n"
                                   "    <Overview ID=\"1\" Name=\"Host\" Version=\"1.0.0\" Category=\"Public\"/>\n"
                                   "    <DataTypeList>\n"
                                   "        <DataType ID=\"5\" Name=\"Zeta\" Type=\"Structure\"/>\n"
                                   "        <DataType ID=\"6\" Name=\"Beta\" Type=\"Structure\"/>\n"
                                   "    </DataTypeList>\n"
                                   "    <IncludeList>\n"
                                   "        <Location ID=\"20\" Name=\"./Any.dtml\"/>\n"
                                   "    </IncludeList>\n"
                                   "</ServiceInterface>\n");
        check(written, QStringLiteral("the documents are written"));

        ServiceInterfaceModel model(dir.filePath(QStringLiteral("Host.siml")));
        DataTypePage page(model.getDataTypeModel(), QStringLiteral("Data Types"));
        show(page);
        ElementListView& list = *page.getList();
        checkEqual(names(list), QStringList{ "Zeta", "Beta", "Any" }, QStringLiteral("the included document stands below the own types"));
        clickHeader(list);
        checkEqual(names(list), QStringList{ "Beta", "Zeta", "Any" }, QStringLiteral("and stays below them A to Z"));
        clickHeader(list);
        checkEqual(names(list), QStringList{ "Zeta", "Beta", "Any" }, QStringLiteral("and Z to A"));

        select(list, QStringLiteral("Beta"));
        removeSelected(list);
        check(currentName(list) == QStringLiteral("Zeta"), QStringLiteral("after a delete an own type is selected, not the included document"));
    }

    void testMethodsAndAttributes(void)
    {
        StateMachineModel model;
        for (const QString& name : Added)
        {
            model.getMethodModel().createMethod(name, 0);
            model.getAttributeModel().createAttribute(name);
        }

        SMMethod methods(model.getMethodModel(), model);
        SMAttribute attributes(model.getAttributeModel(), model);
        const auto exercise = [](const char* what, QWidget& page, ElementListView& list)
        {
            show(page);
            walkOrders(what, list);
            clickHeader(list);
            select(list, QStringLiteral("beta"));
            removeSelected(list);
            check(currentName(list) == QStringLiteral("Item2"), QStringLiteral("after a delete the row below is selected"));
        };

        exercise("methods"   , methods   , *methods.getList());
        exercise("attributes", attributes, *attributes.getList());
    }

    void testEvents(void)
    {
        StateMachineModel model;
        for (const QString& name : Added)
        {
            model.getEventModel().createEvent(name);
            model.getTimerModel().createTimer(QStringLiteral("T") + name);
        }

        SMEvent page(model.getEventModel(), model.getTimerModel());
        show(page);
        SMEventList& list = *page.getList();
        walkOrders("events and timers", list, list.ctrlGroupEvents());

        const QStringList headings = names(list);
        clickHeader(list);
        checkEqual(names(list), headings, QStringLiteral("the headings keep their place"));
        check(list.ctrlGroupEvents()->isExpanded() && list.ctrlGroupTimers()->isExpanded(), QStringLiteral("the headings stay open"));
        checkEqual(names(list, list.ctrlGroupTimers()), QStringList{ "TAlpha", "Tbeta", "TItem2", "Titem10", "TZeta" }, QStringLiteral("the timers are sorted too"));
        select(list, QStringLiteral("Tbeta"), list.ctrlGroupTimers());
        removeSelected(list);
        check(currentName(list) == QStringLiteral("TItem2"), QStringLiteral("after a delete the timer below is selected"));
        picture(page, QStringLiteral("sort-events"));
    }

    void testIncludes(void)
    {
        std::printf("--- includes\n");
        StateMachineModel model;
        for (const char* location : { "z.hpp", "Types.dtml", "a.hpp", "Basic.dtml", "m.hpp" })
        {
            model.getIncludeModel().createInclude(QString::fromLatin1(location));
        }

        SMInclude page(model.getIncludeModel());
        show(page);
        IncludeListView* list = page.findChild<IncludeListView*>();
        check(list != nullptr, QStringLiteral("the page has a list"));
        if (list == nullptr)
            return;

        const QTreeWidgetItem* sources = list->ctrlGroup(eIncludeKind::Source);
        const QTreeWidgetItem* types   = list->ctrlGroup(eIncludeKind::DataType);
        const QStringList headings = names(*list);
        checkEqual(names(*list, sources), QStringList{ "z.hpp", "a.hpp", "m.hpp" }, QStringLiteral("the files start in the order of the document"));
        clickHeader(*list);
        checkEqual(names(*list, sources), QStringList{ "a.hpp", "m.hpp", "z.hpp" }, QStringLiteral("the files are sorted"));
        checkEqual(names(*list, types), QStringList{ "Basic.dtml", "Types.dtml" }, QStringLiteral("the data type documents are sorted"));
        checkEqual(names(*list), headings, QStringLiteral("the headings keep their place"));
        select(*list, QStringLiteral("z.hpp"), sources);
        removeSelected(*list);
        check(currentName(*list) == QStringLiteral("m.hpp"), QStringLiteral("after a delete a row of the same heading is selected"));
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
    }

    testConstants();
    testCellEditedWhileSorting();
    testDataTypes();
    testInsertChildKey();
    testImportedTypes();
    testMethodsAndAttributes();
    testEvents();
    testIncludes();

    std::printf("Done: %d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
