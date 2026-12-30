#ifndef LUSAN_VIEW_LOG_LOGVIEWER_HPP
#define LUSAN_VIEW_LOG_LOGVIEWER_HPP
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
 *  \copyright   © 2023-2026 Aregtech (Artak Avetyan).
 *  \file        lusan/view/log/LiveLogViewer.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, log view widget.
 *
 ************************************************************************/

#include "lusan/common/NELusanCommon.hpp"
#include "lusan/view/log/LogViewerBase.hpp"

/************************************************************************
 * Dependencies
 ************************************************************************/
class QTimer;
class QToolButton;
class QWidget;
class MdiMainWindow;

/**
 * \brief   Log viewer MDI window
 **/
class LiveLogViewer : public LogViewerBase
{
    Q_OBJECT

private:

    static const QString    _tooltipPauseLogging;   //!< Tooltip for the Pause logging button.
    static const QString    _tooltipResumeLogging;  //!< Tooltip for the Resume logging button.
    static const QString    _tooltipStopLogging;    //!< Tooltip for the Stop logging button.
    static const QString    _tooltipRestartLogging; //!< Tooltip for the Restart logging button.

    static constexpr int    FOLLOW_SCROLL_MS    { 30 }; //!< The longest wait before the table follows the newest rows.
    static constexpr int    SAVE_CHECK_MS       { 1000 };//!< How often the window checks that the log file keeps up.

public:
    /**
     * \brief   Returns the file extension of the service interface document.
     **/
    static const QString& fileExtension();

    /**
     * \brief   Returns the file name of the log viewer.
     *          The file name is generated based on the current date and time.
     **/
    static QString generateFileName();

//////////////////////////////////////////////////////////////////////////
// Constructor
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Constructor.
     * \param   wndMain    The main window of the application.
     * \param   parent     The parent widget.
     **/
    explicit LiveLogViewer(MdiMainWindow *wndMain, QWidget *parent = nullptr);
    
    virtual ~LiveLogViewer();

//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Called when lusan application is connected to the logging service.
     * \param   isConnected     Flag, indicating that whether the service is connected or disconnected.
     * \param   address         The address of the connected logging service
     * \param   port            The TCP port number of the connected logging service.
     * \param   dbPath          The path to the logging database.
     **/
    void logServiceConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath);

    /**
     * \brief   Called when the log database is created.
     **/
    void logDatabaseCreated(const QString& dbPath);

    /**
     * \brief   Returns true if application is connected to the logging service.
     **/
    bool isServiceConnected() const;

    /**
     * \brief   Returns true if the window is connected to a log collector.
     **/
    bool isSourceReady() const override;

    /**
     * \brief   Called to check whether log viewer has log entries.
     **/
    bool isEmpty() const;

    /**
     * \brief   Called to detach the log viewer and stop receiving messages.
     **/
    void detachLiveLog();

    /**
     * \brief   Returns the database path of the live logs database.
     **/
    QString getDatabasePath() const;

    /**
     * \brief   Shows in the tab that the logs are live, and the name of the log file.
     **/
    void updateWindowTitle();

/************************************************************************
 * MdiChild overrides
 ************************************************************************/
public:
    /**
     * \brief   Returns the title of the window: that the logs are live, and the name of the log file.
     **/
    QString userFriendlyCurrentFile() override;

protected:

    /**
     * \brief   Called when the MDI child window is closed.
     * \param   isActive    Indicates whether the window is active or not.
     **/
    void onWindowClosing(bool isActive) override;

    /**
     * \brief   Slot. which triggered when the selection in the log scopes navigation is changed.
     **/
    void onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous) override;
    
//////////////////////////////////////////////////////////////////////////
// Slots.
//////////////////////////////////////////////////////////////////////////
private slots:

    /**
     * \brief   Triggered when new entry is inserted in the table
     **/
    void onRowsInserted(const QModelIndex &parent, int first, int last);

    /**
     * \brief   Slot, triggered when Pause / Resume toolbutton is clicked.
     * \param   checked     If true, requested to pause. If false, requested to resume.
     **/
    void onPauseClicked(bool checked);

    /**
     * \brief   Slot, triggered when Stop / Restart toolbutton is clicked.
     *          When stops, closes log database.
     *          When restarts, creates new database.
     * \param   checked     If true, requested to stop. If false, requested to restart logging.
     **/
    void onStopClicked(bool checked);

    /**
     * \brief   Slot, triggered when Clear logging window button is clicked.
     **/
    void onClearClicked();

    /**
     * \brief   Slot, triggered when received logs were not added to the window.
     * \param   count   The number of logs left out.
     **/
    void onLogsSkipped(uint32_t count);

    /**
     * \brief   Slot, triggered once a second while connected. Tells when the log file drops logs.
     **/
    void onCheckSaveQueue();

protected:
    /**
     * \brief   Reads more rows of the log file when the reader turns the wheel at an edge of
     *          the parked table.
     **/
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    //!< Returns Pause / Resume toolbutton
    QToolButton* ctrlPause();

    //!< Returns Stop / Restart toolbutton
    QToolButton* ctrlStop();

    //!< Returns Clear logs toolbutton
    QToolButton* ctrlClear();

    /**
     * \brief   Resets the order of the columns.
     **/
    void resetColumnOrder();

    /**
     * \brief   Updates the tool-buttons based on the current state of logging.
     * \param   isPaused    If true, logging is paused. Show resume button.
     * \param   isStopped   If true, logging is stopped. Show restart button.
     **/
    void updateToolbuttons(bool isPaused, bool isStopped);

    /**
     * \brief   Call to connect or disconnect the signals of the logging model and UI controls.
     * \param   doSetup     If true, connects the signals; if false, disconnects the signals.
     **/
    void setupSignals(bool doSetup);

    /**
     * \brief   Cleans up resources used by the offline log viewer.
     *          This method is called when the viewer is closed or no longer needed.
     **/
    void cleanResources();

    /**
     * \brief   Parks the window when the table stops following, and gives it the newest logs
     *          when it follows again.
     * \param   following   True when the table keeps the newest row in sight.
     **/
    void _followingChanged(bool following);

    /**
     * \brief   Tells how many logs arrived while the table does not follow them.
     * \param   count   The number of logs, 0 to hide the notice.
     **/
    void _newLogs(uint32_t count);

    /**
     * \brief   Reads more rows when the parked table stands at an edge after a scroll of the reader.
     *          At the newest row the table follows the logs again.
     * \param   up      True for the top edge, false for the bottom edge.
     **/
    void _scrolledToEdge(bool up);

    /**
     * \brief   Reads rows of the log file before or after the rows of the parked window, until a
     *          screen of rows is added or the file has no more. The rows on screen stay in place.
     * \param   earlier True to read the rows before, false the rows after.
     **/
    void _readEdgeRows(bool earlier);
    
//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    bool        mReleased;      //!< True once the widgets and the models of this window are released.
    QTimer*     mFollowTimer;   //!< Scrolls to the newest row once for all rows inserted while it waits.
    QTimer*     mSaveTimer;     //!< Checks once a second whether the log file drops logs.
    uint64_t    mSkippedLogs;   //!< The received logs not added to the window since it was cleared.
    uint64_t    mDroppedLogs;   //!< The dropped logs the window reported last.
    bool        mUserScroll;    //!< True between a scroll of the reader and the move it makes.
    bool        mReadingEdge;   //!< True while rows are read at an edge of the parked window.
};

#endif // LUSAN_VIEW_LOG_LIVELOGVIEWER_HPP
