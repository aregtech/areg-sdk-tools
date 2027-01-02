#ifndef LUSAN_VIEW_COMMON_MDIMAINWINDOW_HPP
#define LUSAN_VIEW_COMMON_MDIMAINWINDOW_HPP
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
 *  \file        lusan/view/common/MdiMainWindow.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application MdiMainWindow setup.
 *
 ************************************************************************/

#include <QMainWindow>
#include <QAction>
#include <QHash>
#include <QList>
#include <QPointer>
#include <QSize>

#include "lusan/data/common/WorkspaceWatcher.hpp"
#include "lusan/view/common/MdiArea.hpp"
#include "lusan/view/common/NaviFileSystem.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/common/OutputDock.hpp"

/************************************************************************
 * Dependencies
 ************************************************************************/
class MdiChild;
class ServiceInterface;
class StateMachine;
class DataTypeDocument;
class SMDesign;
class LiveLogsModel;
class NaviFileSystem;
class NaviFsmToolbar;
class NaviDesignPanel;
class LiveLogViewer;
class OfflineLogViewer;
class ScopeOutputViewer;
class SourceViewer;

QT_BEGIN_NAMESPACE
class QActionGroup;
class QDockWidget;
class QLabel;
class QListView;
class QMdiArea;
class QMdiSubWindow;
class QMenu;
class QSplitter;
class QTabWidget;
class QToolBar;
class QTreeView;
QT_END_NAMESPACE

namespace ads
{
    class CDockManager;
    class CDockWidget;
    class CDockAreaWidget;
}

/**
 * \brief   The main window class for the Lusan application.
 *          This class manages the main window of the Lusan application,
 *          providing functionalities for file operations, editing, and
 *          window management within a Multiple Document Interface (MDI).
 **/
class MdiMainWindow : public QMainWindow
{
    friend class MdiChild;
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Public types
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   The three movable State Machine design widgets.
     **/
    enum class eDesignWidget
    {
          Toolbar       = 0     //!< The drawing toolbar.
        , Properties    = 1     //!< The Properties panel.
        , Outline       = 2     //!< The Outline panel.
    };

    /**
     * \brief   Where a design widget currently lives. The Design page and Navigation Window
     *          homes are mutually exclusive; a widget can also be hidden from both.
     **/
    enum class eDesignPlace
    {
          Hidden        = 0     //!< Not shown anywhere.
        , InDesign      = 1     //!< Docked inside the active FSM Design page.
        , InNavigation  = 2     //!< Hosted as a tab in the Navigation Window.
    };

//////////////////////////////////////////////////////////////////////////
// Hidden static methods.
//////////////////////////////////////////////////////////////////////////
private:
    
    //!< Returns the filters to display when opening service interface files.
    inline static QString _filterServiceFiles();

    //!< Returns the filters to display when opening state machine files.
    inline static QString _filterStateMachineFiles();
    
    //!< Returns the filter to display when opening log database files.
    inline static QString _filterLoggingFiles();
    
//////////////////////////////////////////////////////////////////////////
// Public methods
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief  Constructor for MdiMainWindow.
     **/
    MdiMainWindow();

    /**
     * \brief  Destroys the document and log windows before the docks they use.
     **/
    virtual ~MdiMainWindow();

    /**
     * \brief   Returns the rich text of the About box: the edition, the build information, the
     *          lines of the extensions and the document formats in use.
     **/
    static QString aboutText();

    /**
     * \brief   Opens a file.
     * \param   fileName    The name of the file to open.
     * \return  True if the file was successfully opened, false otherwise.
     **/
    bool openFile(const QString& fileName);

    /**
     * \brief   Opens a state machine document as a read-only view, the way a host opens the
     *          machine one of its states imports. A document that is already open keeps whatever
     *          window it has -- the user's own document is never demoted to read-only.
     * \param   filePath    The absolute path of the `.fsml` document.
     * \param   origin      Where the view was opened from, shown in the document's breadcrumb.
     * \return  True when a window for the document is on screen.
     **/
    bool openStateMachineReadOnly(const QString& filePath, const QString& origin);

    /**
     * \brief   Shows a window of an extension as a tab beside the documents and makes it active.
     *          The window has no file: nothing is saved, watched or reopened for it.
     * \param   view    A new window of the type MdiToolView. The main window takes it over.
     * \param   title   The text of the tab. It is changed later with `setWindowTitle` of the view.
     * \param   icon    The icon of the tab.
     **/
    void showToolView(MdiChild& view, const QString& title, const QIcon& icon);

    /**
     * \brief   Call to notify the main window that application is connected to log collector service and is ready to receive log messages.
     * \param   isConnected     True if connected, false if disconnected.
     * \param   address         The IP address of the log collector service.
     * \param   port            The TCP port number of the log collector service.
     * \param   dbPath          The path to the database file, if any. If empty, no database is used.
     **/
    void logCollecttorConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath);

    /**
     * \brief   Call to notify the main window that the database is created.
     * \param   dbPath    The path to the database file.
     **/
    void logDatabaseCreated(const QString& dbPath);

    /**
     * \brief   Sets the workspace root directory.
     * \param   workspace    The path to the workspace root.
     **/
    inline void setWorkspaceRoot(const QString& workspace);

    /**
     * \brief   Gets the workspace root directory.
     * \return  The path to the workspace root.
     **/
    inline const QString& getWorkspaceRoot() const;

    /**
     * \brief   Returns the last file opened or saved.
     **/
    inline const QString getLastFile() const;

    /**
     * \brief   Sets the last file opened or saved.
     * \param   lastFile    The last file opened or saved.
     **/
    inline void setLastFile(const QString& lastFile);

    /**
     * \brief   Returns a pointer to the live log viewer window.
     *          Returns nullptr if does not receive logs in live mode.
     **/
    inline LiveLogViewer* getLiveLogViewer() const;

    /**
     * \brief   Returns the active MDI child window.
     **/
    inline MdiChild* getActiveWindow() const;

    /**
     * \brief   Call to show the options dialog with active log setting page.
     * \param   address        The IP address of the log collector service.
     * \param   hostName       The host name of the log collector service. Can be same as `address`.
     * \param   port           The TCP port number of the log collector service.
     * \param   logFile        The name of the log file.
     * \param   logLocation    The directory where the log file is stored.
     * \return  The result of the dialog, 0 if canceled, 1 if OK pressed.
     **/
    int showOptionPageLogging(const QString& address, const QString& hostName, uint16_t port, const QString& logFile, const QString& logLocation);

    /**
     * \brief   Opens the navigation panel if it was closed and brings the given navigator up.
     * \param   navi    The navigator to show.
     **/
    void showNaviPanel(NavigationDock::eNaviWindow navi);

    /**
     * \brief   Opens the options dialog on the workspace page.
     * \return  The exit code of the dialog.
     **/
    int showOptionPageWorkspace();

    /**
     * \brief   The File menu action that creates a new workspace. Trigger it to run the same
     *          command from another control.
     **/
    inline QAction& actionNewWorkspace();

    /**
     * \brief   Moves one State Machine design widget (toolbar / Properties / Outline) to the
     *          requested home and re-syncs everything. Setting a widget to the
     *          Design page or the Navigation Window automatically clears the other home; the
     *          menu check marks and the active Design page follow.
     **/
    void setDesignWidgetPlacement(MdiMainWindow::eDesignWidget widget, MdiMainWindow::eDesignPlace place);

    /**
     * \brief   The current home of the given design widget.
     **/
    MdiMainWindow::eDesignPlace designWidgetPlacement(MdiMainWindow::eDesignWidget widget) const;

    /**
     * \brief   Re-applies the current design-widget placement to the active document: shows or
     *          hides each widget's Design-page dock and binds or empties its Navigation Window
     *          host, so the widgets are populated only while the FSM Design page is current.
     *          Called on document / inner-tab activation and after a placement change.
     **/
    void syncDesignWidgets();

    /**
     * \brief   Hands the files of the open documents inside the workspace, and the folders that
     *          hold them, to the workspace watcher. Needed on the platforms that do not watch a
     *          whole subtree.
     **/
    void refreshDocumentWatch();

    /**
     * \brief   Re-reads a document from its file by closing its window and opening the file
     *          again. Whatever the editor held is dropped -- reloading is the caller's answer to
     *          the file having changed underneath it.
     **/
    bool reopenDocument(MdiChild& child);

    /**
     * \brief   The active document's Design page, or nullptr unless a State Machine window is
     *          active and its Design page is already built (it is never force-built for a menu).
     **/
    SMDesign* activeDesignPage() const;

    /**
     * \brief   Opens the output window and brings its Validation tab forward. \p step is 0 to
     *          only show it, +1 for the next finding (F8), -1 for the previous (Shift+F8).
     **/
    void showValidationOutput(int step);

    /**
     * \brief   Re-applies a sane size to a dock that was just dragged back into the window.
     *          A floating dock is usually far larger than the strip it occupied, and ADS keeps
     *          that size on re-docking, so the dock lands taking most of the window. The docked
     *          extent along the docking axis becomes min(size it had while floating, the
     *          standard extent for that side); the cross axis takes all the room there is.
     * \param   dock            The dock that has just been docked.
     * \param   floatingSize    The size it had while floating.
     **/
    void restoreDockedSize(ads::CDockWidget* dock, const QSize& floatingSize);

    /**
     * \brief   Tracks a dock's floating size so restoreDockedSize() has something to clamp.
     **/
    void watchDockFloating(ads::CDockWidget* dock);

    /**
     * \brief   Returns the splitter a docked dock shares its space in, or nullptr if it is
     *          floating or shares its space with nothing.
     **/
    QSplitter* splitterOf(ads::CDockWidget* dock) const;

    /**
     * \brief   Gives a docked dock the height or the width, whichever its splitter shares out.
     *          The others share the rest in the proportion they had.
     **/
    void setDockedExtent(ads::CDockWidget* dock, int wanted);

    /**
     * \brief   Sets the minimum height of the central dock area to what the editor area needs,
     *          so no dock can squeeze the editor area past the page tabs of its windows.
     **/
    void updateEditorMinimum(void);

    /**
     * \brief   Displays the dialog to pen log database files. Loads files and returns the path of the opened database.
     **/
    QString openLogFile();

    /**
     * \brief   Called to setup live logging models.
     **/
    LiveLogsModel* setupLiveLogging();

    /**
     * \brief   Returns the live logging model.
     **/
    LiveLogsModel* getLiveLogging() const;

    /**
     * \brief   Returns the File System navigation window.
     **/
    NaviFileSystem& getNaviFileSystem();

    /**
     * \brief   Returns the watcher of the workspace directories.
     **/
    inline WorkspaceWatcher& getWorkspaceWatcher();

    /**
     * \brief   Returns the Live Logging Scopes Navigation window.
     **/
    NaviLiveLogsScopes& getNaviLiveScopes();

    /**
     * \brief   Returns the Offline Logging Scopes Navigation window.
     **/
    NaviOfflineLogsScopes& getNaviOfflineScopes();

    /**
     * \brief   Opens the Output Window and brings the tab of the given page forward.
     * \param   page        The page of a tab of the Output Window.
     * \param   minHeight   A docked Output Window that is lower grows to this height, but to no
     *                      more than half of the height it shares with the documents.
     **/
    void showOutputPage(QWidget& page, int minHeight = 0);

    /**
     * \brief   Returns the Output Window for scopes logs.
     **/
    ScopeOutputViewer& getOutputScopeLogs();

    /**
     * \brief   Sets the tooltip text for the tab bar of the given MDI sub-window.
     * \param   subWindow   The MDI sub-window to set the tooltip for.
     * \param   tooltip     The tooltip text to set.
     **/
    void setTabBarTooltip(QMdiSubWindow* subWindow, const QString& tooltip);
    
//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:

/************************************************************************
 * Signals
 ************************************************************************/

    /**
     * \brief   The signal triggered when the MDI child window is closed.
     * \param   mdiChild    The MDI child window that is closed.
     **/
    void signalMdiWindowClosed(MdiChild* child);

    /**
     * \brief   The signal triggered when the MDI child window is created.
     * \param   mdiChild    The MDI child window that is created.
     **/
    void signalMdiWindowCreated(MdiChild* child);

    /**
     * \brief   The signal triggered when another MDI child window becomes the active one.
     * \param   child   The active MDI child window, or nullptr if no window is active.
     **/
    void signalMdiWindowActivated(MdiChild* child);

    /**
     * \brief   The signal triggered when the options dialog is opened.
     **/
    void signalOptionsOpening();

    /**
     * \brief   The signal triggered when the options dialog is applied.
     **/
    void signalOptionsApplied();

    /**
     * \brief   The signal triggered when the options dialog is closed.
     * \param   OKpressed   True if OK button was pressed, false if Cancel button was pressed.
     **/
    void signalOptionsClosed(bool OKpressed);

    /**
     * \brief   The signal triggered when the main window is about to close.
     *          This signal is used to notify other components that the main window is closing.
     **/
    void signalMainwindowClosing();

    /**
     * \brief   The signal triggered when a new live log file is created.
     **/
    void signalNewLiveLog();

    /**
     * \brief   The signal triggered when to open offline log file.
     **/
    void signalOpenOfflineLog();
    
//////////////////////////////////////////////////////////////////////////
// protected methods
//////////////////////////////////////////////////////////////////////////
protected:
    /**
     * \brief   Handles the close event.
     * \param   event   The close event.
     **/
    void closeEvent(QCloseEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Slots
//////////////////////////////////////////////////////////////////////////
private slots:
    /**
     * \brief   Slot for creating a new SI file.
     **/
    void onFileNewSI();

    /**
     * \brief   Slot for creating a new FSM file.
     **/
    void onFileNewFSM();

    /**
     * \brief   Creates a new, empty data type document and shows it.
     **/
    void onFileNewDT();

    /**
     * \brief   Slot for creating a new log file.
     **/
    void onFileNewLiveLog();

    /**
     * \brief   Slot for saving the current file.
     **/
    void onFileSave();

    /**
     * \brief   Slot for saving the current file with a new name.
     **/
    void onFileSaveAs();

    /**
     * \brief   Slot for opening a file.
     **/
    void onFileOpen();

    /**
     * \brief   Slot for exiting the application.
     **/
    void onFileExit();

    /**
     * \brief   Slot for opening a recent file.
     **/
    void onFileOpenRecent();

    /**
     * \brief   Slot for cutting text.
     **/
    void onEditCut();

    /**
     * \brief   Slot for copying text.
     **/
    void onEditCopy();

    /**
     * \brief   Slot for pasting text.
     **/
    void onEditPaste();

    /**
     * \brief   Slot forwarding Undo/Redo to the active MDI child's document.
     **/
    void onEditUndo();
    void onEditRedo();

    /**
     * \brief   Slots forwarding Find (Ctrl+F, F3, Shift+F3), problem stepping (F8, Shift+F8),
     *          where-used (Shift+F12), and Go to Declaration (F12) to the active MDI child.
     **/
    void onEditFind();
    void onEditFindNext();
    void onEditFindPrev();
    void onEditNextProblem();
    void onEditPrevProblem();
    void onEditWhereUsed();
    void onEditGotoDef();

    /**
     * \brief   Refreshes the check marks of the View menu's Navigation and Design Page submenus
     *          from the live dock / tab visibility and the current widget placement.
     **/
    void onShowMenuNavigation();

    /**
     * \brief   Rebuilds the View menu's Output submenu with the Output Window toggle and one
     *          entry per tab currently in the Output dock.
     **/
    void onShowMenuOutput();

    /**
     * \brief   Closes every open MDI sub-window except the currently active one.
     **/
    void onFileCloseOthers();

    /**
     * \brief   Applies (and persists) the FSM toolbar's toolbutton display style chosen in
     *          the View menu's Toolbutton Mode submenu.
     **/
    void onFsmToolbarStyle(QAction* action);

    /**
     * \brief   Rebuilds the Design menu from the active StateMachine window's Design page
     *          actions; shows a disabled placeholder when none is active/built (the Design
     *          page is never built eagerly).
     **/
    void onShowMenuDesign();

    /**
     * \brief   Slot for showing the tools options dialog.
     **/
    void onToolsOptions();

    /**
     * \brief   Slot for showing the about dialog.
     **/
    void onHelpAbout();

    /**
     * \brief   Opens the page of the triggered Help entry in the web browser.
     **/
    void onHelpOpenPage();

    /**
     * \brief   Updates the recent file actions.
     **/
    void onShowMenuRecent();

    /**
     * \brief   Fills the File menu's Workspaces submenu with the known workspaces.
     **/
    void onShowMenuWorkspaces();

    /**
     * \brief   Switches to the workspace named by the triggered submenu entry.
     **/
    void onSwitchWorkspace();

    /**
     * \brief   Updates the window menu.
     **/
    void onShowMenuWindow();

    /**
     * \brief   Updates checked state of theme menu entries.
     **/
    void onShowMenuTheme();

    /**
     * \brief   Applies and saves the theme selected in the view menu.
     * \param   action  The triggered theme menu action.
     **/
    void onThemeSelected(QAction* action);

    /**
     * \brief   Slot for handling the MDI child window closed event.
     * \param   mdiChild    The MDI child window that is closed.
     **/
    void onMdiChildClosed(MdiChild *mdiChild);

    /**
     * \brief   Slot for the paths the workspace watcher reports as changed. Checks the files of
     *          the open documents.
     * \param   paths   The changed paths.
     **/
    void onWorkspacePathsChanged(const QStringList& paths);

    /**
     * \brief   Slot for handling the MDI sub-window when it is activated.
     * \param   mdiSubWindow    The MDI sub-window that is activated.
     **/
    void onSubWindowActivated(QMdiSubWindow* mdiSubWindow);

    /**
     * \brief   Warms up SI-related caches and widgets to reduce first open latency.
     **/
    void onWarmupServiceInterface();

private:

    /**
     * \brief   Creates a new MDI child window.
     * \return  A pointer to the new MDI child window.
     **/
    MdiChild* createMdiChild(const QString& filePath = QString());

    /**
     * \brief   Creates a new Service Interface View.
     * \return  A pointer to the new Service Interface View.
     **/
    ServiceInterface* createServiceInterfaceView(const QString& filePath = QString());

    /**
     * \brief   Creates a new State Machine View.
     * \return  A pointer to the new State Machine View.
     **/
    StateMachine* createStateMachineView(const QString& filePath = QString());

    /**
     * \brief   Opens a data type document window, reading \p filePath when one is given.
     **/
    DataTypeDocument* createDataTypeView(const QString& filePath = QString());

    /**
     * \brief   Creates a new Log Viewer View.
     * \param   filePath   The path to the log file to view.
     * \return  A pointer to the new Log Viewer View.
     **/
    LiveLogViewer* createLogViewerView(const QString& filePath = QString());

    /**
     * \brief   Creates a new Offline Log Viewer View for .sqlog files.
     * \param   filePath   The path to the .sqlog file to view.
     * \param   cloneLive  If true, the data from live log viewer is cloned, otherwise a new instance is created.
     * \return  A pointer to the new Offline Log Viewer View.
     **/
    OfflineLogViewer* createOfflineLogViewer(const QString& filePath = QString(), bool cloneLive = false);

    /**
     * \brief   Creates a read-only viewer for a file Lusan has no editor for -- a C or C++
     *          source or header, or any other text file. This is the fallback of the extension
     *          dispatch, so it is also what refuses the files that are not text at all.
     * \param   filePath   The path to the file to show.
     * \return  A pointer to the new viewer, or nullptr when the file cannot be shown.
     **/
    SourceViewer* createSourceViewer(const QString& filePath);

    /**
     * \brief   Returns the file filter string, which contains the list of supported extensions.
     *          The string is used to open files supported by lusan application.
     **/
    const QString& fileFilters() const;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:
    enum { MaxRecentFiles = 5 };

    /**
     * \brief   Creates the actions for the main window.
     **/
    void _createActions();

    /**
     * \brief   Creates the menus for the main window.
     **/
    void _createMenus();

    /**
     * \brief   Creates the Help menu.
     **/
    void _createHelpMenu();

    /**
     * \brief   Adds a Help menu entry that opens a page in the web browser.
     * \param   text        The text of the entry.
     * \param   statusTip   The text shown in the status bar.
     * \param   address     The address of the page.
     * \return  The new entry, or nullptr if the address is empty and nothing is added.
     **/
    QAction* _addHelpPage(const QString& text, const QString& statusTip, const QString& address);

    /**
     * \brief   Creates the tool-bars for the main window.
     **/
    void _createToolBars();

    /**
     * \brief   Creates the status bar for the main window.
     **/
    void _createStatusBar();

    /**
     * \brief   Puts the format description of \p active on the status bar, or clears the
     *          indicator when the window edits no document format.
     * \param   active  The active child window, or nullptr when there is none.
     **/
    void _updateSchemaIndicator(MdiChild* active);

    /**
     * \brief   Updates Cut, Copy, and Paste enablement from the focused control or active child.
     **/
    void _updateEditActions();

    /**
     * \brief   Creates the dock windows for the main window.
     **/
    void _createDockWindows();

    /**
     * \brief   Opens (if closed) and raises the given ADS dock widget. Replaces the plain
     *          QWidget show()/raise() used before the navigation/output docks moved to ADS.
     **/
    void showDock(ads::CDockWidget* dock);

    /**
     * \brief   Runs the navigation dock area between its rail width and its full width, and
     *          takes the area title bar out of the way while only the rail is shown.
     **/
    void onNaviCollapsed(bool collapsed);

    /**
     * \brief   Gives the navigation dock area the requested width by moving the splitter, and
     *          hands what it gives up to the pane beside it.
     **/
    void applyNaviWidth(int width);

    /**
     * \brief   Creates the three Navigation Window host widgets (drawing toolbar, Properties,
     *          Outline stand-ins) owned by the main window and shown only while their widget
     *          is placed in the Navigation Window.
     **/
    void createDesignNavHosts();

    /**
     * \brief   Loads the persisted design-widget placements (default: all inside the Design
     *          page) into the placement members.
     **/
    void loadDesignPlacements();

    /**
     * \brief   Syncs the check marks of the six placement menu actions to the placement members.
     **/
    void updatePlacementActions();

    /**
     * \brief   Returns a modifiable reference to the placement member of the given widget.
     **/
    MdiMainWindow::eDesignPlace& placementRef(MdiMainWindow::eDesignWidget widget);

    /**
     * \brief   Returns the design widget that the given navigator hosts.
     **/
    static MdiMainWindow::eDesignWidget designWidgetOf(NavigationDock::eNaviWindow navi);

    /**
     * \brief   Creates the MDI area for managing sub-windows.
     **/
    void _createMdiArea();

    /**
     * \brief   Reads the settings for the main window.
     **/
    void readSettings();

    /**
     * \brief   Writes the settings for the main window.
     **/
    void writeSettings();

    /**
     * \brief   Loads a file.
     * \param   fileName    The name of the file to load.
     * \return  True if the file was successfully loaded, false otherwise.
     **/
    bool loadFile(const QString& fileName);

    /**
     * \brief   Checks if there are recent files.
     * \return  True if there are recent files, false otherwise.
     **/
    static bool hasRecentFiles();

    /**
     * \brief   Appends a file to the recent files list.
     * \param   fileName    The name of the file to append.
     **/
    void appendToRecentFiles(const QString& fileName);

    /**
     * \brief   Sets the visibility of the recent files.
     * \param   visible     True to make recent files visible, false otherwise.
     **/
    void setRecentFilesVisibility(bool visible);

    /**
     * \brief   Gets the active MDI child window.
     * \return  A pointer to the active MDI child window.
     **/
    MdiChild* activeMdiChild() const;

    /**
     * \brief   Finds an MDI child window by file name.
     * \param   fileName    The name of the file.
     * \return  A pointer to the MDI sub-window containing the file.
     **/
    QMdiSubWindow* findMdiChild(const QString& fileName) const;

    /**
     * \brief   Returns a reference to the current instance of MdiMainWindow.
     * \return  A reference to the current instance of MdiMainWindow.
     **/
    inline MdiMainWindow& self();

    /**
     * \brief   Checks the files of the open documents on disk, after a short settle so a file
     *          seen half-written or briefly replaced is not taken as changed or gone.
     **/
    void checkOpenDocuments();

    /**
     * \brief   Initializes an action with the given parameters.
     * \param   act     The action to initialize.
     * \param   icon    The icon for the action.
     * \param   txt     The text for the action.
     **/
    inline void initAction(QAction& act, const QIcon & icon, QString txt);

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    QString         mWorkspaceRoot; //!< The root directory of the workspace.
    QString         mLastFile;      //!< The current file name.
    
    WorkspaceWatcher mWorkspaceWatcher; //!< Watches the workspace directories for changes.
    bool            mCheckingDocuments; //!< The files of the open documents are being checked.
    bool            mRecheckDocuments;  //!< A check of the open documents was asked for during a check.

    MdiArea         mMdiArea;       //!< The MDI area for managing sub-windows.
    NavigationDock  mNaviDock;      //!< The navigation content (hosted in an ADS dock).
    OutputDock      mOutputDock;    //!< The output content (hosted in an ADS dock).

    ads::CDockManager* mDockManager;    //!< The single ADS dock manager; hosts every dock.
    ads::CDockWidget*  mCentralDock;    //!< Wraps the MDI area as the non-closable central dock.
    ads::CDockAreaWidget* mCentralArea; //!< The central dock area (anchor for the design-panel docks).
    ads::CDockWidget*  mNaviDockWidget; //!< The ADS dock hosting the Navigation content.
    ads::CDockWidget*  mOutputDockWidget; //!< The ADS dock hosting the Output content.
    QHash<ads::CDockWidget*, QSize> mFloatingSizes; //!< Last known floating size per dock.

    //!< The Navigation Window host widgets for the movable FSM design widgets.
    NaviFsmToolbar*    mNaviToolbar;    //!< Toolbar host (grouped toolbuttons) while placed in nav.
    NaviDesignPanel*   mNaviProperties; //!< Properties host while placed in nav.
    NaviDesignPanel*   mNaviOutline;    //!< Outline host while placed in nav.
    eDesignPlace       mPlaceToolbar;   //!< Where the drawing toolbar currently lives.
    eDesignPlace       mPlaceProperties;//!< Where the Properties panel currently lives.
    eDesignPlace       mPlaceOutline;   //!< Where the Outline panel currently lives.
    LiveLogViewer*  mLogViewer;     //!< The log viewer for displaying live logs. There should be only one instance of this viewer.
    QMdiSubWindow*  mLiveLogWnd;    //!< The MDI sub-window for the live log viewer. There should be only one instance of this window.

    QMenu*          mFileMenu;      //!< The file menu.
    QMenu*          mEditMenu;      //!< The edit menu.
    QMenu*          mViewMenu;      //!< The view menu.
    QMenu*          mNavigationMenu;//!< The View menu's Navigation submenu (dock/tab visibility).
    QMenu*          mOutputMenu;    //!< The View menu's Output submenu (Output Window + dynamic tabs).
    QMenu*          mViewDesignMenu;//!< The View menu's Design Page submenu (in-page toolbar/panels).
    QMenu*          mToolbarsMenu;  //!< The View menu's Toolbars submenu (main toolbar visibility).
    QMenu*          mWorkspacesMenu;//!< The File menu's Workspaces submenu.
    QMenu*          mThemeMenu;     //!< The theme selection submenu of the view menu.
    QMenu*          mDesignMenu;    //!< The design top level menu.
    QMenu*          mLoggingMenu;   //!< The logging menu.
    QMenu*          mToolsMenu;     //!< The top level menu "Tools"
    QMenu*          mWindowMenu;    //!< The window menu.
    QMenu*          mHelpMenu;      //!< The help menu.
    QActionGroup*   mThemeActions;  //!< The exclusive group of theme selection actions.
    QMetaObject::Connection mCanUndoConn; //!< The active child's canUndo-changed connection.
    QMetaObject::Connection mCanRedoConn; //!< The active child's canRedo-changed connection.
    QMetaObject::Connection mEditActionsConn; //!< The active child's edit-actions-changed connection.
    QList<QMetaObject::Connection> mFocusConns; //!< Selection-change connections on the focused widget.
    QPointer<QWidget> mLastFocused; //!< The widget of this window focused last, the menu bar excluded.

    QToolBar*       mFileToolBar;   //!< The file toolbar.
    QToolBar*       mEditToolBar;   //!< The edit toolbar.
    QToolBar*       mViewToolBar;   //!< The view toolbar.

    //!< Actions for File sub-menus.
    QAction         mActNewWorkspace;
    QAction         mActFileNewSI;
    QAction         mActFileNewFSM;
    QAction         mActFileNewDT;
    QAction         mActFileNewLog;
    QAction         mActFileOfflineLog;
    QAction         mActFileOpen;
    QAction         mActFileSave;
    QAction         mActFileSaveAs;
    QAction         mActFileClose;
    QAction         mActFileCloseOthers;
    QAction         mActFileCloseAll;
    QAction         mActFileExit;
    QAction*        mFileSeparator;
    QAction*        mActFileRecent;

    //!< Actions for Edit sub-menus.
    QAction         mActEditCut;
    QAction         mActEditCopy;
    QAction         mActEditPaste;
    QAction         mActEditUndo;   //!< Undo, forwarded to the active child (inert for log windows).
    QAction         mActEditRedo;   //!< Redo, forwarded to the active child (inert for log windows).
    QAction         mActEditFind;   //!< Find (Ctrl+F), forwarded to the active child (inert for SI/log windows).
    QAction         mActEditFindNext;    //!< Find Next (F3), forwarded to the active child.
    QAction         mActEditFindPrev;    //!< Find Previous (Shift+F3), forwarded to the active child.
    QAction         mActEditNextProblem; //!< Next Problem (F8), steps log or validation issues.
    QAction         mActEditPrevProblem; //!< Previous Problem (Shift+F8), steps backward.
    QAction         mActEditWhereUsed;  //!< Find usages / where-used (Shift+F12), forwarded to the active child.
    QAction         mActEditGotoDef;    //!< Go to Declaration (F12), forwarded to the active child.

    //!< Actions for View sub-menus.
    QAction         mActViewNavigator;
    QAction         mActViewOutput;

    //!< View > Navigation submenu: dock and tab visibility (checkable). Created in _createMenus.
    QAction*        mActNavWindow;      //!< Shows/hides the whole Navigation dock.
    QAction*        mActNavWorkspace;   //!< Shows/hides the Workspace Explorer tab.
    QAction*        mActNavLiveLogs;    //!< Shows/hides the Live Logs tab.
    QAction*        mActNavOfflineLogs; //!< Shows/hides the Offline Logs tab.
    QAction*        mActNavLabels;      //!< Shows/hides the captions under the rail icons.
    QAction*        mActNavCollapse;    //!< Collapses the navigation panel to its rail.
    int             mNaviExpandedWidth; //!< Width the navigation dock area returns to.
    QAction*        mActNavToolbar;     //!< Places the drawing toolbar in the Navigation Window.
    QAction*        mActNavProperties;  //!< Places the Properties panel in the Navigation Window.
    QAction*        mActNavOutline;     //!< Places the Outline panel in the Navigation Window.

    //!< View > Design Page submenu: the in-page design widgets (checkable). Created in _createMenus.
    QAction*        mActDsgToolbar;     //!< Places the drawing toolbar in the Design page.
    QAction*        mActDsgProperties;  //!< Places the Properties panel in the Design page.
    QAction*        mActDsgOutline;     //!< Places the Outline panel in the Design page.

    //!< Actions for Tools sub-menus.
    QAction         mActToolsOptions;

    //!< Actions for Window sub-menus.
    QAction         mActWindowsNext;
    QAction         mActWindowsPrev;
    QAction         mActWindowMenuSeparator;

    //!< Actions for Help sub-menus.
    QAction*        mActHelpAbout;

    QAction*        mActsRecentFiles[MaxRecentFiles];   //!< Actions for opening recent files.
    bool            mSIWarmupDone;                       //!< True if SI warmup routine already ran.
    QLabel*         mSchemaIndicator;                    //!< Names the format description the active document is judged by.
};

//////////////////////////////////////////////////////////////////////////
// MdiMainWindow class inline methods
//////////////////////////////////////////////////////////////////////////

inline void MdiMainWindow::setWorkspaceRoot(const QString& workspace)
{
    mWorkspaceRoot = workspace;
}

inline const QString& MdiMainWindow::getWorkspaceRoot() const
{
    return mWorkspaceRoot;
}

inline WorkspaceWatcher& MdiMainWindow::getWorkspaceWatcher()
{
    return mWorkspaceWatcher;
}

inline MdiMainWindow& MdiMainWindow::self()
{
    return (*this);
}

inline const QString MdiMainWindow::getLastFile() const
{
    return mLastFile;
}

inline void MdiMainWindow::setLastFile(const QString& lastFile)
{
    mLastFile = lastFile;
}

inline LiveLogViewer* MdiMainWindow::getLiveLogViewer() const
{
    return mLogViewer;
}

inline MdiChild* MdiMainWindow::getActiveWindow() const
{
    return activeMdiChild();
}

inline QAction& MdiMainWindow::actionNewWorkspace()
{
    return mActNewWorkspace;
}

#endif // LUSAN_VIEW_COMMON_MDIMAINWINDOW_HPP
