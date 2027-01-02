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
 *  \file        lusan/view/common/ElementListView.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \brief       Lusan application, the shared document editor list panel implementation.
 *
 ************************************************************************/

#include "lusan/view/common/ElementListView.hpp"
#include "lusan/common/NELusanCommon.hpp"

#include <QAbstractItemView>
#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QClipboard>
#include <QCollator>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QKeyEvent>
#include <QLocale>
#include <QMenu>
#include <QSignalBlocker>
#include <QStyledItemDelegate>
#include <QToolButton>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

#include <algorithm>

namespace
{
    //!< What a check box of the logged values keeps besides its state.
    constexpr int   RoleLogId       { Qt::ItemDataRole::UserRole };         //!< The ID of the element.
    constexpr int   RoleIsLogged    { Qt::ItemDataRole::UserRole + 1 };     //!< The value of the document.

    //!< Draws and toggles a check box, and opens no text editor.
    class CheckCellDelegate : public QStyledItemDelegate
    {
    public:
        explicit CheckCellDelegate(QObject* parent)
            : QStyledItemDelegate(parent)
        {
        }

        QWidget* createEditor(QWidget* /*parent*/, const QStyleOptionViewItem& /*option*/, const QModelIndex& /*index*/) const override
        {
            return nullptr;
        }
    };
}

ElementListView::ElementListView(const ElementListConfig& config, QWidget* parent /*= nullptr*/)
    : QWidget            (parent)
    , mListConfig        (config)
    , mGroup             (nullptr)
    , mToolbar           (nullptr)
    , mToolbarLayout     (nullptr)
    , mTable             (nullptr)
    , mButtonAdd         (nullptr)
    , mButtonRemove      (nullptr)
    , mButtonInsert      (nullptr)
    , mButtonAddChild    (nullptr)
    , mButtonRemoveChild (nullptr)
    , mButtonInsertChild (nullptr)
    , mButtonMoveUp      (nullptr)
    , mButtonMoveDown    (nullptr)
    , mRowOrder          (eRowOrder::Document)
    , mCanMoveUp         (false)
    , mCanMoveDown       (false)
    , mTipMoveUp         ( )
    , mTipMoveDown       ( )
    , mWhyNotUp          ( )
    , mWhyNotDown        ( )
    , mDocumentOrder     ( )
{
    buildUi();
}

void ElementListView::buildUi(void)
{
    QVBoxLayout* root = new QVBoxLayout(this);
    root->setContentsMargins(0, 0, 0, 0);

    mGroup = new QGroupBox(mListConfig.groupTitle, this);
    QVBoxLayout* groupLayout = new QVBoxLayout(mGroup);

    mToolbar = new QWidget(mGroup);
    mToolbarLayout = new QHBoxLayout(mToolbar);
    mToolbarLayout->setSpacing(5);
    mToolbarLayout->setContentsMargins(2, 2, 2, 2);

    const QString& entry = mListConfig.entryName;
    mButtonAdd    = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/entry add")   , tr("Create and add new %1 entry").arg(entry)      , QKeySequence());
    mButtonRemove = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/entry delete"), tr("Delete selected %1 entry").arg(entry)         , QKeySequence());
    mButtonInsert = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/entry insert"), tr("Insert new %1 entry above the selected one").arg(entry), QKeySequence());

    mToolbarLayout->addWidget(mButtonAdd);
    mToolbarLayout->addWidget(mButtonRemove);
    mToolbarLayout->addWidget(mButtonInsert);
    mToolbarLayout->addStretch(1);

    if (mListConfig.childName.isEmpty() == false)
    {
        const QString& child = mListConfig.childName;
        addToolbarSeparator();
        mButtonAddChild    = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/field add")   , tr("Create and add new %1 to the selected entry").arg(child), QKeySequence());
        mButtonRemoveChild = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/field delete"), tr("Delete selected %1").arg(child)                         , QKeySequence());
        mButtonInsertChild = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/field insert"), tr("Insert new %1 above the selected one").arg(child)       , QKeySequence());
        addToolbarButton(mButtonAddChild);
        addToolbarButton(mButtonRemoveChild);
        addToolbarButton(mButtonInsertChild);
    }

    addToolbarSeparator();
    mButtonMoveUp   = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/move up")  , tr("Move selection up.")  , QKeySequence());
    mButtonMoveDown = NELusanCommon::createToolButton(mToolbar, QStringLiteral(":/icons/move down"), tr("Move selection down."), QKeySequence());
    addToolbarButton(mButtonMoveUp);
    addToolbarButton(mButtonMoveDown);

    setButtonKey(mButtonAdd        , QKeyCombination(Qt::CTRL, Qt::Key_A));
    setButtonKey(mButtonRemove     , QKeyCombination(Qt::CTRL, Qt::Key_D));
    setButtonKey(mButtonInsert     , QKeyCombination(Qt::CTRL, Qt::Key_T));
    setButtonKey(mButtonAddChild   , QKeyCombination(Qt::CTRL | Qt::SHIFT, Qt::Key_A));
    setButtonKey(mButtonRemoveChild, QKeyCombination(Qt::CTRL | Qt::SHIFT, Qt::Key_D));
    setButtonKey(mButtonInsertChild, QKeyCombination(Qt::CTRL | Qt::SHIFT, Qt::Key_Y));
    setButtonKey(mButtonMoveUp     , QKeyCombination(Qt::CTRL, Qt::Key_Up));
    setButtonKey(mButtonMoveDown   , QKeyCombination(Qt::CTRL, Qt::Key_Down));

    mTable = new QTreeWidget(mGroup);
    mTable->installEventFilter(this);
    mTable->setCursor(Qt::PointingHandCursor);
    mTable->setMouseTracking(true);
    mTable->setEditTriggers(QAbstractItemView::DoubleClicked | QAbstractItemView::EditKeyPressed | QAbstractItemView::SelectedClicked);
    mTable->setSelectionMode(QAbstractItemView::SingleSelection);
    mTable->setSelectionBehavior(QAbstractItemView::SelectRows);
    mTable->setDropIndicatorShown(false);
    mTable->setIconSize(QSize(16, 16));
    mTable->setSortingEnabled(false);
    mTable->setAllColumnsShowFocus(false);
    mTable->setRootIsDecorated(mListConfig.flatList == false);
    mTable->setAnimated(false);
    QStringList headers{ mListConfig.headers };
    if (mListConfig.logValues)
    {
        headers.append(tr("Log values:"));
    }

    mTable->setColumnCount(headers.size());
    mTable->header()->setCascadingSectionResizes(false);
    mTable->header()->setMinimumSectionSize(50);
    mTable->setHeaderLabels(headers);

    QHeaderView* header = mTable->header();
    header->setSectionsClickable(true);
    header->setHighlightSections(false);
    mTable->headerItem()->setToolTip(0, tr("Click to sort: A to Z, Z to A, document order.\nSorting changes only this list, not the document."));
    connect(header, &QHeaderView::sectionClicked, this, &ElementListView::onHeaderClicked);
    mTipMoveUp   = mButtonMoveUp->toolTip();
    mTipMoveDown = mButtonMoveDown->toolTip();

    for (int i = 0; i < headers.size(); ++i)
    {
        header->setSectionResizeMode(i, (i == 0) ? QHeaderView::Stretch : QHeaderView::ResizeToContents);
    }

    if (mListConfig.logValues)
    {
        // The free width belongs to the names, not to the check boxes.
        header->setStretchLastSection(false);
        mTable->headerItem()->setToolTip(logValueColumn(), tr("Checked: the values are written to the logs, in a build with values.\nNot checked: they are never written, in no build."));
        mTable->setItemDelegateForColumn(logValueColumn(), new CheckCellDelegate(mTable));
        connect(mTable, &QTreeWidget::itemChanged, this, &ElementListView::onItemChanged);
    }

    mTable->setContextMenuPolicy(Qt::CustomContextMenu);
    connect(mTable, &QTreeWidget::customContextMenuRequested, this, &ElementListView::onContextMenuRequested);

    groupLayout->addWidget(mToolbar);
    groupLayout->addWidget(mTable);
    root->addWidget(mGroup);
}

void ElementListView::addToolbarSeparator(void)
{
    QFrame* separator = new QFrame(mToolbar);
    separator->setFrameShape(QFrame::VLine);
    separator->setMaximumSize(24, 24);
    mToolbarLayout->insertWidget(mToolbarLayout->count() - 1, separator);
}

void ElementListView::addToolbarButton(QToolButton* button)
{
    if (button != nullptr)
    {
        mToolbarLayout->insertWidget(mToolbarLayout->count() - 1, button);
    }
}

QTreeWidget* ElementListView::ctrlTableList(void) const
{
    return mTable;
}

QToolButton* ElementListView::ctrlButtonAdd(void) const
{
    return mButtonAdd;
}

QToolButton* ElementListView::ctrlButtonRemove(void) const
{
    return mButtonRemove;
}

QToolButton* ElementListView::ctrlButtonInsert(void) const
{
    return mButtonInsert;
}

QToolButton* ElementListView::ctrlButtonAddChild(void) const
{
    return mButtonAddChild;
}

QToolButton* ElementListView::ctrlButtonRemoveChild(void) const
{
    return mButtonRemoveChild;
}

QToolButton* ElementListView::ctrlButtonInsertChild(void) const
{
    return mButtonInsertChild;
}

QToolButton* ElementListView::ctrlButtonMoveUp(void) const
{
    return mButtonMoveUp;
}

QToolButton* ElementListView::ctrlButtonMoveDown(void) const
{
    return mButtonMoveDown;
}

void ElementListView::setButtonKey(QToolButton* button, QKeyCombination key)
{
    if (button != nullptr)
    {
        mButtonKeys.insert(key.toCombined(), button);
    }
}

bool ElementListView::eventFilter(QObject* watched, QEvent* event)
{
    // The focused list accepts its keys before the shortcuts of the window are looked up.
    if ((watched == mTable) && mTable->hasFocus() && ((event->type() == QEvent::ShortcutOverride) || (event->type() == QEvent::KeyPress)))
    {
        const QKeyEvent* key{ static_cast<const QKeyEvent*>(event) };
        const Qt::KeyboardModifiers modifiers{ key->modifiers() & ~Qt::KeypadModifier };
        QToolButton* button{ mButtonKeys.value(QKeyCombination(modifiers, static_cast<Qt::Key>(key->key())).toCombined(), nullptr) };
        if (button != nullptr)
        {
            event->accept();
            if (event->type() == QEvent::KeyPress)
            {
                button->click();
            }

            return true;
        }
    }

    return QWidget::eventFilter(watched, event);
}

//////////////////////////////////////////////////////////////////////////
// The row context menu
//////////////////////////////////////////////////////////////////////////

void ElementListView::addButtonEntry(QMenu& menu, QToolButton* button, const QString& text, bool withShortcut /*= true*/)
{
    if (button == nullptr)
        return;

    QAction* action = menu.addAction(button->icon(), text);
    if (withShortcut)
    {
        const int key{ mButtonKeys.key(button, 0) };
        if (key != 0)
        {
            action->setShortcut(QKeySequence(key));
        }
    }

    action->setEnabled(button->isEnabled());
    action->setToolTip(button->toolTip());
    QObject::connect(action, &QAction::triggered, button, [button]() { button->click(); });
}

void ElementListView::addEditEntries(QMenu& menu, bool withShortcuts)
{
    const QString& entry = mListConfig.entryName;
    const QString& child = mListConfig.childName;
    const QString addText    { withShortcuts ? tr("Add %1").arg(entry)          : tr("&Add %1").arg(entry) };
    const QString insertText { withShortcuts ? tr("Insert %1 Above").arg(entry) : tr("&Insert %1 Above").arg(entry) };
    const QString deleteText { withShortcuts ? tr("Delete %1").arg(entry)       : tr("&Delete %1").arg(entry) };
    const QString moveUpText { withShortcuts ? tr("Move Up")                    : tr("Move &Up") };
    const QString moveDnText { withShortcuts ? tr("Move Down")                  : tr("Move Do&wn") };

    // The kinds the Add split button offers are the same choice here, as a sub-menu.
    if ((mButtonAdd != nullptr) && (mButtonAdd->menu() != nullptr))
    {
        QMenu* kinds = menu.addMenu(mButtonAdd->icon(), addText);
        kinds->setEnabled(mButtonAdd->isEnabled());
        kinds->addActions(mButtonAdd->menu()->actions());
    }
    else
    {
        addButtonEntry(menu, mButtonAdd, addText, withShortcuts);
    }

    addButtonEntry(menu, mButtonInsert, insertText, withShortcuts);
    addButtonEntry(menu, mButtonRemove, deleteText, withShortcuts);

    if (hasChildRows())
    {
        menu.addSeparator();
        addButtonEntry(menu, mButtonAddChild   , tr("Add %1").arg(child)         , withShortcuts);
        addButtonEntry(menu, mButtonInsertChild, tr("Insert %1 Above").arg(child), withShortcuts);
        addButtonEntry(menu, mButtonRemoveChild, tr("Delete %1").arg(child)      , withShortcuts);
    }

    menu.addSeparator();
    addButtonEntry(menu, mButtonMoveUp  , moveUpText, withShortcuts);
    addButtonEntry(menu, mButtonMoveDown, moveDnText, withShortcuts);
}

void ElementListView::buildContextMenu(QMenu& menu)
{
    menu.setToolTipsVisible(true);
    fillContextMenu(menu);
}

void ElementListView::populateDesignMenu(QMenu& menu)
{
    menu.setToolTipsVisible(true);
    addEditEntries(menu, false);
}

void ElementListView::fillContextMenu(QMenu& menu)
{
    addEditEntries(menu, true);

    QMenu* sort = menu.addMenu(tr("Sort"));
    QActionGroup* orders = new QActionGroup(sort);
    const auto addOrder = [this, sort, orders](eRowOrder order, const QString& text)
    {
        QAction* action = sort->addAction(text);
        action->setCheckable(true);
        action->setChecked(mRowOrder == order);
        orders->addAction(action);
        connect(action, &QAction::triggered, this, [this, order]() { requestRowOrder(order); });
    };

    addOrder(eRowOrder::Document  , tr("Document Order"));
    addOrder(eRowOrder::Ascending , tr("A to Z"));
    addOrder(eRowOrder::Descending, tr("Z to A"));

    if (mListConfig.logValues)
    {
        addLogValueEntries(menu);
    }

    menu.addSeparator();
    QAction* rename = menu.addAction(NELusanCommon::iconRename(NELusanCommon::SizeSmall), tr("Rename"));
    rename->setShortcut(QKeySequence(Qt::Key_F2));
    rename->setEnabled(mTable->currentItem() != nullptr);
    connect(rename, &QAction::triggered, this, &ElementListView::signalRenameRequested);

    QAction* copy = menu.addAction(NELusanCommon::iconCopy(NELusanCommon::SizeSmall), tr("Copy Row"));
    copy->setShortcut(QKeySequence::Copy);
    copy->setEnabled(mTable->currentItem() != nullptr);
    connect(copy, &QAction::triggered, this, &ElementListView::copyCurrentRow);

    if (mListConfig.flatList == false)
    {
        menu.addSeparator();
        QAction* expand = menu.addAction(NELusanCommon::iconListExpand(NELusanCommon::SizeSmall), tr("Expand All"));
        connect(expand, &QAction::triggered, mTable, &QTreeWidget::expandAll);

        QAction* collapse = menu.addAction(NELusanCommon::iconListCollapse(NELusanCommon::SizeSmall), tr("Collapse All"));
        connect(collapse, &QAction::triggered, mTable, &QTreeWidget::collapseAll);
    }
}

//////////////////////////////////////////////////////////////////////////
// The logged values
//////////////////////////////////////////////////////////////////////////

void ElementListView::setLogValue(QTreeWidgetItem& row, uint32_t id, bool isLogged)
{
    const int column = logValueColumn();
    if (column < 0)
        return;

    const QSignalBlocker blocker(mTable);
    row.setData(column, RoleLogId, id);
    row.setData(column, RoleIsLogged, isLogged);
    row.setCheckState(column, isLogged ? Qt::Checked : Qt::Unchecked);
    row.setToolTip(column, isLogged ? tr("The values are written to the logs, in a build with values.") : tr("The values are never written to the logs."));
}

void ElementListView::onItemChanged(QTreeWidgetItem* item, int column)
{
    if ((column != logValueColumn()) || (item->data(column, RoleLogId).isValid() == false))
        return;

    const bool wanted = (item->checkState(column) == Qt::Checked);
    const QVariant current = item->data(column, RoleIsLogged);
    if ((current.isValid() == false) || (current.toBool() == wanted))
        return;

    // The box goes back to what the document says until the page has changed the document.
    const uint32_t id = item->data(column, RoleLogId).toUInt();
    item->setCheckState(column, wanted ? Qt::Unchecked : Qt::Checked);

    // The answer deletes the rows, and the table still works with this one.
    QMetaObject::invokeMethod(this, [this, id, wanted]() { emit signalLogValueRequested(id, wanted); }, Qt::QueuedConnection);
}

void ElementListView::addLogValueEntries(QMenu& menu)
{
    const int column = logValueColumn();
    bool hasLogged{ false };
    bool hasHidden{ false };
    for (QTreeWidgetItemIterator it(mTable); (*it) != nullptr; ++it)
    {
        const QVariant isLogged = (*it)->data(column, RoleIsLogged);
        if (isLogged.isValid())
        {
            hasLogged = hasLogged || isLogged.toBool();
            hasHidden = hasHidden || (isLogged.toBool() == false);
        }
    }

    // A parameter has no mark of its own, the menu shows the one of its method.
    const QTreeWidgetItem* row = mTable->currentItem();
    while ((row != nullptr) && (row->data(column, RoleIsLogged).isValid() == false))
    {
        row = row->parent();
    }

    const bool isLogged = (row != nullptr) && row->data(column, RoleIsLogged).toBool();
    const uint32_t id = (row != nullptr) ? row->data(column, RoleLogId).toUInt() : 0u;

    menu.addSeparator();
    QAction* one = menu.addAction(tr("Log Values"));
    one->setCheckable(true);
    one->setChecked(isLogged);
    one->setEnabled(row != nullptr);
    connect(one, &QAction::triggered, this, [this, id](bool checked) { emit signalLogValueRequested(id, checked); });

    QAction* all = menu.addAction(tr("Log Values of All"));
    all->setEnabled(hasHidden);
    connect(all, &QAction::triggered, this, [this]() { emit signalLogValuesRequested(true); });

    QAction* none = menu.addAction(tr("Log Values of None"));
    none->setEnabled(hasLogged);
    connect(none, &QAction::triggered, this, [this]() { emit signalLogValuesRequested(false); });
}

void ElementListView::onContextMenuRequested(const QPoint& pos)
{
    // The row under the cursor becomes the current one first, every entry acts on what was
    // right-clicked rather than on what was selected before.
    if (QTreeWidgetItem* under = mTable->itemAt(pos))
    {
        if (under != mTable->currentItem())
        {
            mTable->setCurrentItem(under);
        }
    }

    QMenu menu(mTable);
    buildContextMenu(menu);
    if (menu.isEmpty() == false)
    {
        menu.exec(mTable->viewport()->mapToGlobal(pos));
    }
}

bool ElementListView::canCopyCurrentRow(void) const
{
    return (mTable != nullptr) && (mTable->currentItem() != nullptr);
}

void ElementListView::copyCurrentRow(void) const
{
    QTreeWidgetItem* current = (mTable != nullptr) ? mTable->currentItem() : nullptr;
    if (current == nullptr)
        return;

    QStringList cells;
    cells.reserve(mTable->columnCount());
    for (int i = 0; i < mTable->columnCount(); ++i)
    {
        cells.append(current->text(i));
    }

    // Trailing empty cells only add tabs to what is pasted.
    while ((cells.isEmpty() == false) && cells.last().isEmpty())
    {
        cells.removeLast();
    }

    QApplication::clipboard()->setText(cells.join(QLatin1Char('\t')));
}

//////////////////////////////////////////////////////////////////////////
// The order of the rows
//////////////////////////////////////////////////////////////////////////

void ElementListView::setRowOrder(eRowOrder order)
{
    if (order == mRowOrder)
        return;

    if (mRowOrder == eRowOrder::Document)
    {
        captureDocumentOrder();
    }

    mRowOrder = order;
    arrangeRows();
    if (order == eRowOrder::Document)
    {
        mDocumentOrder.clear();
    }

    QHeaderView* header = mTable->header();
    header->setSortIndicatorShown(order != eRowOrder::Document);
    if (order != eRowOrder::Document)
    {
        header->setSortIndicator(0, (order == eRowOrder::Ascending) ? Qt::AscendingOrder : Qt::DescendingOrder);
    }

    updateMoveButtons();
    if (QTreeWidgetItem* current = mTable->currentItem())
    {
        mTable->scrollToItem(current);
    }
}

void ElementListView::rowsFilled(void)
{
    if (mRowOrder != eRowOrder::Document)
    {
        captureDocumentOrder();
        arrangeRows();
    }
}

void ElementListView::setMoveEnabled(bool up, bool down, const QString& whyNotUp /*= QString()*/, const QString& whyNotDown /*= QString()*/)
{
    mCanMoveUp   = up;
    mCanMoveDown = down;
    mWhyNotUp    = whyNotUp;
    mWhyNotDown  = whyNotDown;
    updateMoveButtons();
}

QTreeWidgetItem* ElementListView::neighborRow(void) const
{
    QTreeWidgetItem* entry = currentEntry();
    if (entry == nullptr)
        return nullptr;

    const QTreeWidgetItem* parent = (entry->parent() != nullptr) ? entry->parent() : mTable->invisibleRootItem();
    const int index = parent->indexOfChild(entry);
    for (int next : { index + 1, index - 1 })
    {
        QTreeWidgetItem* row = parent->child(next);
        if ((row != nullptr) && (rowSection(*row) == rowSection(*entry)))
        {
            return row;
        }
    }

    return nullptr;
}

QList<QTreeWidgetItem*> ElementListView::sortedParents(void) const
{
    return QList<QTreeWidgetItem*>{ mTable->invisibleRootItem() };
}

int ElementListView::rowSection(const QTreeWidgetItem& /*row*/) const
{
    return 0;
}

void ElementListView::onHeaderClicked(int column)
{
    if (column != 0)
        return;

    switch (mRowOrder)
    {
    case eRowOrder::Document:   requestRowOrder(eRowOrder::Ascending);  break;
    case eRowOrder::Ascending:  requestRowOrder(eRowOrder::Descending); break;
    default:                    requestRowOrder(eRowOrder::Document);   break;
    }
}

void ElementListView::requestRowOrder(eRowOrder order)
{
    // The page takes the text of an edited cell by its row and on a later turn of the event loop.
    // The rows may move only after that.
    const QWidget* focus = QApplication::focusWidget();
    if ((focus != nullptr) && mTable->viewport()->isAncestorOf(focus))
    {
        mTable->setFocus();
    }

    QMetaObject::invokeMethod(this, [this, order]() { setRowOrder(order); }, Qt::QueuedConnection);
}

void ElementListView::captureDocumentOrder(void)
{
    mDocumentOrder.clear();
    for (const QTreeWidgetItem* parent : sortedParents())
    {
        for (int i = 0; i < parent->childCount(); ++i)
        {
            mDocumentOrder.insert(parent->child(i), i);
        }
    }
}

void ElementListView::arrangeRows(void)
{
    struct Row
    {
        QTreeWidgetItem*    item;
        QString             name;
        int                 section;
        int                 place;
    };

    // The C locale collates without the numeric mode, so English collates in its place.
    const QLocale system{ };
    QCollator collator(system.language() == QLocale::C ? QLocale(QLocale::English) : system);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    collator.setNumericMode(true);

    const QSignalBlocker blocker(mTable);
    QTreeWidgetItem* current = mTable->currentItem();

    // A row taken out of the tree folds, so the open ones are opened again afterwards.
    QList<QTreeWidgetItem*> open;
    for (QTreeWidgetItemIterator it(mTable); *it != nullptr; ++it)
    {
        if ((*it)->isExpanded())
        {
            open.append(*it);
        }
    }

    for (QTreeWidgetItem* parent : sortedParents())
    {
        QList<Row> rows;
        rows.reserve(parent->childCount());
        for (int i = 0; i < parent->childCount(); ++i)
        {
            QTreeWidgetItem* item = parent->child(i);
            rows.append(Row{ item, item->text(0), rowSection(*item), mDocumentOrder.value(item, parent->childCount()) });
        }

        std::stable_sort(rows.begin(), rows.end(), [this, &collator](const Row& lhs, const Row& rhs)
        {
            if (lhs.section != rhs.section)
                return (lhs.section < rhs.section);

            const int order = (mRowOrder == eRowOrder::Document) ? 0 : collator.compare(lhs.name, rhs.name);
            if (order != 0)
                return (mRowOrder == eRowOrder::Ascending) ? (order < 0) : (order > 0);

            return (lhs.place < rhs.place);
        });

        QList<QTreeWidgetItem*> items;
        items.reserve(rows.size());
        for (const Row& row : rows)
        {
            items.append(row.item);
        }

        parent->takeChildren();
        parent->addChildren(items);
    }

    for (QTreeWidgetItem* item : open)
    {
        item->setExpanded(true);
    }

    mTable->setCurrentItem(current);
}

QTreeWidgetItem* ElementListView::currentEntry(void) const
{
    const QList<QTreeWidgetItem*> parents = sortedParents();
    QTreeWidgetItem* item = mTable->currentItem();
    while (item != nullptr)
    {
        QTreeWidgetItem* parent = (item->parent() != nullptr) ? item->parent() : mTable->invisibleRootItem();
        if (parents.contains(parent))
        {
            return item;
        }

        item = item->parent();
    }

    return nullptr;
}

void ElementListView::updateMoveButtons(void)
{
    QTreeWidgetItem* current = mTable->currentItem();
    const bool sorted = (mRowOrder != eRowOrder::Document) && (current != nullptr) && (current == currentEntry());
    mButtonMoveUp->setEnabled(mCanMoveUp && (sorted == false));
    mButtonMoveDown->setEnabled(mCanMoveDown && (sorted == false));

    const QString reason = tr("The list is sorted. Return to the document order to move entries.");
    mButtonMoveUp->setToolTip(sorted ? reason : (mWhyNotUp.isEmpty() ? mTipMoveUp : mWhyNotUp));
    mButtonMoveDown->setToolTip(sorted ? reason : (mWhyNotDown.isEmpty() ? mTipMoveDown : mWhyNotDown));
}
