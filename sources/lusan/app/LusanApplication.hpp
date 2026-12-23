#ifndef LUSAN_APP_LUSANAPPLICATION_HPP
#define LUSAN_APP_LUSANAPPLICATION_HPP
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
 *  \file        lusan/app/LusanApplication.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application object for managing GUI-related functionality.
 *
 ************************************************************************/

#include <QApplication>
#include <QStringList>
#include "lusan/data/common/OptionsManager.hpp"

class LogCollectorClient;
class MdiMainWindow;

/**
 * \class   LusanApplication
 * \brief   Represents the main application object for managing GUI-related functionality.
 **/
class LusanApplication : public QApplication
{
    Q_OBJECT
//////////////////////////////////////////////////////////////////////////
// Types and constants
//////////////////////////////////////////////////////////////////////////
public:
    static const QStringList     ExternalExts;  //!< The list of external file extensions.
    static const QStringList     InternalExts;  //!< The list of internal file extensions.
    
//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Constructor.
     * \param   argc    The number of command-line arguments.
     * \param   argv    The array of command-line arguments.
     **/
    LusanApplication(int& argc, char** argv);

    /**
     * \brief   Destructor.
     **/
    virtual ~LusanApplication();

    /**
     * \brief   Returns the full paths of the existing files in the command line of the application.
     * \param   arguments   The command line, the name of the program first.
     **/
    static QStringList filesToOpen(const QStringList& arguments);

    /**
     * \brief   Returns the files the application was asked to open and has not opened yet.
     **/
    inline const QStringList& getPendingFiles() const;

protected:
    /**
     * \brief   Opens the files the system asks for, such as a double click on a document on macOS.
     **/
    bool event(QEvent* event) override;

private:
    //!< Opens the files the application was asked to open. Without a main window they wait for it.
    void openPendingFiles();
    
//////////////////////////////////////////////////////////////////////////
// Static methods
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Gets the singleton instance of the application.
     * \return  Reference to the LusanApplication instance.
     **/
    static LusanApplication& getApplication();
    
    /**
     * \brief   Gets the options manager.
     * \return  Reference to the OptionsManager instance.
     **/
    static OptionsManager& getOptions();
    
    /**
     * \brief   Gets the active workspace.
     * \return  The active WorkspaceEntry.
     **/
    static WorkspaceEntry getActiveWorkspace();
    
    /**
     * \brief   Checks if the application is initialized.
     * \return  True if the application is initialized, false otherwise.
     **/
    static bool isInitialized();

    /**
     * \brief   Returns the list of supported file extensions.
     * \return  The list of supported file extensions.
     **/
    static QStringList getSupportedFileExtensions();

    /**
     * \brief   Returns the list of external file extensions.
     * \return  The list of external file extensions.
     **/
    static QStringList getExternalFileExtensions();

    /**
     * \brief   Returns the list of internal file extensions.
     * \return  The list of internal file extensions.
     **/
    static QStringList getInternalFileExtensions();

    /**
     * \brief   Builds a single "<label> (*.a *.b ...)" filter string from the given extensions.
     *          An editor that may only see part of a category names its own extensions instead
     *          of dumping the whole list into a browse dialog.
     **/
    static QString buildFileFilter(const QString& label, const QStringList& extensions);

    /**
     * \brief   Returns the list of workspace directories.
     * \return  The list of workspace directories.
     **/
    static QStringList getWorkspaceDirectories();

    /**
     * \brief   Returns the workspace root directory.
     **/
    static QString getWorkspaceRoot();

    /**
     * \brief   Returns the workspace sources directory.
     **/
    static QString getWorkspaceSources();

    /**
     * \brief   Returns the workspace includes directory.
     **/
    static QString getWorkspaceIncludes();

    /**
     * \brief   Returns the workspace delivery directory.
     **/
    static QString getWorkspaceDelivery();

    /**
     * \brief   Returns the directory of workspace to save log files.
     **/
    static QString getWorkspaceLogs();

    /**
     * \brief   Returns the instance of the log observer client.
     **/
    static LogCollectorClient& getLogCollectorClient();
    
    /**
     * \brief   Returns the main window of the application.
     **/
    static MdiMainWindow* getMainWindow();

    /**
     * \brief   Call to restart the application by creating new workspace
     **/
    static void newWorkspace();

    /**
     * \brief   Ends the current session and starts it again on the given workspace. The open
     *          documents are offered for saving, the logging sources are released, and the
     *          main window is created again on the new workspace.
     * \param   workspaceRoot   The root directory of the workspace to switch to.
     * \return  True if the session state matches the request when the call returns. False if
     *          the workspace is unknown, its root is gone, or a document refused to close.
     * \note    On success the main window is scheduled for destruction. The caller must not
     *          touch any window object after the call.
     **/
    static bool switchWorkspace(const QString& workspaceRoot);

    /**
     * \brief   Applies configured application theme from options.
     **/
    static void applyConfiguredTheme();

    /**
     * \brief   Checks if the given path is a valid workspace path.
     * \param   path    The path to check.
     * \return  True if the path is a valid workspace path, false otherwise.
     **/
    static bool isWorkpacePath(const QString & path);
    
//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Starts the application and initializes the main window.
     * \return  The exit code of the application.
     **/
    int runApplication();

signals:
/************************************************************************
 * Signals
 ************************************************************************/
    /**
     * \brief   Signal emitted when the application is up and running, and ready to operate.
     **/
    void signalApplicationRunning();

private:

    /**
     * \brief   Starts the workspace setup dialog to select or create a workspace.
     * \param   enableDefault  Flag to indicate if it is enabled to start by default workspace.
     * \return  The selected or created WorkspaceEntry.
     **/
    WorkspaceEntry startupWorkspace(bool enableDefault);

    /**
     * \brief   Starts the main window with the current workspace.
     * \param   curWorkspace   The current workspace entry to be used.
     * \return  The exit code of the application.
     **/
    int startupMainWindow(const WorkspaceEntry & curWorkspace);

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    static LusanApplication *   theApp;         //!< The singleton instance of the application.
    MdiMainWindow*              mMainWindow;    //!< Main window;
    QStringList                 mPendingFiles;  //!< The files to open in the main window.
    OptionsManager              mOptions;       //!< The options manager.
    bool                        mIsRestarting;  //!< Flag to indicate if the application is restarting.
    bool                        mDefaultEnabled;//!< Flag to indicate if the default workspace is enabled.
    QString                     mSwitchRoot;    //!< The root of the workspace to activate on restart. Empty if none is requested.
};

inline const QStringList& LusanApplication::getPendingFiles() const
{
    return mPendingFiles;
}

#endif // LUSAN_APP_LUSANAPPLICATION_HPP
