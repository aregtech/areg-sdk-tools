#ifndef LUSAN_VIEW_LOG_OFFLINELOGVIEWER_HPP
#define LUSAN_VIEW_LOG_OFFLINELOGVIEWER_HPP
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
 *  \file        lusan/view/log/OfflineLogViewer.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, offline log viewer widget.
 *
 ************************************************************************/

#include "lusan/view/log/LogViewerBase.hpp"
#include "lusan/model/log/LogSearchModel.hpp"

/************************************************************************
 * Dependencies
 ************************************************************************/
class QWidget;
class LiveLogViewer;
class MdiMainWindow;

/**
 * \brief   Offline log viewer MDI window for viewing log files (.sqlog)
 **/
class OfflineLogViewer : public LogViewerBase
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constructor
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Constructor.
     * \param   wndMain    The main window of the application.
     * \param   parent     The parent widget.
     **/
    explicit OfflineLogViewer(MdiMainWindow *wndMain, QWidget *parent = nullptr);

    /**
     * \brief   Constructor to use to make a copy of data from the live log viewer.
     * \param   wndMain    The main window of the application.
     * \param   liveLogs   The live log viewer object to copy data from.
     * \param   parent     The parent widget.
     **/
    explicit OfflineLogViewer(MdiMainWindow* wndMain, LiveLogViewer & liveLogs, QWidget* parent = nullptr);

    virtual ~OfflineLogViewer();

/************************************************************************
 * MdiChild overrides
 ************************************************************************/
    /**
     * \brief   Returns the title of the window: that the logs are offline, and the name of the log file.
     **/
    QString userFriendlyCurrentFile() override;

protected:

    /**
     * \brief   Called when the MDI child window is closed.
     * \param   isActive    Indicates whether the window is active or not.
     **/
    void onWindowClosing(bool isActive) override;

    /**
     * \brief   Called when the MDI child window is activated.
     *          This method can be overridden to handle window activation events.
     **/
    void onWindowActivated() override;

//////////////////////////////////////////////////////////////////////////
// Slots.
//////////////////////////////////////////////////////////////////////////
private slots:

    /**
     * \brief   Slot, triggered when database is successfully opened.
     **/
    void onDatabaseOpened(const QString& dbPath);

    /**
     * \brief   Slot, triggered when database is closed.
     **/
    void onDatabaseClosed(const QString& dbPath);

    /**
     * \brief   Slot, triggered when the reload button is clicked. It reads the archive
     *          again and drops every filter.
     **/
    void onReloadClicked();

    /**
     * \brief   Slot, triggered when the close button is clicked.
     **/
    void onCloseClicked();

private:
    /**
     * \brief   Draws the time the loaded archive covers in the session bar.
     **/
    void updateSpan();
    
    /**
     * \brief   Sets up or clears the offline log viewer signals.
     * \param   doSetup     If true, sets up the signals. Otherwise, clears the signal.
     **/
    void setupSignals(bool doSetup);

    /**
     * \brief   Cleans up resources used by the offline log viewer.
     *          This method is called when the viewer is closed or no longer needed.
     **/
    void cleanResources();
    
//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    bool    mReleased;  //!< True once the widgets and the models of this window are released.
};

#endif // LUSAN_VIEW_LOG_OFFLINELOGVIEWER_HPP
