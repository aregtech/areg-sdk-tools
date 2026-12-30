#ifndef LUSAN_VIEW_LOG_LOGVIEWERBASE_HPP
#define LUSAN_VIEW_LOG_LOGVIEWERBASE_HPP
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
 *  \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 *  \file        lusan/view/log/LogViewerBase.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, log viewer base widget.
 *
 ************************************************************************/
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/model/log/LogClockSkew.hpp"
#include "lusan/view/log/LogEmptyState.hpp"
#include "lusan/view/log/LogFilterChips.hpp"
#include "lusan/view/log/LogHitMap.hpp"
#include "lusan/model/log/LogSearchModel.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LoggingScopesModelBase.hpp"
#include "lusan/view/log/LogTableView.hpp"
#include "lusan/view/log/LogTextHighlight.hpp"
#include "lusan/data/common/WorkspaceEntry.hpp"
#include "areg/base/areg_global.h"

#include <QMap>
#include <QPersistentModelIndex>
#include <QPointer>

/************************************************************************
 * Dependencies
 ************************************************************************/
class LoggingModelBase;
class LogColumnPicker;
class LogEmptyState;
class LogFilterPanel;
class LogHitMap;
class NaviLogScopeBase;
class LogSessionBar;
class LogTableHeader;
class LogFlatRowsModel;
class LogViewerFilter;
class QUndoStack;
class SearchLineEdit;


class QHeaderView;
class QIcon;
class QMenu;
class QModelIndex;
class QPoint;
class QString;
class QTableView;
class QSplitter;
class QTimer;
class QToolButton;
class QWidget;

//////////////////////////////////////////////////////////////////////////
// LogViewerBase class declaration
//////////////////////////////////////////////////////////////////////////

/**
 * \brief   Base class of the Log Viewer widget.
 **/
class LogViewerBase : public MdiChild
{
    Q_OBJECT

public:
    //!< The rows keep arriving faster than a counter can be read. The changes are
    //!< collected for this many milliseconds and drawn once.
    static constexpr int    COUNTER_DELAY_MS    { 200 };

    //!< The most matches the hit list draws before it says how many are left.
    static constexpr int    HitListMax          { 300 };

    //!< The longest a message stays in a hit list entry.
    static constexpr int    HitListChars        { 110 };

    //!< Set on every log table, so a change of the row height finds them all again.
    static constexpr const char* PropertyLogTable { "lusanLogTable" };

    /**
     * \brief   Returns the file extension of the offline log files.
     **/
    static const QString& fileExtension();

    /**
     * \brief   Gives the rows of the given log table the height chosen in the options and
     *          marks the table, so a later change of the setting finds it again.
     * \param   table   The table to apply the height to.
     **/
    static void applyRowHeight(QTableView* table);

    /**
     * \brief   Gives every marked log table the height chosen in the options. Called when
     *          the setting changes.
     **/
    static void refreshRowHeights(void);

    /**
     * \brief   Returns a round mark in the colour the rail paints the given priority with,
     *          sized for a menu entry.
     * \param   prio    The priority to take the colour of.
     * \param   on      The widget the mark is drawn for, read for its pixel ratio. May be nullptr.
     **/
    static QIcon priorityDot(areg::LogPriority prio, const QWidget* on);

    /**
     * \brief   Gives every row the table draws now the height its message needs, and leaves
     *          the rows off screen as they are. The cost follows the window, not the log.
     * \param   table       The table to measure.
     * \param   column      The logical index of the message column.
     * \param   least       The height a row keeps when its message fits on one line.
     * \param   maxLines    The most lines one row may take.
     * \param   wrap        True if the message breaks over several lines. Otherwise a row
     *                      keeps the least height.
     * \note    The lines that extensions draw under a row add to its height.
     **/
    static void measureShownRows(QTableView* table, int column, int least, int maxLines, bool wrap = true);

//////////////////////////////////////////////////////////////////////////
// Constructor
//////////////////////////////////////////////////////////////////////////
protected:

    /**
     * \brief   Constructor.
     * \param   windowType The type of the MDI window.
     * \param   logModel   The logging model to use for displaying logs.
     * \param   wndMain    The main window of the application.
     * \param   parent     The parent widget.
     **/
    explicit LogViewerBase(MdiChild::eMdiWindow windowType, LoggingModelBase* logModel, MdiMainWindow *wndMain, QWidget *parent = nullptr);

    virtual ~LogViewerBase();

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Everything the reader narrows a log window by. An empty object shows every row.
     **/
    struct sViewFilters
    {
        QMap<LoggingModelBase::eColumn, NELusanCommon::FilterList>      picked  { };    //!< The picked values of a column.
        QMap<LoggingModelBase::eColumn, NELusanCommon::FilterString>    phrases { };    //!< The phrase of a column.
        uint16_t                                                        priority{ 0 };  //!< The priorities of the session bar, zero for all.
        LogViewerFilter::sIsolation                                     isolation{ };   //!< The isolated rows.
        QString                                                         isolationText{ };//!< What the chip of the isolated rows says.
        LoggingScopesModelBase::HiddenNodes                             hidden  { };    //!< The hidden entries of the scope panel.
    };

    /**
     * \brief   Returns the filters of the window. The hidden scopes are given only while the scope
     *          panel shows the scopes of this window.
     **/
    LogViewerBase::sViewFilters viewFilters(void) const;

    /**
     * \brief   Replaces every filter of the window and asks the rows once. The conditions of
     *          extensions are removed. The row the reader looks at stays in view, or the next one.
     * \param   filters The new filters.
     * \return  Returns false if the scope panel does not show the scopes of this window now. The
     *          hidden scopes are not changed then.
     **/
    bool setViewFilters(const LogViewerBase::sViewFilters& filters);

    /**
     * \brief   Hides exactly the given entries of the scope panel for the whole log. The other
     *          filters are not changed.
     * \return  Returns false if the scope panel does not show the scopes of this window now.
     **/
    bool setHiddenNodes(const LoggingScopesModelBase::HiddenNodes& hidden);

    /**
     * \brief   Returns the model that filters the rows of the window.
     **/
    inline LogViewerFilter* getViewFilter() const;

    /**
     * \brief   Returns the logging model used by the log viewer.
     **/
    inline LoggingModelBase* getLoggingModel() const;

    /**
     * \brief   Returns the logging table object.
     **/
    inline QTableView* getLoggingTable() const;

    /**
     * \brief   Returns the session bar of this log window.
     **/
    inline LogSessionBar* getSessionBar() const;

    /**
     * \brief   Returns true if the offline log database is successfully opened.
     **/
    bool isDatabaseOpen() const;

    /**
     * \brief   Returns true if the window has a source that can produce rows: an open
     *          archive, or a connected log collector.
     **/
    virtual bool isSourceReady() const;

    /**
     * \brief   Opens the offline log database file.
     * \param   logPath     The path to the log database file (.sqlog).
     * \return  Returns true if the database is successfully opened, false otherwise.
     **/
    bool openDatabase(const QString & logPath);
    
    /**
     * \brief   Called to move to the top of the logs.
     * \param   select  If true, the first row of logs will be selected after moving to the bottom.
     **/
    void moveToBottom(bool select);
    
    /**
     * \brief   Called to move to the bottom of the logs.
     * \param   select  If true, the last row of logs will be selected after moving to the top.
     **/
    void moveToTop(bool select);
    
    /**
     * \brief   Called to move to the specified row of the logs.
     * \param   row     The row to move the log viewer table.
     * \param   select  If true, the specified row of logs will be selected after moving to the specified row.
     * \param   child   The child row under the row to move to, or -1 for the row itself.
     **/
    void moveToRow(int row, bool select, int child = -1);

    /**
     * \brief   Selects the entry with the sources index in the log viewer.
     * \param   index   The entry to select. The index should be valid and must be mapped to the source model.
     */
    void selectSourceElement(const QModelIndex & index);

    /**
     * \brief   Selects the log row with the given database id and scrolls it into view. A row a
     *          filter hides is let through and marked, as a search hit is.
     * \param   rowId   The database id of the row, the `logs.id` of the log file.
     * \return  Returns false if the window does not hold the row, for example when a live window
     *          has already dropped it.
     **/
    bool showLogRow(uint32_t rowId);

    /**
     * \brief   Draws or stops drawing the rows of whole processes, as the check boxes of the
     *          scope panel do.
     * \param   sources The processes to change, true to draw their rows.
     * \return  Returns false if the scope panel does not show the scopes of this window now.
     **/
    bool setSourcesShown(const QHash<ITEM_ID, bool>& sources);

    /**
     * \brief   Returns whether the rows of a process are drawn: all, some or none of them.
     * \param   source  The ID of the process.
     **/
    Qt::CheckState sourceShownState(ITEM_ID source) const;

    /**
     * \brief   Sets the colours of the processes in the columns that name the process, and draws
     *          the table again. Call it again when a colour has changed.
     * \param   colorOf Returns the colour of a process, or an invalid colour. Empty for no colours.
     **/
    void setSourceColor(const LogTextHighlight::SourceColor& colorOf);

    /**
     * \brief   Sets the marks of the rows, and draws the table again. Call it again when the marks
     *          have changed.
     * \param   marksOf Returns the marks of a log. Empty for no marks.
     **/
    void setRowMarker(const LogTextHighlight::RowMarker& marksOf);

    /**
     * \brief   Sets the marks of rows on the map of the scrollbar, in a lane of their own beside
     *          the search marks. An empty list removes the lane.
     * \param   marks   The marks by the database id of the row.
     **/
    void setRowMarks(const LogHitMap::RowMarks& marks);

    /**
     * \brief   Gives the window an undo history, or takes it away with nullptr. While the window
     *          is active, Edit > Undo and Redo act on it. The caller owns the history.
     **/
    void setUndoStack(QUndoStack* stack);

    /**
     * \brief   Shows a panel at the right side of the logs, with a splitter between them, or takes it
     *          away with nullptr. The window deletes the panel it still has when it closes.
     **/
    void setSidePanel(QWidget* panel);

    /**
     * \brief   Returns the splitter between the logs and the side panel, or nullptr if there was
     *          never a panel.
     **/
    inline QSplitter* getSideSplitter(void) const;

    /**
     * \brief   Returns true when a long message is broken over several lines.
     **/
    inline bool isWordWrap(void) const;

    /**
     * \brief   Returns the rows of the log as the text they are copied with, one row per line.
     * \param   rows        The rows of the log model, in the order to write them.
     * \param   fullLayout  If true, uses the target's own log file layout; otherwise
     *                      writes the message text alone.
     * \param   childRows   If true and the table shows child rows, writes the child rows of
     *                      a row below it, indented.
     **/
    QString rowsText(const QList<int>& rows, bool fullLayout, bool childRows = true) const;

    /**
     * \brief   Returns the rows the reader selected in the table as the text they are copied
     *          with, in the order of the table. A child row is written indented.
     * \param   fullLayout  If true, writes a log row in the target's own log file layout;
     *                      otherwise writes the message text alone.
     **/
    QString selectionText(bool fullLayout) const;

    /**
     * \brief   Returns the text a child row of a log row is copied with.
     * \param   index   An index of the child row, of any model above the log model.
     **/
    static QString childRowText(const QModelIndex& index);

    /**
     * \brief   Shows or hides the child rows extensions place under the log rows. The current
     *          log row stays current and in view.
     **/
    void setChildRowsShown(bool show);

    /**
     * \brief   Returns true if the table shows the child rows of the log rows.
     **/
    bool childRowsShown(void) const;

    void undo() override;
    void redo() override;
    bool canUndo() const override;
    bool canRedo() const override;
    void copy() override;
    bool canCopy() const override;
    bool canFind() const override;
    void find() override;
    void findNext() override;
    void findPrevious() override;
    bool canStepProblem() const override;
    void nextProblem() override;
    void previousProblem() override;

    /**
     * \brief   Marks every row the table draws that belongs to the process, thread, scope or
     *          scope call the given subject names, and brings the first of them into view.
     * \param   pick    What the rows are recognised by.
     **/
    void selectMatching(const LogViewerFilter::sIsolation& pick);

    /**
     * \brief   Opens the Scope Analyzer on the rows the reader marked in this window.
     **/
    void analyzeSelection(void);

signals:
    /**
     * \brief   Emitted when a filter of the window was set, changed or dropped.
     **/
    void signalFiltersChanged(void);

/************************************************************************
 * Overrides
 ************************************************************************/
protected:

    /**
      * \brief   Override keyPressEvent to handle search shortcuts.
      * \param   event   The key press event.
      **/
    void keyPressEvent(QKeyEvent* event) override;
    
    /**
     * \brief   Sets up the widgets of the log viewer.
     *          This method initializes the user interface components.
     **/
    virtual void setupWidgets();
    
    /**
     * \brief   Called when the MDI child window is closing.
     *          This method can be overridden to handle window closing events.
     * \param   isActive    Indicates whether the window is active or not.
     **/
    void onWindowClosing(bool isActive) override;

    /**
     * \brief   Returns the default file filter.
     **/
    const QString& fileFilter() const override;

    /**
     * \brief   Reads the document from the file.
     * \param   filePath    The path of the file to read.
     * \return  True if the document was successfully read, false otherwise.
     **/
    bool writeToFile(const QString& filePath) override;

    /**
     * \brief   Saves the file with the specified name.
     * \param   fileName    The name of the file to save.
     * \return  True if the file was successfully saved, false otherwise.
     **/
    bool saveFile(const QString& fileName) override;

//////////////////////////////////////////////////////////////////////////
// Slots.
//////////////////////////////////////////////////////////////////////////
protected:
    
    /**
     * \brief   Slot, triggered when make mouse right click on header.
     **/
    virtual void onHeaderContextMenu(const QPoint& pos);
    
    /**
     * \brief   Slot, triggered when make mouse right click on table view
     **/
    virtual void onTableContextMenu(const QPoint& pos);

    /**
     * \brief   Slot, triggered when the search tool-button is clicked.
     * \param   newSearch   It indicates a new search; otherwise, it continues the previous search.
     **/
    virtual void onSearchClicked(bool newSearch);

    /**
     * \brief   Copies the message text of the selected rows to the clipboard, one row per line.
     **/
    void onCopyMessage();

    /**
     * \brief   Copies the selected rows to the clipboard in the layout that the target writes
     *          into its own log file, one row per line.
     **/
    void onCopyRow();

    /**
     * \brief   Slot, triggered when mouse button is clicked on the log table.
     * \param   index   The index of the cell that was clicked.
     **/
    virtual void onMouseButtonClicked(const QModelIndex& index);

    /**
     * \brief   Slot, triggered when mouse button is double clicked on the log table.
     * \param   index   The index of the cell that was double clicked.
     **/
    virtual void onMouseDoubleClicked(const QModelIndex& index);
    
    /**
     * \brief   Slot. which triggered when the selection in the log scopes navigation is changed.
     **/
    virtual void onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous);

    /**
     * \brief   Keeps the empty-state panel over the table viewport.
     * \param   watched The object the event came from.
     * \param   event   The event.
     **/
    bool eventFilter(QObject* watched, QEvent* event) override;

    /**
     * \brief   Slot, triggered when rows are appended to the logging model. It measures the
     *          clocks of the sources and raises the notice when two of them disagree.
     * \param   parent  The parent index of the inserted rows.
     * \param   first   The first inserted row.
     * \param   last    The last inserted row.
     **/
    void onSourceRowsInserted(const QModelIndex& parent, int first, int last);
    
//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
protected:
    //!< Resets the order of the columns in the log viewer.
    void resetColumnOrder();

    /**
     * \brief   Shows the given columns, in the given order, and keeps the width every column
     *          already had. The message column is added back when the list does not carry it.
     * \param   columns The columns to show.
     **/
    void applyColumns(const QList<LoggingModelBase::eColumn>& columns);

    /**
     * \brief   Opens the filter panel of the column the current cell belongs to.
     * \return  True when a panel was opened.
     **/
    bool filterCurrentColumn();

    /**
     * \brief   Resets filters.
     **/
    void resetFilters();

    /**
     * \brief   Drops every filter that keeps a row out of this window: the column filters, the
     *          conditions of extensions and the scopes the navigation tree refuses.
     **/
    void clearEveryFilter();

    /**
     * \brief   Sets the message column filter from the given phrase and match options, so
     *          the table keeps only the rows that carry it.
     * \param   phrase  The phrase and the options to match it with. An empty phrase drops
     *                  the filter.
     **/
    void filterToPhrase(const NELusanCommon::FilterString& phrase);

    /**
     * \brief   Moves the table to its last row without turning the follow toggle off. While the
     *          table follows, a selection moves to the last row as well.
     *          Every scroll the application makes itself goes through this method; a scroll
     *          the user makes is what switches following off.
     **/
    void scrollFollowing();

    /**
     * \brief   Breaks a long message over several lines, or keeps every row on one line.
     * \param   wrap    True to break a long message over several lines.
     **/
    void setWordWrap(bool wrap);

//////////////////////////////////////////////////////////////////////////
// attributes
//////////////////////////////////////////////////////////////////////////
protected:
    
    //!< Returns the pointer to the log table object.
    QTableView* ctrlTable();

    //!< Returns the pointer to the header object.
    LogTableHeader* ctrlHeader();

    //!< Returns the pointer to the search line edit control.
    SearchLineEdit* ctrlSearchText();

    //!< Returns the pointer to the search case sensitive button of the search line edit control.
    QToolButton* ctrlButtonCaseSensitive();

    //!< Returns the pointer to the search match word button of the search line edit control.
    QToolButton* ctrlButtonWholeWords();

    //!< Returns the pointer to the search wild card button of the search line edit control.
    QToolButton* ctrlSearchWildcard();

    //!< Returns the pointer to the search backward button of the search line edit control.
    QToolButton* ctrlSearchBackward();

    /**
     * \brief   Writes the columns of the table and the open database into the workspace.
     *          A log window calls it before it releases its table and its model.
     **/
    void saveLayout(void) const;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:

    //!< Clears the resources used by the log viewer.
    inline void _clearResources();

    /**
     * \brief   Populates menu and sets the action handlers.
     **/
    void _populateColumnsMenu(QMenu* menu, int curRow);

    /**
     * \brief   Returns the rows currently selected in the log table, in view order.
     *          Falls back to the current row when there is no selection.
     **/
    QList<int> _selectedRows() const;

    /**
     * \brief   Returns the rows of the log model that the selected rows of the table show, in
     *          view order. Falls back to the current row when there is no selection.
     **/
    QList<int> _selectedSourceRows() const;

    /**
     * \brief   Returns the row of the filter a table row shows. A child row answers the row of its
     *          log row. Returns -1 for a row that is not in the table.
     **/
    int _filterRow(int tableRow) const;

    /**
     * \brief   Returns the table row of a row of the filter, or -1.
     **/
    int _tableRow(int filterRow) const;

    /**
     * \brief   Returns the table index of an index of the filter.
     **/
    QModelIndex _tableIndex(const QModelIndex& filterIndex) const;

    /**
     * \brief   Returns the log entry in the target's own log file layout.
     **/
    QString _rowLayout(const areg::LogEntry& entry) const;

    /**
     * \brief   Updates the current logical index of the "Message" column.
     **/
    void _updateHighlightColumn();

    /**
     * \brief   Widens every selected range back to the full row. Inserting or removing
     *          a column cuts the selected rows at that column, which would leave the
     *          moved cells out of a selection the user made by row.
     **/
    void _refitRowSelection();

    /**
     * \brief   Listens to the table's selection, so that the last row the user picks sets the
     *          follow toggle and any other row releases it. Setting a model on a view builds a new selection model, so
     *          this runs again after every such call.
     **/
    void _bindSelection();

    /**
     * \brief   Follows the newest log if the selection is the last row alone, stops otherwise.
     **/
    void _followSelection();

    /**
     * \brief   Stops following, so that a row the window was asked to show stays, also the last one.
     **/
    void _keepShownRow();

    /**
     * \brief   Selects the last row of the table, if a row was selected or the last one was picked.
     **/
    void _selectLastRow();

    /**
     * \brief   Draws the row counters of the session bar.
     **/
    void _updateCounters();

    /**
     * \brief   Draws, or hides, the panel that says why the table has no row.
     **/
    void _updateEmptyState();

    /**
     * \brief   Draws one chip for every filter the window has on.
     **/
    void _updateChips();

    /**
     * \brief   Returns the name the reader sees for the given column. The column does not
     *          have to be one the table shows.
     * \param   column  The column, as a LoggingModelBase::eColumn value.
     **/
    static QString _columnName(int column);

    /**
     * \brief   Switches off the filter the given chip stands for.
     * \param   chip    The chip the reader dropped.
     **/
    void _dropChip(const LogFilterChips::sChip& chip);

    /**
     * \brief   Scrolls to the given row of the log, or to the next one the table draws.
     * \param   sourceRow   The row of the log model.
     **/
    void _scrollNear(int sourceRow);

    /**
     * \brief   Brings the hit the search just found into the table: reveals it when a filter
     *          hides it, moves to it and draws what the counter and the notice say about it.
     * \param   allLogs True when the search walks every row the window holds.
     **/
    void _showSearchHit(bool allLogs);

    /**
     * \brief   Searches the phrase of the search field and moves to the hit.
     * \param   newSearch   True starts at the current row, false goes on from the last hit.
     * \param   isBackward  True to search toward the first row.
     **/
    void _searchPhrase(bool newSearch, bool isBackward);

    //!< Steps the active search forward or in reverse, starting from the current row if off-hit.
    void _stepSearch(bool reverse);

    /**
     * \brief   Draws the counter inside the search field, and the line that names the filters
     *          a revealed row came back from.
     * \param   allLogs True when the search walks every row the window holds.
     **/
    void _drawSearchState(bool allLogs);

    /**
     * \brief   Opens the rows the phrase matches as a list under the search field. Choosing
     *          one moves the table to it.
     **/
    void _showHitList(void);

    /**
     * \brief   Returns a hit of the search in the rows of the log model, or LogHitMap::NoHit if
     *          the row is gone. The search walks the rows of the filter or of the log model.
     * \param   row     The row of the hit in the rows the search walks.
     * \param   child   The child row of the hit, or -1 for the row itself.
     **/
    uint64_t _modelHit(uint32_t row, int32_t child) const;

    /**
     * \brief   Returns every hit of the search in the rows of the log model.
     **/
    QList<uint64_t> _modelHits(void) const;

    /**
     * \brief   Moves the table to the next row of warning priority or worse.
     * \param   forward True to walk down the table, false to walk up.
     **/
    void _stepToProblem(bool forward);

    /**
     * \brief   Returns the scope panel that belongs to this window, live or offline.
     *          Null when the main window is not known.
     **/
    NaviLogScopeBase* _scopePanel(void) const;

    /**
     * \brief   Returns the scopes of this window, or nullptr when the scope panel shows the
     *          scopes of another window.
     **/
    LoggingScopesModelBase* _scopesOfWindow(void) const;

    /**
     * \brief   Applies the columns the workspace remembers. Does nothing when it holds none.
     **/
    void _restoreLayout(void);

    //!< Returns which column record this window reads and writes.
    WorkspaceEntry::eLogMode _columnMode(void) const;

    /**
     * \brief   Drops the remembered columns, so the defaults come back on the next run.
     **/
    void _forgetLayout(void) const;

    /**
     * \brief   Returns the filters that are on, named in one line.
     **/
    QString _filterSummary() const;

    /**
     * \brief   Appends one submenu per subject of the given row -- the call, the scope, the
     *          thread and the process -- each carrying the verbs that act on that subject.
     *          A submenu named by a value the row carries is written in bold.
     * \param   menu    The menu to fill.
     * \param   row     The row of the table the menu was opened on, or -1.
     * \param   panel   The scope panel that owns the scope entries, or nullptr.
     * \param   node    On output, the scope tree entry the scope submenu was filled for.
     *                  Invalid when the panel has nothing to say about the row.
     * \return  The submenu that holds the entries of the panel, or nullptr if it added none.
     **/
    QMenu* _populateSubjectMenus(QMenu* menu, int row, NaviLogScopeBase* panel, QModelIndex& node);

    /**
     * \brief   Appends one subject submenu: the entry that names the subject, and the verbs
     *          that narrow the table to it, mark its rows and read it in the Scope Analyzer.
     * \param   menu    The menu to append the submenu to.
     * \param   base    What the row is recognised by.
     * \param   row     The row of the table the menu was opened on.
     * \param   kind    Which subject of the row the submenu acts on.
     * \param   title   The text of the entry that opens the submenu.
     * \param   chip    What the chip says while the table is narrowed to this subject.
     * \param   icon    The icon of that entry.
     * \param   strong  True to write the title in bold, for a title that is a value of the row.
     * \return  The submenu that was appended.
     **/
    QMenu* _addSubjectMenu( QMenu* menu, const LogViewerFilter::sIsolation& base, int row
                          , LogViewerFilter::eIsolation kind, const QString& title
                          , const QString& chip, const QIcon& icon, bool strong);

    /**
     * \brief   Reads the row a menu speaks about: what the row is recognised by, and the
     *          names of the process, the thread and the scope it came from.
     * \param   row     The row of the table, in the coordinates of the filter.
     * \param   base    On output, what the row is recognised by. The kind is left unset.
     * \param   process On output, the name of the process the row came from.
     * \param   thread  On output, the name of the thread the row came from.
     * \param   scope   On output, the name of the scope that wrote the row.
     * \return  True when the row carries an entry and the names could be read.
     **/
    bool _rowSubject(int row, LogViewerFilter::sIsolation& base, QString& process, QString& thread, QString& scope) const;

    /**
     * \brief   Appends the entries that narrow a column to a value the clicked row carries,
     *          or that drop that value. The column the reader clicked comes first, at the
     *          top level of the menu, so the common case costs one click.
     * \param   menu    The menu to fill.
     * \param   index   The cell the menu was opened on.
     **/
    void _populateFilterMenu(QMenu* menu, const QModelIndex& index);

    /**
     * \brief   Narrows a column to the value one row carries, or drops that value.
     * \param   column  The column to narrow.
     * \param   row     The row of the table the value is taken from.
     * \param   exclude True to keep every value except the one the row carries.
     **/
    void _filterByCell(LoggingModelBase::eColumn column, int row, bool exclude);

    /**
     * \brief   Opens the panel that lists every filter of the window, under its button.
     **/
    void _showFilterPanel();

    /**
     * \brief   Opens the panel that chooses the columns of the table.
     * \param   anchor  The rectangle to open the panel under, in screen coordinates. An empty
     *                  rectangle opens it under the button of the session bar.
     **/
    void _showColumnPicker(const QRect& anchor = QRect());

    /**
     * \brief   Gives the message column the width the table has left over, so the row fills
     *          the window. It only grows the column, so a width the reader set is kept and
     *          the table scrolls sideways instead.
     **/
    void _fitMessageColumn();

    /**
     * \brief   Gives every row the table draws now the height its message needs. Only the
     *          rows on screen are measured, so the cost does not follow the size of the log.
     **/
    void _measureShownRows();

    /**
     * \brief   Puts every row back to one line.
     **/
    void _resetRowHeights();

    /**
     * \brief   Returns the given number of microseconds as a phrase, in the largest unit
     *          that keeps the value readable.
     **/
    static QString _formatOffset(qint64 offsetUs);

    /**
     * \brief   Resets the search result in the log viewer.
     **/
    inline void _resetSearchResult();

    /**
     * \brief   Selects the source log entry based on the source index.
     * \param   source  The source index of the log entry to select.
     * \return  Returns true if the selection was successful, false otherwise.
     *          If returns false, the log entry with the specified source index is not visible in the log view window.
     **/
    inline bool _selectSourceLog(const QModelIndex& source);

    /**
     * \brief   Selects the target log entry based on the target index.
     * \param   target  The target index of the log entry to select.
     **/
    inline void _selectTargetLog(const QModelIndex& target);

//////////////////////////////////////////////////////////////////////////
// Member variables.
//////////////////////////////////////////////////////////////////////////
protected:
    LoggingModelBase*           mLogModel;  //!< The logging model used by the log viewer, which provides the data for the log table.
    LogViewerFilter*            mFilter;    //!< The filter object
    LogFlatRowsModel*           mFlat;      //!< The rows the table draws: the filtered log rows with their child rows.
    LogTableView*               mLogTable;  //!< The table view widget that displays the logs in the log viewer.
    SearchLineEdit*             mLogSearch; //!< The search line edit control, used for searching logs in the log viewer.
    QSplitter*                  mSideSplitter;  //!< The splitter of the side panel, made with the first panel.
    QPointer<QWidget>           mSidePanel; //!< The panel beside the logs.
    QWidget*                    mMdiWindow; //!< MDI window widget, used for displaying the log viewer in a multi-document interface.
    LogTableHeader*             mHeader;    //!< Log table header object, used for managing the header of the log table.
    LogSearchModel              mSearch;    //!< The search model, used for searching logs in the log viewer.
    LogSearchModel::sFoundPos   mFoundPos;  //!< The found position of the search in the log viewer.
    uint32_t                    mFoundRow;  //!< The hit in the rows of the model the search walks.
    int32_t                     mFoundChild;//!< The child row of the hit under mFoundRow, or -1 for the row itself.
    QList<uint64_t>             mHits;      //!< Every hit of the current phrase, made by LogSearchModel::hitOf(), ascending.
    int                         mHiddenHits;//!< How many of those rows the filters keep out.
    LogTextHighlight*           mHighlight; //!< The text highlight object, used for highlighting the search results in the log viewer.
    int                         mHighlightColumn; //!< The current logical column index where highlight delegate is installed.
    LogSessionBar*              mSessionBar;//!< The bar above the table, carrying the state, the counters and the controls of the window.
    QString                     mIsolationText; //!< What the chip of the isolated row says.
    QTimer*                     mCountTimer;//!< Collects the row changes so the counters are drawn once instead of once per row.
    LogEmptyState*              mEmptyState;//!< What the table says when it has no row to draw.
    LogHitMap*                  mHitMap;    //!< The marks on the scrollbar naming the hits and the rows above a severity.
    QPointer<QUndoStack>        mUndoStack; //!< The undo history Edit > Undo and Redo act on, or null.
    LogColumnPicker*            mPickColumns;//!< The panel that chooses the columns of the table.
    LogFilterPanel*             mPickFilters;//!< The panel that lists every filter the window has on.
    LogClockSkew                mSkew;      //!< Watches the sources for a clock that disagrees with the collector.
    bool                        mSkewShown; //!< True once the clock notice was raised, so it is raised once per session.
    bool                        mFollowScroll; //!< True while the application scrolls the table itself.
    bool                        mFollowSelect; //!< True while the application selects a row itself.
    bool                        mLastPicked;//!< True while the selection stays on the last row.
    QPersistentModelIndex       mLastRow;   //!< The last row when the table was moved to its end.
    bool                        mWordWrap;  //!< True while a long message is broken over several lines.
    bool                        mMeasuring; //!< True while the row heights are being given, so the work does not repeat.
    int                         mFittedWidth; //!< The width the window last gave the message column to fill the row, -1 if none.
    int                         mFittedTaken; //!< The width every other column took when that width was given.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls.
//////////////////////////////////////////////////////////////////////////
private:
    AREG_NOCOPY_NOMOVE(LogViewerBase);
};

//////////////////////////////////////////////////////////////////////////
// LogViewerBase inline methods implementation
//////////////////////////////////////////////////////////////////////////

inline LoggingModelBase* LogViewerBase::getLoggingModel() const
{
    return mLogModel;
}

inline QSplitter* LogViewerBase::getSideSplitter(void) const
{
    return mSideSplitter;
}

inline LogViewerFilter* LogViewerBase::getViewFilter() const
{
    return mFilter;
}

inline bool LogViewerBase::isWordWrap(void) const
{
    return mWordWrap;
}

inline QTableView* LogViewerBase::getLoggingTable() const
{
    return mLogTable;
}

inline LogSessionBar* LogViewerBase::getSessionBar() const
{
    return mSessionBar;
}

#endif  // LUSAN_VIEW_LOG_LOGVIEWERBASE_HPP
