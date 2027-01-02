#ifndef LUSAN_VIEW_LOG_SCOPEOUTPUTVIEWER_HPP
#define LUSAN_VIEW_LOG_SCOPEOUTPUTVIEWER_HPP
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
 *  \file        lusan/view/log/ScopeOutputViewer.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Scope output viewer widget.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/view/common/OutputWindow.hpp"
#include "lusan/model/log/ScopeLogViewerFilter.hpp"
#include "areg/component/ServiceDefs.hpp"

/************************************************************************
 * Dependencies
 ************************************************************************/

class LogFlatRowsModel;
class LoggingModelBase;
class ScopeOutputDelegate;
class QCheckBox;
class QLineEdit;
class QMenu;
class QRadioButton;
class LogTableView;
class QToolButton;
class QLayout;

/**
 * \brief   The scope logs viewer object to display on output window and analyze selected group of logs.
 **/
class ScopeOutputViewer : public OutputWindow
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
private:
    //!< The radio buttons to select the type of logs to filter and display.
    enum eRadioType
    {
          RadioNone     =-1 //!< No radio button selected
        , RadioSession  = 0 //!< Radio button to filter logs by session
        , RadioSublogs  = 1 //!< Radio button to filter logs by sublogs (logs from nested methods call) of the thread
        , RadioScope    = 2 //!< Radio button to filter logs by scope
        , RadioThread   = 3 //!< Radio button to filter logs by thread
        , RadioProcess  = 4 //!< Radio button to filter logs by process
    };
//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    //!< How long a call must run to count as slow while the view is narrowed, in microseconds.
    static constexpr uint32_t   SlowCallUs { 10000 };

    //!< The steps the slow-call threshold can be set to, in microseconds. Zero keeps no call
    //!< for its duration alone, so only the priority of the entries decides.
    static constexpr uint32_t   SlowCallSteps[] { 0u, 1000u, 10000u, 100000u };

    ScopeOutputViewer(MdiMainWindow* wndMain, QWidget* parent = nullptr);
    virtual ~ScopeOutputViewer();
    
//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:
    
    /**
     * \brief   Releases the MDI window previously bind with the output window and returns true if succeeded to release.
     *          Nothing happens if the window was not bound, and the return value is false.
     *          There can be only one MDI window bound with output window.
     * \param   mdiChild    The MDI child window to release
     * \return  Returns true if succeeded to release the window and returns false if the window is not bound.
     **/   
    bool releaseWindow(MdiChild& mdiChild) override;
    
//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Sets up the filter for the log model.
     *          The method sets the scope ID, session IDs, instance IDs, and priority bits to filter log messages.
     * \param   logModel    The pointer to the logging source model to filter.
     * \param   scopeId     The ID of the scope to filter, pass 0 if there is no scope ID is set.
     * \param   sessionIds  The list of session IDs to filter.
     * \param   instanceIds The list of instance IDs to filter.
     * \param   priorityBits The priority bits to filter log messages.
     **/
    void setupFilter(LoggingModelBase* logModel, uint32_t scopeId, uint32_t sessionId, ITEM_ID instance);

    /**
     * \brief   Sets up the filter for the log model based on the given index.
     *          The method sets the scope ID, session IDs, instance IDs, and priority bits to filter log messages.
     * \param   logModel    The pointer to the logging source model to filter.
     * \param   index       The index in the source model to filter.
     **/
    void setupFilter(LoggingModelBase* logModel, const QModelIndex& index);

    /**
     * \brief   Reads the log the given row belongs to, keeping the call, the scope, the
     *          thread or the process that row came from.
     * \param   logModel    The pointer to the logging source model to read.
     * \param   index       The index in the source model to read from.
     * \param   mode        What of the log to keep.
     **/
    void analyzeAt(LoggingModelBase* logModel, const QModelIndex& index, ScopeLogViewerFilter::eDataFilter mode);

    /**
     * \brief   Reads exactly the given rows of the log, in the order the log holds them.
     * \param   logModel    The pointer to the logging source model to read.
     * \param   sourceRows  The rows of the source model to read.
     **/
    void analyzeRows(LoggingModelBase* logModel, const QList<int>& sourceRows);

    /**
     * \brief   Takes the given rows of the table out of the view. They come back when the
     *          reader asks for the hidden rows again, or when another log is read.
     * \param   rows    The rows to hide, in the coordinates of this window's table.
     **/
    void hideRows(const QList<int>& rows);

    /**
     * \brief   Shows or hides the child rows extensions place under the log rows. The current
     *          log row stays current.
     **/
    void setChildRowsShown(bool show);

    /**
     * \brief   Returns true if the table shows the child rows of the log rows.
     **/
    bool childRowsShown(void) const;

    //!< Returns true if the table has at least one selected or current row to copy.
    bool canCopySelection() const;

    //!< Copies the message text of the selected rows to the clipboard.
    void copySelection() const;

//////////////////////////////////////////////////////////////////////////
// Slots
//////////////////////////////////////////////////////////////////////////
private slots:

    /**
     * \brief   Opens the menu of the log table on the row under the pointer.
     * \param   pos     Where the menu was asked for, in the coordinates of the viewport.
     **/
    void onTableContextMenu(const QPoint& pos);

    /**
     * \brief   Triggered when the user clicks on a radio button to select the type of logs to filter and display.
     * \param   checked     True if the radio button is checked, false otherwise.
     * \param   radio       The type of radio button that was clicked.
     **/
    void onRadioChecked(bool checked, eRadioType radio);

    //<!< Triggered when the filter scope selection indexes are changed, updates the log table view.
    void onFilterChanged(const QModelIndex & indexStart, const QModelIndex& indexEnd);

    /**
     * \brief   Shows and select the log in the log view of specified entry in the output window.
     * \param   idxTarget   The index of entry in the  output window
     **/
    void onShowLog(const QModelIndex& idxTarget);

    /**
     * \brief   Shows the log of the next nearest scope of the currently selected log row in output window.
     *          If the currently selected row is invalid, it selects the first log entry in the output window.
     *          If the currently selected row is the last scope message entry, moves to the end and does nothing.
     **/
    void onShowNextLog();

    /**
     * \brief   Shows the log of the previous nearest scope of the currently selected log row in output window.
     *          If the currently selected row is invalid, it selects the last log entry in the output window.
     *          If the currently selected row is the first scope message entry, moves to the start and does nothing.
     **/
    void onShowPrevLog();

    /**
     * \brief   Folds the calls that carry nothing above information, or opens every call.
     * \param   checked  True to fold the quiet calls.
     **/
    void onAutoFoldToggled(bool checked);

    /**
     * \brief   Narrows the view to the rows worth reading, or shows every row again.
     * \param   checked  True to narrow the view.
     **/
    void onInterestingToggled(bool checked);

    /**
     * \brief   Switches the time column between the time of day and the time since the call
     *          the row belongs to was entered.
     * \param   checked  True to count from the entry of the call.
     **/
    void onRelativeTimeToggled(bool checked);

//////////////////////////////////////////////////////////////////////////
// Hidden calls
//////////////////////////////////////////////////////////////////////////
private:

    //!< Updates the viewport of the log table.
    inline void updateLogTable();

    /**
     * \brief   Keeps the leading column at the width of the call structure and gives every
     *          row the table draws now the height its message needs.
     **/
    void shapeLogTable();

    /**
     * \brief   Re-shapes the rows when the table changes size.
     **/
    bool eventFilter(QObject* watched, QEvent* event) override;

    /**
     * \brief   Updates the controls, enabling or disabling them based on the current state.
     * \param   selectSession   If true and output window has logs, the select log session will be selected.
     */
    inline void updateControls(bool selectSession);
    
    /**
     * \brief   Updates the enable state of the tool-buttons.
     * \param   rowCount    The number of log rows in the output window
     * \param   selIndex    The index of currently selected row.
     **/
    inline void updateToolbuttons(int rowCount, const QModelIndex& selIndex);

    //!< Returns the index of the selected element of the logs in the output window.
    //!< No log is selected if return value is invalid.
    inline QModelIndex getSelectedIndex() const;

    /**
     * \brief   Returns the index of the filter a table index shows. A child row answers its log row.
     **/
    QModelIndex filterIndex(const QModelIndex& tableIndex) const;

    //!< Returns the rows of the table the reader selected, or the current row when
    //!< nothing is selected. The rows are rows of the table, child rows included.
    QList<int> selectedRows(void) const;

    //!< Puts the given rows of the table on the clipboard, each with the lines under it,
    //!< indented. One column when @p messageOnly.
    void copyRows(const QList<int>& rows, bool messageOnly) const;

private:

    //!< Creates the table and the controls above it.
    void setupWidgets(void);

    //!< Builds the fold, the interesting-only and the relative-time controls beside the radios.
    void setupCallControls(void);

    //!< Draws the fold and the interesting-only controls for what the filter currently holds.
    void refreshCallControls(void);

    /**
     * \brief   Takes the chosen slow-call threshold and applies it if the view is narrowed.
     * \param   slowUs  How long a call must run to count as slow, in microseconds. Zero keeps
     *                  no call for its duration alone.
     **/
    void onSlowStepChosen(uint32_t slowUs);

    //!< Writes the chosen threshold into the tool tip of the interesting-only control.
    void refreshSlowTip(void);

    //!< Returns the pointer to the table view control.
    inline LogTableView* ctrlTable() const;

    //!< Returns the pointer to the "show logs of the session" radio button control.
    inline QRadioButton* ctrlRadioSession() const;

    //!< Returns the pointer to the "show the session logs and sub-logs of the nested methods calls" radio button control.
    inline QRadioButton* ctrlRadioSublogs() const;

    //!< Returns the pointer to the "show all logs of the scope" check box control.
    inline QRadioButton* ctrlRadioScope() const;

    //!< Returns the pointer to the "show all logs of the thread" radio button control.
    inline QRadioButton* ctrlRadioThread() const;

    //!< Returns the pointer to the "show all logs of the process" radio button control.
    inline QRadioButton* ctrlRadioProcess() const;
    
    //!< The read-only edit control to display scope run duration since scope message has been activated.
    inline QLineEdit* ctrlDuration() const;

    //!< The tool button to show the logs of the selected entry in the log view window.
    inline QToolButton* ctrlLogShow() const;

    //!< The tool button to show the first log of the activated scope in the output window.
    inline QToolButton* ctrlScopeBegin() const;

    //!< The tool button to show the last log of the activated scope in the output window.
    inline QToolButton* ctrlScopeEnd() const;

    //!< The tool button to show the log of the next scope in the output window.
    inline QToolButton* ctrlScopeNext() const;

    //!< The tool button to show the log of the previous scope in the output window.
    inline QToolButton* ctrlScopePrev() const;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    QLayout*                mToolRow;   //!< The controls above the table, wrapped when the window is narrow.
    LogTableView*           mTable;     //!< The rows of the call.
    QLineEdit*              mDuration;  //!< The time the call took.
    QToolButton*            mShowNext;  //!< Shows the next log.
    QToolButton*            mShowPrev;  //!< Shows the previous log.
    QToolButton*            mShowEnd;   //!< Shows the end of the scope.
    QToolButton*            mShowBegin; //!< Shows the begin of the scope.
    QToolButton*            mShowLog;   //!< Shows the selected log in the log window.
    QRadioButton*           mSession;   //!< Shows the session.
    QRadioButton*           mSublogs;   //!< Shows the session with the nested calls.
    QRadioButton*           mScope;     //!< Shows all logs of the scope.
    QRadioButton*           mThread;    //!< Shows all logs of the thread.
    QRadioButton*           mProcess;   //!< Shows all logs of the process.
    ScopeLogViewerFilter*   mFilter;    //!< The filter for scope logs.
    LogFlatRowsModel*       mFlat;      //!< The rows the table draws: the filtered log rows with their child rows.
    LoggingModelBase*       mLogModel;  //<!< The pointer to the logging model, can be nullptr.
    ScopeOutputDelegate*    mStructure; //!< Draws the calls beside the rows and takes the fold clicks.
    QToolButton*            mToolFold;  //!< Folds the calls that carry nothing above information.
    QToolButton*            mToolPick;  //!< Narrows the view to the rows worth reading.
    QToolButton*            mToolClock; //!< Counts the time column from the entry of the call.
    QMenu*                  mSlowMenu;  //!< Chooses how long a call must run to count as slow.
    uint32_t                mSlowUs;    //!< How long a call must run to count as slow, in microseconds.
};

#endif  // LUSAN_VIEW_LOG_SCOPEOUTPUTVIEWER_HPP
