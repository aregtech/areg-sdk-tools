#ifndef LUSAN_VIEW_COMMON_ELEMENTLISTVIEW_HPP
#define LUSAN_VIEW_COMMON_ELEMENTLISTVIEW_HPP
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
 *  \file        lusan/view/common/ElementListView.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \brief       Lusan application, the list panel every document editor page is built on.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QWidget>

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <cstdint>

/************************************************************************
 * Dependencies
 ************************************************************************/
class QBoxLayout;
class QGroupBox;
class QMenu;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;

/**
 * \brief   What one document editor page calls the list it shows.
 **/
struct ElementListConfig
{
    QString     groupTitle; //!< The caption of the group the list sits in.
    QStringList headers;    //!< The column captions; the first column takes the horizontal slack.
    QString     entryName;  //!< What one top level row is called, in the tool tips and the menu.
    QString     childName;  //!< What a child row is called; empty when the list has no child rows.
    bool        flatList;   //!< The list holds no child rows and draws no expander.
    bool        logValues;  //!< The last column tells whose values are written to the logs.
};

/**
 * \class   ElementListView
 * \brief   The list panel shared by every document editor page: a toolbar over a tree, inside a
 *          titled group. The toolbar carries add, delete and insert for a top level row, the same
 *          three for a child row where the page has them, and move up and down.
 *
 *          The same commands are on the row context menu, which is built from the buttons
 *          themselves, so a menu entry always carries the icon, the shortcut and the enabled
 *          state of the button beside it.
 *
 *          A click on the header of the first column sorts the rows by it: ascending, descending,
 *          then the order of the document again. Sorting changes only what is shown, never the
 *          document. Child rows, such as fields and parameters, keep their order.
 *
 *          A list with values to log has a last column with a check box in every row that has such
 *          values. The panel only reports what the user asks for. The page changes the document
 *          and fills the rows again, so a check box always shows what the document says.
 *
 *          The panel is controller-agnostic: it builds the widgets and hands them out through the
 *          ctrl*() accessors. The page controller owns the rows, the selection and the button
 *          states.
 **/
class ElementListView : public QWidget
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types
//////////////////////////////////////////////////////////////////////////
public:
    //!< The order the rows are shown in.
    enum class eRowOrder
    {
          Document      //!< As the document lists them.
        , Ascending     //!< By the first column, A to Z.
        , Descending    //!< By the first column, Z to A.
    };

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Builds the panel.
     * \param   config  What this page calls its list.
     * \param   parent  The parent widget.
     **/
    explicit ElementListView(const ElementListConfig& config, QWidget* parent = nullptr);

    virtual ~ElementListView(void) = default;

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:
    QTreeWidget* ctrlTableList(void) const;

    QToolButton* ctrlButtonAdd(void) const;
    QToolButton* ctrlButtonRemove(void) const;
    QToolButton* ctrlButtonInsert(void) const;

    //!< The child row buttons, or nullptr when the list has no child rows.
    QToolButton* ctrlButtonAddChild(void) const;
    QToolButton* ctrlButtonRemoveChild(void) const;
    QToolButton* ctrlButtonInsertChild(void) const;

    QToolButton* ctrlButtonMoveUp(void) const;
    QToolButton* ctrlButtonMoveDown(void) const;

    //!< True when the list offers the child row buttons.
    inline bool hasChildRows(void) const;

    //!< The order the rows are shown in.
    inline eRowOrder rowOrder(void) const;

    /**
     * \brief   Shows the rows in the given order. The selection and the open rows are kept.
     * \param   order   The order to show.
     **/
    void setRowOrder(eRowOrder order);

    /**
     * \brief   Puts freshly filled rows in the order shown. The page calls it each time it has
     *          filled the list in the order of the document.
     **/
    void rowsFilled(void);

    /**
     * \brief   Enables the move buttons. While the list is sorted, a sorted row cannot be moved
     *          and the buttons stay disabled for it.
     * \param   up      True if the document allows to move the selected row up.
     * \param   down    True if the document allows to move the selected row down.
     * \param   whyNotUp    The tooltip that says why the row cannot move up. Empty for the default one.
     * \param   whyNotDown  The tooltip that says why the row cannot move down. Empty for the default one.
     **/
    void setMoveEnabled(bool up, bool down, const QString& whyNotUp = QString(), const QString& whyNotDown = QString());

    /**
     * \brief   Returns the row to select after the selected entry is deleted: the one shown below
     *          it, or above it for the last one. Returns nullptr if there is no other row.
     **/
    QTreeWidgetItem* neighborRow(void) const;

    /**
     * \brief   Fills the given menu with the entries the row context menu offers for the current
     *          selection. The panel calls this itself on a right click.
     * \param   menu    The menu to fill.
     **/
    void buildContextMenu(QMenu& menu);

    /**
     * \brief   Fills the main window's Design menu with the list's edit commands (Add, Insert,
     *          Delete, optional child commands, and Move Up/Down) without binding panel-only
     *          shortcuts onto the top-level menu bar.
     * \param   menu    The Design menu to fill.
     **/
    virtual void populateDesignMenu(QMenu& menu);

    //!< The column with the check boxes of the logged values, or -1 if the list has none.
    inline int logValueColumn(void) const;

    /**
     * \brief   Shows the check box of the logged values in the given row. A row with nothing to
     *          log does not get one, its cell stays empty.
     * \param   row         The row to change.
     * \param   id          The ID of the element the row stands for.
     * \param   isLogged    True if the values may be written to the logs.
     **/
    void setLogValue(QTreeWidgetItem& row, uint32_t id, bool isLogged);

    //!< True when the list has a current row that can be copied to the clipboard.
    bool canCopyCurrentRow(void) const;

    //!< Puts the cell texts of the current row on the clipboard, separated by tabs.
    void copyCurrentRow(void) const;

//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:
    /**
     * \brief   The context menu asked for the selected row to be renamed. The page puts the caret
     *          in the field that names the row.
     **/
    void signalRenameRequested(void);

    /**
     * \brief   The user wants to change whether the values of one element are logged.
     * \param   id          The ID of the element.
     * \param   isLogged    True to write the values to the logs.
     **/
    void signalLogValueRequested(uint32_t id, bool isLogged);

    /**
     * \brief   The user wants to change it for all elements of the list.
     * \param   isLogged    True to write the values to the logs.
     **/
    void signalLogValuesRequested(bool isLogged);

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    /**
     * \brief   Fills the row context menu. A subclass calls the base first, then appends the
     *          entries only it has.
     * \param   menu    The menu about to be shown.
     **/
    virtual void fillContextMenu(QMenu& menu);

    /**
     * \brief   Returns the rows whose direct children are sorted. By default these are the top
     *          level rows. A list with fixed headings returns the headings.
     **/
    virtual QList<QTreeWidgetItem*> sortedParents(void) const;

    /**
     * \brief   Returns the section of a sorted row. Rows of a lower section are always shown
     *          first, whatever the order is.
     * \param   row     The row to check.
     **/
    virtual int rowSection(const QTreeWidgetItem& row) const;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
protected:
    //!< Clicks the button of a pressed key while the list has the focus.
    bool eventFilter(QObject* watched, QEvent* event) override;

    //!< Sets the key that clicks the button while the list has the focus.
    void setButtonKey(QToolButton* button, QKeyCombination key);

    //!< The group the list sits in, and the toolbar the buttons sit on.
    inline QGroupBox* ctrlGroupBox(void) const;
    inline QWidget* ctrlToolbar(void) const;

    //!< Appends a vertical separator to the toolbar, left of the trailing stretch.
    void addToolbarSeparator(void);

    //!< Appends a button of the subclass to the toolbar, left of the trailing stretch.
    void addToolbarButton(QToolButton* button);

    /**
     * \brief   Appends one menu entry mirroring a toolbar button: the icon, optional key, and
     *          enabled state come from the button, and the entry clicks it.
     * \param   menu          The menu to append to.
     * \param   button        The button the entry stands for; a null button appends nothing.
     * \param   text          The entry text.
     * \param   withShortcut  True to copy the panel shortcut onto the action (popup menus only).
     **/
    void addButtonEntry(QMenu& menu, QToolButton* button, const QString& text, bool withShortcut = true);

    //!< Appends the Add / Insert / Delete / Child / Move entries shared by the context and Design menus.
    void addEditEntries(QMenu& menu, bool withShortcuts);

private slots:
    void onContextMenuRequested(const QPoint& pos);

    //!< Switches to the next order if the header of the first column is clicked.
    void onHeaderClicked(int column);

    //!< Reports a clicked check box of the logged values.
    void onItemChanged(QTreeWidgetItem* item, int column);

private:
    void buildUi(void);

    //!< Appends the entries that change which values are logged.
    void addLogValueEntries(QMenu& menu);

    //!< Sets the order after a cell that is still edited has handed its text over.
    void requestRowOrder(eRowOrder order);

    //!< Remembers the current position of every sorted row as its place in the document.
    void captureDocumentOrder(void);

    //!< Arranges the rows in the order shown.
    void arrangeRows(void);

    //!< The entry the selection is in: the selected row itself or the sorted row above it.
    QTreeWidgetItem* currentEntry(void) const;

    //!< Enables the move buttons as far as the order shown allows.
    void updateMoveButtons(void);

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    const ElementListConfig mListConfig;         //!< What this page calls its list.
    QGroupBox*              mGroup;              //!< The titled group holding the toolbar and the tree.
    QWidget*                mToolbar;            //!< The toolbar the buttons sit on.
    QBoxLayout*             mToolbarLayout;      //!< Its layout, ending with a stretch.
    QTreeWidget*            mTable;              //!< The list itself.
    QToolButton*            mButtonAdd;          //!< Adds a top level row at the end.
    QToolButton*            mButtonRemove;       //!< Deletes the selected top level row.
    QToolButton*            mButtonInsert;       //!< Inserts a top level row above the selected one.
    QToolButton*            mButtonAddChild;     //!< Adds a child row at the end.
    QToolButton*            mButtonRemoveChild;  //!< Deletes the selected child row.
    QToolButton*            mButtonInsertChild;  //!< Inserts a child row above the selected one.
    QToolButton*            mButtonMoveUp;       //!< Moves the selected row one position up.
    QToolButton*            mButtonMoveDown;     //!< Moves the selected row one position down.
    QHash<int, QToolButton*> mButtonKeys;        //!< The buttons by the key that clicks them.
    eRowOrder               mRowOrder;           //!< The order the rows are shown in.
    bool                    mCanMoveUp;          //!< The document allows to move the selected row up.
    bool                    mCanMoveDown;        //!< The document allows to move the selected row down.
    QString                 mTipMoveUp;          //!< The default tooltip of the move up button.
    QString                 mTipMoveDown;        //!< The default tooltip of the move down button.
    QString                 mWhyNotUp;           //!< Says why the selected row cannot move up, may be empty.
    QString                 mWhyNotDown;         //!< Says why the selected row cannot move down, may be empty.
    QHash<const QTreeWidgetItem*, int> mDocumentOrder; //!< The place of each row in the document, filled while the list is sorted.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    ElementListView(const ElementListView& /*src*/) = delete;
    ElementListView& operator = (const ElementListView& /*src*/) = delete;
};

//////////////////////////////////////////////////////////////////////////
// ElementListView inline methods
//////////////////////////////////////////////////////////////////////////

inline bool ElementListView::hasChildRows(void) const
{
    return (mButtonAddChild != nullptr);
}

inline ElementListView::eRowOrder ElementListView::rowOrder(void) const
{
    return mRowOrder;
}

inline int ElementListView::logValueColumn(void) const
{
    return (mListConfig.logValues ? static_cast<int>(mListConfig.headers.size()) : -1);
}

inline QGroupBox* ElementListView::ctrlGroupBox(void) const
{
    return mGroup;
}

inline QWidget* ElementListView::ctrlToolbar(void) const
{
    return mToolbar;
}

#endif  // LUSAN_VIEW_COMMON_ELEMENTLISTVIEW_HPP
