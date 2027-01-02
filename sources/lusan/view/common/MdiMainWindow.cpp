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
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/app/NEAppEdition.hpp"
#include "lusan/common/DocElementTable.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/data/common/DataTypeFactory.hpp"
#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/ext/LusanExtensions.hpp"
#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/OfflineLogsModel.hpp"
#include "lusan/view/si/ServiceInterface.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/StateMachine.hpp"
#include "lusan/view/dt/DataTypeDocument.hpp"
#include "lusan/view/common/DataTypePage.hpp"
#include "lusan/model/dt/DataTypeDocumentModel.hpp"
#include "lusan/view/common/DocValidationPanel.hpp"
#include "lusan/view/common/ElementListView.hpp"
#include "lusan/view/common/NaviDesignPanel.hpp"
#include "lusan/view/common/NaviFsmToolbar.hpp"
#include "lusan/view/common/NaviLogScopeBase.hpp"
#include "lusan/view/common/ProjectSettings.hpp"
#include "lusan/view/common/OptionPageLogging.hpp"
#include "lusan/view/common/SourceViewer.hpp"
#include "lusan/view/log/LiveLogViewer.hpp"
#include "lusan/view/log/OfflineLogViewer.hpp"
#include "lusan/view/log/ScopeOutputViewer.hpp"

#include "areg/base/SocketDefs.hpp"

#include <DockAreaTitleBar.h>
#include <DockAreaWidget.h>
#include <DockManager.h>
#include <DockWidget.h>

#include <QAbstractItemView>
#include <QAbstractSpinBox>
#include <QAction>
#include <QActionGroup>
#include <QClipboard>
#include <QCloseEvent>
#include <QComboBox>
#include <QDesktopServices>
#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileDialog>
#include <QFileIconProvider>
#include <QFileInfo>
#include <QItemSelectionModel>
#include <QLabel>
#include <QLineEdit>
#include <QMdiSubWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QGuiApplication>
#include <QPlainTextEdit>
#include <QPointer>
#include <QSettings>
#include <QSignalBlocker>
#include <QStatusBar>
#include <QSplitter>
#include <QTextEdit>

#include <QTimer>

#include <algorithm>
#include <QToolBar>
#include <QPushButton>
#include <QUrl>

namespace
{
    //!< How long a watched document file must sit still before it is read as changed.
    constexpr int DocumentChangeSettleMs{ 250 };

    enum class eClipOp { Cut, Copy, Paste };
    struct sClipCaps { bool cut{ false }; bool copy{ false }; bool paste{ false }; };

    template <typename WidgetT>
    WidgetT* ancestorWidget(QWidget* widget)
    {
        for (QWidget* cur = widget; cur != nullptr; cur = cur->parentWidget())
            if (WidgetT* hit = qobject_cast<WidgetT*>(cur))
                return hit;
        return nullptr;
    }

    bool isInside(const QWidget* widget, const QWidget* parent)
    {
        for (const QWidget* cur = widget; cur != nullptr; cur = cur->parentWidget())
        {
            if (cur == parent)
                return true;
        }

        return false;
    }

    QWidget* unwrapFocusWidget(QWidget* widget)
    {
        if (QComboBox* combo = qobject_cast<QComboBox*>(widget))
        {
            if (combo->isEditable() && (combo->lineEdit() != nullptr))
                return combo->lineEdit();
        }
        else if (QAbstractSpinBox* spin = qobject_cast<QAbstractSpinBox*>(widget))
        {
            if (QLineEdit* edit = spin->findChild<QLineEdit*>())
                return edit;
        }

        return widget;
    }

    QWidget* effectiveFocusWidget(const QWidget* window, QWidget* lastFocused)
    {
        QWidget* focused = QApplication::focusWidget();
        if (isInside(focused, window) == false)
            focused = window->focusWidget();

        // The menu bar holds the focus while a menu is opened from the keyboard.
        return unwrapFocusWidget(qobject_cast<QMenuBar*>(focused) != nullptr ? lastFocused : focused);
    }

    bool isDocumentFocus(const QWidget* focused, const QMdiArea* mdiArea)
    {
        for (const QWidget* cur = focused; cur != nullptr; cur = cur->parentWidget())
        {
            if ((cur == mdiArea) || (qobject_cast<const NaviDesignPanel*>(cur) != nullptr))
                return true;

            // A floating panel of the document belongs to it, any other separate window does not.
            if (cur->isWindow() && (qobject_cast<const QDockWidget*>(cur) == nullptr))
                return false;
        }

        return false;
    }

    template <typename TextEditT>
    sClipCaps textEditCaps(TextEditT* edit)
    {
        const bool writable = !edit->isReadOnly();
        const bool hasSel   = edit->textCursor().hasSelection();
        return { writable && hasSel, hasSel, writable && edit->canPaste() };
    }

    template <typename TextEditT>
    void execTextEdit(TextEditT* edit, eClipOp op)
    {
        if (op == eClipOp::Copy)        edit->copy();
        else if (!edit->isReadOnly())   (op == eClipOp::Cut) ? edit->cut() : edit->paste();
    }

    sClipCaps clipCaps(QWidget* focused, const QMdiArea* mdiArea, MdiChild* active)
    {
        if (QLineEdit* e = qobject_cast<QLineEdit*>(focused))
        {
            const QClipboard* cb = QApplication::clipboard();
            const bool w = !e->isReadOnly(), s = e->hasSelectedText();
            return { w && s, s, w && (cb != nullptr) && !cb->text().isEmpty() };
        }
        if (QPlainTextEdit* e = qobject_cast<QPlainTextEdit*>(focused))          return textEditCaps(e);
        if (QTextEdit* e = qobject_cast<QTextEdit*>(focused))                    return textEditCaps(e);
        if (ElementListView* v = ancestorWidget<ElementListView>(focused))       return { false, v->canCopyCurrentRow(), false };
        if (DocValidationPanel* v = ancestorWidget<DocValidationPanel>(focused)) return { false, v->canCopySelection(),  false };
        if (ScopeOutputViewer* v = ancestorWidget<ScopeOutputViewer>(focused))   return { false, v->canCopySelection(),  false };
        if (NaviLogScopeBase* v = ancestorWidget<NaviLogScopeBase>(focused))     return { false, v->canCopySelection(),  false };
        if ((active != nullptr) && !active->isClosing() && isDocumentFocus(focused, mdiArea))
            return { active->canCut(), active->canCopy(), active->canPaste() };
        return { };
    }

    void execClipOp(QWidget* focused, const QMdiArea* mdiArea, MdiChild* active, eClipOp op)
    {
        if (QLineEdit* e = qobject_cast<QLineEdit*>(focused))                    return execTextEdit(e, op);
        if (QPlainTextEdit* e = qobject_cast<QPlainTextEdit*>(focused))          return execTextEdit(e, op);
        if (QTextEdit* e = qobject_cast<QTextEdit*>(focused))                    return execTextEdit(e, op);
        if (ElementListView* v = ancestorWidget<ElementListView>(focused))       { if (op == eClipOp::Copy) v->copyCurrentRow(); return; }
        if (DocValidationPanel* v = ancestorWidget<DocValidationPanel>(focused)) { if (op == eClipOp::Copy) v->copySelection();  return; }
        if (ScopeOutputViewer* v = ancestorWidget<ScopeOutputViewer>(focused))   { if (op == eClipOp::Copy) v->copySelection();  return; }
        if (NaviLogScopeBase* v = ancestorWidget<NaviLogScopeBase>(focused))     { if (op == eClipOp::Copy) v->copySelection();  return; }
        if ((active != nullptr) && !active->isClosing() && isDocumentFocus(focused, mdiArea))
        {
            if (op == eClipOp::Cut)       active->cut();
            else if (op == eClipOp::Copy) active->copy();
            else                          active->paste();
        }
    }

    template <typename Fn>
    void watchFocusedWidget(QWidget* focused, QObject* ctx, QList<QMetaObject::Connection>& conns, Fn onChanged)
    {
        for (const QMetaObject::Connection& conn : conns) QObject::disconnect(conn);
        conns.clear();
        focused = unwrapFocusWidget(focused);
        if (QLineEdit* e = qobject_cast<QLineEdit*>(focused))
        {
            conns.append(QObject::connect(e, &QLineEdit::selectionChanged, ctx, onChanged));
            conns.append(QObject::connect(e, &QLineEdit::textChanged,      ctx, onChanged));
        }
        else if (QPlainTextEdit* e = qobject_cast<QPlainTextEdit*>(focused))
            conns.append(QObject::connect(e, &QPlainTextEdit::copyAvailable, ctx, onChanged));
        else if (QTextEdit* e = qobject_cast<QTextEdit*>(focused))
            conns.append(QObject::connect(e, &QTextEdit::copyAvailable, ctx, onChanged));
        else if (QAbstractItemView* v = qobject_cast<QAbstractItemView*>(focused))
            if (QItemSelectionModel* sel = v->selectionModel())
            {
                conns.append(QObject::connect(sel, &QItemSelectionModel::selectionChanged, ctx, onChanged));
                conns.append(QObject::connect(sel, &QItemSelectionModel::currentChanged,   ctx, onChanged));
            }
    }

    inline QString recentFilesKey() { return QStringLiteral("recentFileList"); }
    inline QString fileKey() { return QStringLiteral("file"); }

    QStringList readRecentFiles(QSettings& settings)
    {
        QStringList result;
        const int count = settings.beginReadArray(recentFilesKey());
        for (int i = 0; i < count; ++i)
        {
            settings.setArrayIndex(i);
            result.append(settings.value(fileKey()).toString());
        }
        
        settings.endArray();
        return result;
    }

    void writeRecentFiles(const QStringList& files, QSettings& settings)
    {
        const int count = files.size();
        settings.beginWriteArray(recentFilesKey());
        for (int i = 0; i < count; ++i)
        {
            settings.setArrayIndex(i);
            settings.setValue(fileKey(), files.at(i));
        }
        
        settings.endArray();
    }

    int countOpenSubWindows(const QMdiArea& area)
    {
        int count = 0;
        for (QMdiSubWindow* sub : area.subWindowList())
        {
            MdiChild* child = (sub != nullptr) ? qobject_cast<MdiChild*>(sub->widget()) : nullptr;
            if ((child == nullptr) || (child->isClosing() == false))
            {
                ++count;
            }
        }
        return count;
    }
}

inline QString MdiMainWindow::_filterServiceFiles()
{
    return QString{"Service Interface Document (*.siml);;All Files (*.*)"};
}

inline QString MdiMainWindow::_filterStateMachineFiles()
{
    return QString{"State Machine Document (*.fsml);;All Files (*.*)"};
}

inline QString MdiMainWindow::_filterLoggingFiles()
{
    return QString{"Log Database Files (*.sqlog);;All Files (*.*)"};
}

MdiMainWindow::MdiMainWindow()
    : QMainWindow   ( )
    , mWorkspaceRoot( )
    , mLastFile     ( )
    , mWorkspaceWatcher ( )
    , mCheckingDocuments( false )
    , mRecheckDocuments ( false )
    , mMdiArea      ( this )
    , mNaviDock     ( this )
    , mOutputDock   ( this )
    , mDockManager  ( nullptr )
    , mCentralDock  ( nullptr )
    , mCentralArea  ( nullptr )
    , mNaviDockWidget ( nullptr )
    , mOutputDockWidget ( nullptr )
    , mNaviToolbar  ( nullptr )
    , mNaviProperties ( nullptr )
    , mNaviOutline  ( nullptr )
    , mPlaceToolbar ( eDesignPlace::InDesign )
    , mPlaceProperties ( eDesignPlace::InDesign )
    , mPlaceOutline ( eDesignPlace::InDesign )
    , mLogViewer    ( nullptr )
    , mLiveLogWnd   ( nullptr )

    , mFileMenu     (nullptr)
    , mEditMenu     (nullptr)
    , mViewMenu     (nullptr)
    , mNavigationMenu(nullptr)
    , mOutputMenu   (nullptr)
    , mViewDesignMenu(nullptr)
    , mToolbarsMenu (nullptr)
    , mWorkspacesMenu(nullptr)
    , mThemeMenu    (nullptr)
    , mDesignMenu   (nullptr)
    , mLoggingMenu  (nullptr)
    , mToolsMenu    (nullptr)
    , mWindowMenu   (nullptr)
    , mHelpMenu     (nullptr)
    , mThemeActions (nullptr)

    , mFileToolBar  (nullptr)
    , mEditToolBar  (nullptr)
    , mViewToolBar  (nullptr)
    , mActNewWorkspace(this)
    , mActFileNewSI (this)
    , mActFileNewFSM(this)
    , mActFileNewDT (this)
    , mActFileNewLog(this)
    , mActFileOfflineLog(this)
    , mActFileOpen  (this)
    , mActFileSave  (this)
    , mActFileSaveAs(this)
    , mActFileClose (this)
    , mActFileCloseOthers(this)
    , mActFileCloseAll(this)
    , mActFileExit  (this)
    , mFileSeparator(nullptr)
    , mActFileRecent(nullptr)
    , mActEditCut   (this)
    , mActEditCopy  (this)
    , mActEditPaste (this)
    , mActEditUndo  (this)
    , mActEditRedo  (this)
    , mActEditFind  (this)
    , mActEditFindNext(this)
    , mActEditFindPrev(this)
    , mActEditNextProblem(this)
    , mActEditPrevProblem(this)
    , mActEditWhereUsed(this)
    , mActEditGotoDef(this)
    , mActViewNavigator(this)
    , mActViewOutput(this)
    , mActNavWindow (nullptr)
    , mActNavWorkspace(nullptr)
    , mActNavLiveLogs(nullptr)
    , mActNavOfflineLogs(nullptr)
    , mActNavLabels(nullptr)
    , mActNavCollapse(nullptr)
    , mNaviExpandedWidth(static_cast<int>(NELusanCommon::MIN_NAVI_WIDTH))
    , mActNavToolbar(nullptr)
    , mActNavProperties(nullptr)
    , mActNavOutline(nullptr)
    , mActDsgToolbar(nullptr)
    , mActDsgProperties(nullptr)
    , mActDsgOutline(nullptr)
    , mActWindowsNext(this)
    , mActWindowsPrev(this)
    , mActWindowMenuSeparator(this)
    , mActHelpAbout (nullptr)
    , mSIWarmupDone (false)
    , mSchemaIndicator (nullptr)
{
    // The theme's style sheet lives on the windows that stand on their own, and this is one.
    NEAppThemes::applyThemeToWindow(*this);

    _createActions();
    _createMenus();
    _createToolBars();
    _createStatusBar();
    _createMdiArea();       // creates the ADS dock manager + central widget first
    _createDockWindows();   // then adds the navigation/output docks to it
    createDesignNavHosts(); // the Navigation Window hosts for the movable design widgets
    loadDesignPlacements(); // restore where the toolbar / Properties / Outline last lived

    onShowMenuNavigation();
    if (qApp != nullptr)
        connect(qApp, &QApplication::focusChanged, this, [this](QWidget*, QWidget* now) {
            if (qobject_cast<QMenuBar*>(now) != nullptr)
                return;

            const bool isOwn{ isInside(now, this) };
            if (isOwn)
                mLastFocused = now;

            watchFocusedWidget(isOwn ? now : nullptr, this, mFocusConns, [this]() { _updateEditActions(); });
            _updateEditActions();
        });
    if (QClipboard* cb = QApplication::clipboard())
        connect(cb, &QClipboard::dataChanged, this, &MdiMainWindow::_updateEditActions);
    onShowMenuWindow();
    onSubWindowActivated(nullptr);  // also runs the first syncDesignWidgets()
    readSettings();

    const QString edition{ LusanExtensions::editionInfo() };
    setWindowTitle(edition.isEmpty() ? tr("Lusan") : edition);
    setUnifiedTitleAndToolBarOnMac(true);
    QTimer::singleShot(0, this, &MdiMainWindow::onWarmupServiceInterface);
}

MdiMainWindow::~MdiMainWindow()
{
    if (qApp != nullptr)                            disconnect(qApp, &QApplication::focusChanged, this, nullptr);
    if (QClipboard* cb = QApplication::clipboard()) disconnect(cb, &QClipboard::dataChanged, this, nullptr);
    for (const QMetaObject::Connection& conn : mFocusConns) disconnect(conn);
    mFocusConns.clear();

    // The docks are destroyed before the MDI area, and the windows in it still use them.
    const QList<QMdiSubWindow*> windows{ mMdiArea.subWindowList() };
    qDeleteAll(windows);
}

const QString& MdiMainWindow::fileFilters() const
{
    static const QString _filter {
        "Areg SDK Files (*.siml *.fsml *.dtml *.sqlog)\n"
        "Service Interface Files (*.siml)\n"
        "State Machine Files (*.fsml)\n"
        "Data Type Files (*.dtml)\n"
        "Log Files (*.sqlog)\n"
        "All Files (*.*)"
    };
    
    return _filter;
}
    
bool MdiMainWindow::openFile(const QString& fileName)
{
    bool result{ false };
    if (QMdiSubWindow* existing = findMdiChild(fileName))
    {
        mMdiArea.setActiveSubWindow(existing);
        StateMachine* machine = qobject_cast<StateMachine*>(existing->widget());
        if (machine != nullptr)
        {
            // The view of an import may still be open. Opened on its own, the document can be edited.
            machine->allowEdit();
        }

        result = true;
    }
    else if (loadFile(fileName))
    {
        statusBar()->showMessage(tr("File loaded"), 2000);
        result = true;
    }

    return result;
}

bool MdiMainWindow::openStateMachineReadOnly(const QString& filePath, const QString& origin)
{
    if (QMdiSubWindow* existing = findMdiChild(filePath))
    {
        mMdiArea.setActiveSubWindow(existing);
        return true;
    }

    StateMachine* child = createStateMachineView(filePath);
    if (child == nullptr)
    {
        return false;
    }

    child->openReadOnly(origin);
    child->show();
    return true;
}

void MdiMainWindow::showToolView(MdiChild& view, const QString& title, const QIcon& icon)
{
    Q_ASSERT(view.isToolViewWindow());
    view.setWindowTitle(title);
    QMdiSubWindow* window{ mMdiArea.addSubWindow(&view) };
    view.setMdiSubwindow(window);
    window->setWindowIcon(icon);
    window->setWindowTitle(title);
    connect(&view, &QWidget::windowTitleChanged, window, &QWidget::setWindowTitle);
    mMdiArea.setActiveSubWindow(window);
    window->showMaximized();
}

bool MdiMainWindow::loadFile(const QString& fileName)
{
    bool succeeded{false};
    MdiChild* child = createMdiChild(fileName);
    if (child != nullptr)
    {
        succeeded = true;
        child->show();
        mLastFile = fileName;
        MdiMainWindow::appendToRecentFiles(fileName);
    }

    return succeeded;
}

void MdiMainWindow::logCollecttorConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath)
{
    mNaviDock.setLiveLogsConnected(isConnected);
    if (mLogViewer != nullptr)
    {
        mLogViewer->logServiceConnected(isConnected, address, port, dbPath);
        if (isConnected == false)
        {
            // A session that recorded nothing has no archive to hand over, so the panel stays
            // where the live scopes are instead of opening an empty offline window.
            const bool hasLogs{ mLogViewer->isEmpty() == false };
            if (hasLogs)
            {
                OfflineLogViewer* offlineLog = createOfflineLogViewer(QString(), true);
                mNaviDock.getLiveScopes().setLoggingModel(nullptr);
                mNaviDock.showPanel(NavigationDock::eNaviWindow::NaviOfflineLogs);
                offlineLog->show();
            }
            else
            {
                mNaviDock.getLiveScopes().setLoggingModel(nullptr);
                mNaviDock.showPanel(NavigationDock::eNaviWindow::NaviLiveLogs);
            }

            // Properly close and delete the live log window and viewer
            if (mLiveLogWnd != nullptr)
            {
                mLiveLogWnd->close();
                mMdiArea.removeSubWindow(mLiveLogWnd);
                mLiveLogWnd = nullptr;
            }

            if (mLogViewer != nullptr)
            {
                mLogViewer->close();
                delete mLogViewer;
                mLogViewer = nullptr;
            }
        }
        else if (mLogViewer != nullptr)
        {
            mNaviDock.showPanel(NavigationDock::eNaviWindow::NaviLiveLogs);
            mLogViewer->show();
        }
    }
}

LiveLogsModel * MdiMainWindow::setupLiveLogging()
{
    if (mLogViewer == nullptr)
    {
        onFileNewLiveLog();

        Q_ASSERT(mLogViewer != nullptr);
        Q_ASSERT(mLiveLogWnd != nullptr);

        mLiveLogWnd->activateWindow();
    }
    else
    {
        Q_ASSERT(mLiveLogWnd != nullptr);
        mMdiArea.setActiveSubWindow(mLiveLogWnd);
    }

    return static_cast<LiveLogsModel *>(mLogViewer->getLoggingModel());
}

LiveLogsModel* MdiMainWindow::getLiveLogging() const
{
    return (mLogViewer != nullptr ? static_cast<LiveLogsModel *>(mLogViewer->getLoggingModel()) : nullptr);
}

NaviFileSystem& MdiMainWindow::getNaviFileSystem()
{
    return mNaviDock.getFileSystem();
}

NaviLiveLogsScopes& MdiMainWindow::getNaviLiveScopes()
{
    return mNaviDock.getLiveScopes();
}

NaviOfflineLogsScopes& MdiMainWindow::getNaviOfflineScopes()
{
    return mNaviDock.getOfflineScopes();
}

void MdiMainWindow::showOutputPage(QWidget& page, int minHeight /*= 0*/)
{
    showDock(mOutputDockWidget);
    mOutputDock.getTabWidget().setCurrentWidget(&page);

    // The documents keep at least half of the height.
    const QSplitter* splitter{ splitterOf(mOutputDockWidget) };
    if ((splitter != nullptr) && (splitter->orientation() == Qt::Vertical))
    {
        const int wanted{ std::min(minHeight, splitter->height() / 2) };
        if (wanted > splitter->sizes().at(splitter->indexOf(mOutputDockWidget->dockAreaWidget())))
        {
            setDockedExtent(mOutputDockWidget, wanted);
        }
    }
}

ScopeOutputViewer& MdiMainWindow::getOutputScopeLogs()
{
    return mOutputDock.getScopeLogsView();
}

void MdiMainWindow::setTabBarTooltip(QMdiSubWindow* subWindow, const QString& tooltip)
{
    if (subWindow == nullptr)
        return;

    QTabBar* tabBar = mMdiArea.findChild<QTabBar*>();
    if (tabBar == nullptr)
        return;

    QList<QMdiSubWindow*> windows = mMdiArea.subWindowList();
    for (int i = 0; i < static_cast<int>(windows.size()); ++i)
    {
        if (windows[i] == subWindow)
        {
            tabBar->setTabToolTip(i, tooltip);
            break;
        }
    }
}

void MdiMainWindow::logDatabaseCreated(const QString& dbPath)
{
    if (mLogViewer != nullptr)
    {
        mLogViewer->logDatabaseCreated(dbPath);
    }
}

int MdiMainWindow::showOptionPageLogging(const QString& address, const QString& hostName, uint16_t port, const QString& logFile, const QString& logLocation)
{
    ProjectSettings settings(this);

    emit signalOptionsOpening();
    if ((address.isEmpty() == false) && (port != areg::InvalidPort) && (logFile.isEmpty() == false) && (logLocation.isEmpty() == false))
    {
        settings.getSettingLog()->setData(address, hostName, port, logFile, logLocation);
    }
    
    settings.activatePage(ProjectSettings::eOptionPage::PageLogging);
    int result = settings.exec();
    emit signalOptionsClosed(result == static_cast<int>(QDialog::Accepted));

    return result;
}

void MdiMainWindow::showNaviPanel(NavigationDock::eNaviWindow navi)
{
    showDock(mNaviDockWidget);
    if (NavigationDock::isDesignPanel(navi) && (mNaviDock.hasPanel(navi) == false))
    {
        // The design widget sits on the Design page at the moment, so move it here first.
        setDesignWidgetPlacement(MdiMainWindow::designWidgetOf(navi), eDesignPlace::InNavigation);
    }

    if (mNaviDock.showPanel(navi))
    {
        NavigationWindow* panel = mNaviDock.getPanel(navi);
        if (panel != nullptr)
        {
            panel->setFocus(Qt::FocusReason::ShortcutFocusReason);
        }
    }
}

MdiMainWindow::eDesignWidget MdiMainWindow::designWidgetOf(NavigationDock::eNaviWindow navi)
{
    switch (navi)
    {
    case NavigationDock::eNaviWindow::NaviDesignToolbar:
        return eDesignWidget::Toolbar;
    case NavigationDock::eNaviWindow::NaviDesignOutline:
        return eDesignWidget::Outline;
    default:
        return eDesignWidget::Properties;
    }
}

QString MdiMainWindow::openLogFile()
{
    QString filePath = QFileDialog::getOpenFileName(this, tr("Open Log Database"), LusanApplication::getWorkspaceLogs(), _filterLoggingFiles());
    return (filePath.isEmpty() == false && openFile(filePath) ? filePath : QString(""));
}

void MdiMainWindow::closeEvent(QCloseEvent* event)
{
    emit signalMainwindowClosing();
    mMdiArea.closeAllSubWindows();
    if (mMdiArea.currentSubWindow())
    {
        event->ignore();
    }
    else
    {
        // The session may start again on another workspace, so the logging sources are released
        // here instead of being left to the process exit.
        mNaviDock.getLiveScopes().disconnectLogging();
        mNaviDock.getOfflineScopes().closeDatabase();
        writeSettings();
        event->accept();
    }
}

void MdiMainWindow::onFileNewSI()
{
    ServiceInterface* child = createServiceInterfaceView();
    child->newFile();
    child->show();
}

void MdiMainWindow::onFileNewFSM()
{
    StateMachine* child = createStateMachineView();
    if (child != nullptr)
    {
        child->newFile();
        child->show();
    }
}

void MdiMainWindow::onFileNewDT()
{
    DataTypeDocument* child = createDataTypeView();
    if (child != nullptr)
    {
        child->newFile();
        child->show();
    }
}

void MdiMainWindow::onFileNewLiveLog()
{
    if (mLogViewer != nullptr)
    {
        bool found{false};
        QList<QMdiSubWindow *> subwindows = mMdiArea.subWindowList();
        for (QList<QMdiSubWindow *>::const_iterator sub = subwindows.constBegin(); sub != subwindows.constEnd(); ++sub)
        {
            if ((*sub) == mLiveLogWnd)
            {
                found = true;
                break;
            }
        }
        
        mLogViewer = found ? mLogViewer : nullptr;
    }
    
    if (mLogViewer == nullptr)
    {
        mLogViewer = new LiveLogViewer(this, &mMdiArea);
        LusanExtensions::attachLogViewer(*mLogViewer, *this);
        mLiveLogWnd = mMdiArea.addSubWindow(mLogViewer);
        mLiveLogWnd->setWindowIcon(NELusanCommon::iconLiveLogWindow(NELusanCommon::SizeSmall));
        mLogViewer->setMdiSubwindow(mLiveLogWnd);
        mLogViewer->updateWindowTitle();
        mLiveLogWnd->showMaximized();
        mLogViewer->show();
    }
    else
    {
        mMdiArea.setActiveSubWindow(mLiveLogWnd);
    }

    mOutputDock.showLogging();
}

void MdiMainWindow::onFileOpen()
{
    QFileInfo info(mLastFile);
    QString dir(info.absoluteDir().canonicalPath());
    QString filter(fileFilters());
    const QString fileName = QFileDialog::getOpenFileName(this, tr("Open Document"), dir, filter);
    if (!fileName.isEmpty())
    {
        openFile(fileName);
    }
}

void MdiMainWindow::onFileSave()
{
    MdiChild * active = activeMdiChild();
    if ( (active != nullptr) && active->save())
    {
        mLastFile = active->currentFile();
        statusBar()->showMessage(tr("File saved"), 2000);
    }
}

void MdiMainWindow::onFileSaveAs()
{
    MdiChild* child = activeMdiChild();
    if ((child != nullptr) && child->saveAs())
    {
        statusBar()->showMessage(tr("File saved"), 2000);
        MdiMainWindow::appendToRecentFiles(child->currentFile());
    }
}

void MdiMainWindow::onFileOpenRecent()
{
    if (const QAction* action = qobject_cast<const QAction*>(sender()))
    {
        openFile(action->data().toString());
    }
}

void MdiMainWindow::onFileExit()
{
    QMainWindow::close();
}

void MdiMainWindow::_updateEditActions()
{
    const sClipCaps caps{ clipCaps(effectiveFocusWidget(this, mLastFocused), &mMdiArea, activeMdiChild()) };
    mActEditCut.setEnabled(caps.cut);
    mActEditCopy.setEnabled(caps.copy);
    mActEditPaste.setEnabled(caps.paste);
}

void MdiMainWindow::onEditCut()   { execClipOp(effectiveFocusWidget(this, mLastFocused), &mMdiArea, activeMdiChild(), eClipOp::Cut); }
void MdiMainWindow::onEditCopy()  { execClipOp(effectiveFocusWidget(this, mLastFocused), &mMdiArea, activeMdiChild(), eClipOp::Copy); }
void MdiMainWindow::onEditPaste() { execClipOp(effectiveFocusWidget(this, mLastFocused), &mMdiArea, activeMdiChild(), eClipOp::Paste); }

void MdiMainWindow::onEditUndo()
{
    MdiChild* active = activeMdiChild();
    if (active != nullptr)
    {
        active->undo();
    }
}

void MdiMainWindow::onEditRedo()
{
    MdiChild* active = activeMdiChild();
    if (active != nullptr)
    {
        active->redo();
    }
}

void MdiMainWindow::onEditFind()
{
    MdiChild* active = activeMdiChild();
    if (active != nullptr)
    {
        active->find();
    }
}

void MdiMainWindow::onEditFindNext() { if (MdiChild* a = activeMdiChild()) a->findNext(); }
void MdiMainWindow::onEditFindPrev() { if (MdiChild* a = activeMdiChild()) a->findPrevious(); }

void MdiMainWindow::onEditNextProblem()
{
    if (MdiChild* active = activeMdiChild())
    {
        if (active->canStepProblem())              active->nextProblem();
        else if (active->documentModel() != nullptr) showValidationOutput(1);
    }
}

void MdiMainWindow::onEditPrevProblem()
{
    if (MdiChild* active = activeMdiChild())
    {
        if (active->canStepProblem())              active->previousProblem();
        else if (active->documentModel() != nullptr) showValidationOutput(-1);
    }
}

void MdiMainWindow::onEditWhereUsed()
{
    MdiChild* active = activeMdiChild();
    if (active != nullptr)
    {
        active->findUsages();
    }
}

void MdiMainWindow::onEditGotoDef()
{
    MdiChild* active = activeMdiChild();
    if (active != nullptr)
    {
        active->gotoDefinition();
    }
}

void MdiMainWindow::onShowMenuNavigation()
{
    // Refresh the checkable View submenus from the live state each time they open, so the marks
    // stay right after the user closes the dock via its title bar or moves a widget elsewhere.
    const auto set = [](QAction* act, bool checked) {
        if (act != nullptr)
        {
            QSignalBlocker block(act);
            act->setChecked(checked);
        }
    };

    set(mActNavWindow, (mNaviDockWidget != nullptr) && (mNaviDockWidget->isClosed() == false));
    set(mActNavWorkspace, mNaviDock.isPanelVisible(NavigationDock::NaviWorkspace));
    set(mActNavLiveLogs, mNaviDock.isPanelVisible(NavigationDock::NaviLiveLogs));
    set(mActNavOfflineLogs, mNaviDock.isPanelVisible(NavigationDock::NaviOfflineLogs));
    set(mActNavLabels, mNaviDock.railLabels());
    set(mActNavCollapse, mNaviDock.isContentCollapsed());
    updatePlacementActions();
}

void MdiMainWindow::onShowMenuOutput()
{
    if (mOutputMenu == nullptr)
        return;

    mOutputMenu->clear();
    {
        QSignalBlocker block(&mActViewOutput);
        mActViewOutput.setChecked((mOutputDockWidget != nullptr) && (mOutputDockWidget->isClosed() == false));
    }
    mOutputMenu->addAction(&mActViewOutput);

    QTabWidget& tabs = mOutputDock.getTabWidget();
    const int count = tabs.count();
    if (count > 0)
    {
        mOutputMenu->addSeparator();
        for (int i = 0; i < count; ++i)
        {
            mOutputMenu->addAction(tabs.tabText(i), this, [this, i]() {
                showDock(mOutputDockWidget);
                mOutputDock.getTabWidget().setCurrentIndex(i);
            });
        }
    }
}

void MdiMainWindow::onFileCloseOthers()
{
    QPointer<QMdiSubWindow> active(mMdiArea.activeSubWindow());
    if (active.isNull())
        return;

    QList<QPointer<QMdiSubWindow>> others;
    for (QMdiSubWindow* sub : mMdiArea.subWindowList())
    {
        if ((sub != nullptr) && (sub != active.data()))
            others.append(sub);
    }

    for (const QPointer<QMdiSubWindow>& sub : others)
    {
        if ((sub.isNull() == false) && (sub->close() == false))
            break;
    }

    if (active.isNull() == false)
        mMdiArea.setActiveSubWindow(active.data());
}

MdiMainWindow::eDesignPlace& MdiMainWindow::placementRef(MdiMainWindow::eDesignWidget widget)
{
    switch (widget)
    {
    case eDesignWidget::Toolbar:    return mPlaceToolbar;
    case eDesignWidget::Properties: return mPlaceProperties;
    default:                        return mPlaceOutline;
    }
}

MdiMainWindow::eDesignPlace MdiMainWindow::designWidgetPlacement(MdiMainWindow::eDesignWidget widget) const
{
    return const_cast<MdiMainWindow*>(this)->placementRef(widget);
}

void MdiMainWindow::setDesignWidgetPlacement(MdiMainWindow::eDesignWidget widget, MdiMainWindow::eDesignPlace place)
{
    placementRef(widget) = place;

    // Persist so the chosen home survives restarts.
    static const char* const keys[] = { "smDesign/placeToolbar", "smDesign/placeProperties", "smDesign/placeOutline" };
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue(QLatin1String(keys[static_cast<int>(widget)]), static_cast<int>(place));

    if (place == eDesignPlace::InNavigation)
    {
        showDock(mNaviDockWidget);      // make sure the just-moved widget is actually visible
    }

    syncDesignWidgets();
    if (place == eDesignPlace::InNavigation)
    {
        switch (widget)
        {
        case eDesignWidget::Toolbar:
            mNaviDock.showPanel(NavigationDock::NaviDesignToolbar);
            break;

        case eDesignWidget::Properties:
            mNaviDock.showPanel(NavigationDock::NaviDesignProperties);
            break;

        case eDesignWidget::Outline:
            mNaviDock.showPanel(NavigationDock::NaviDesignOutline);
            break;
        }
    }
}

void MdiMainWindow::createDesignNavHosts()
{
    // The Navigation Window hosts for the movable design widgets are owned by the main window,
    // reparented into a navigation tab only while their widget is placed there.
    mNaviToolbar = new NaviFsmToolbar(this, this);
    mNaviToolbar->hide();
    mNaviProperties = new NaviDesignPanel(NaviDesignPanel::eKind::Properties, this, this);
    mNaviProperties->hide();
    mNaviOutline = new NaviDesignPanel(NaviDesignPanel::eKind::Outline, this, this);
    mNaviOutline->hide();
}

void MdiMainWindow::loadDesignPlacements()
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    const auto load = [&settings](const QString& key) {
        // Default: all three inside the Design page.
        return static_cast<eDesignPlace>(settings.value(key, static_cast<int>(eDesignPlace::InDesign)).toInt());
    };

    mPlaceToolbar    = load(QStringLiteral("smDesign/placeToolbar"));
    mPlaceProperties = load(QStringLiteral("smDesign/placeProperties"));
    mPlaceOutline    = load(QStringLiteral("smDesign/placeOutline"));
    updatePlacementActions();
}

SMDesign* MdiMainWindow::activeDesignPage() const
{
    StateMachine* stateMachine = qobject_cast<StateMachine*>(const_cast<MdiMainWindow*>(this)->activeMdiChild());
    return (stateMachine != nullptr) ? stateMachine->designPageIfBuilt() : nullptr;
}

void MdiMainWindow::updatePlacementActions()
{
    const auto set = [](QAction* act, bool checked) {
        if (act != nullptr)
        {
            QSignalBlocker block(act);
            act->setChecked(checked);
        }
    };

    set(mActDsgToolbar,    mPlaceToolbar    == eDesignPlace::InDesign);
    set(mActNavToolbar,    mPlaceToolbar    == eDesignPlace::InNavigation);
    set(mActDsgProperties, mPlaceProperties == eDesignPlace::InDesign);
    set(mActNavProperties, mPlaceProperties == eDesignPlace::InNavigation);
    set(mActDsgOutline,    mPlaceOutline    == eDesignPlace::InDesign);
    set(mActNavOutline,    mPlaceOutline    == eDesignPlace::InNavigation);
}

void MdiMainWindow::showValidationOutput(int step)
{
    showDock(mOutputDockWidget);
    mOutputDock.showValidation(step);
}

void MdiMainWindow::watchDockFloating(ads::CDockWidget* dock)
{
    if (dock == nullptr)
    {
        return;
    }

    connect(dock, &ads::CDockWidget::topLevelChanged, this, [this, dock](bool floating) {
        if (floating)
        {
            mFloatingSizes.insert(dock, dock->size());
            return;
        }

        // ADS finishes the drop after this signal, so the splitter it lands in does not exist yet.
        // Painting is held off until that layout pass, or the correction reads as a jump.
        const QSize floatingSize = mFloatingSizes.value(dock, dock->size());
        QWidget* container = dock->dockContainer();
        if (container != nullptr)
        {
            container->setUpdatesEnabled(false);
        }

        QTimer::singleShot(0, this, [this, dock, floatingSize, container]() {
            restoreDockedSize(dock, floatingSize);
            if (container != nullptr)
            {
                container->setUpdatesEnabled(true);
                container->update();
            }
        });
    });
}

void MdiMainWindow::updateEditorMinimum(void)
{
    if (mCentralArea == nullptr)
        return;

    // What the dock area adds around the editor area, read from the laid out geometry.
    const int around{ (mCentralArea->isVisible() && mMdiArea.isVisible()) ? std::max(0, mCentralArea->height() - mMdiArea.height()) : 0 };
    const int wanted{ mMdiArea.minimumSizeHint().height() + around };
    if (mCentralArea->minimumHeight() != wanted)
    {
        mCentralArea->setMinimumHeight(wanted);
    }
}

void MdiMainWindow::restoreDockedSize(ads::CDockWidget* dock, const QSize& floatingSize)
{
    const QSplitter* splitter = splitterOf(dock);
    if (splitter == nullptr)
    {
        return;
    }

    // A vertical splitter stacks its children top to bottom, so a dock in it is docked
    // horizontally (top/bottom) and it is the height that must be clamped.
    const bool horizontalDock = (splitter->orientation() == Qt::Vertical);
    const int standard = horizontalDock
                            ? static_cast<int>(NELusanCommon::MIN_OUTPUT_HEIGHT * 3)
                            : static_cast<int>(NELusanCommon::MIN_NAVI_WIDTH);
    const int actual = horizontalDock ? floatingSize.height() : floatingSize.width();

    setDockedExtent(dock, std::min(std::max(actual, 1), standard));
}

QSplitter* MdiMainWindow::splitterOf(ads::CDockWidget* dock) const
{
    ads::CDockAreaWidget* area = (dock != nullptr) && (dock->isFloating() == false) ? dock->dockAreaWidget() : nullptr;
    QSplitter* splitter = (area != nullptr) ? qobject_cast<QSplitter*>(area->parentWidget()) : nullptr;
    const bool shares = (splitter != nullptr) && (splitter->indexOf(area) >= 0) && (splitter->count() > 1);
    return (shares ? splitter : nullptr);
}

void MdiMainWindow::setDockedExtent(ads::CDockWidget* dock, int wanted)
{
    const QSplitter* splitter = splitterOf(dock);
    if (splitter == nullptr)
    {
        return;
    }

    const int index = splitter->indexOf(dock->dockAreaWidget());
    QList<int> sizes = splitter->sizes();
    int total = 0;
    for (int size : sizes)
    {
        total += size;
    }

    const int rest = total - wanted;
    if ((rest <= 0) || (wanted >= total))
    {
        return;     // the dock is the only thing in this splitter
    }

    // The cross axis takes everything: only the docking axis is clamped, and the space the
    // dock gives up goes back to its siblings in the proportion they already had.
    const int othersTotal = total - sizes.at(index);
    for (int i = 0; i < sizes.size(); ++i)
    {
        if (i == index)
        {
            sizes[i] = wanted;
        }
        else
        {
            sizes[i] = (othersTotal > 0) ? ((sizes.at(i) * rest) / othersTotal) : (rest / (sizes.size() - 1));
        }
    }

    mDockManager->setSplitterSizes(dock->dockAreaWidget(), sizes);
}

void MdiMainWindow::syncDesignWidgets()
{
    if (mNaviToolbar == nullptr)
    {
        return;     // the navigation hosts are not created yet (very early startup)
    }

    // A window that has accepted its close is still the active one until it is deleted, so binding
    // the navigation hosts to its pages would leave them holding widgets about to disappear.
    StateMachine* stateMachine = qobject_cast<StateMachine*>(activeMdiChild());
    if ((stateMachine != nullptr) && stateMachine->isClosing())
    {
        stateMachine = nullptr;
    }

    SMDesign* design = (stateMachine != nullptr) ? stateMachine->designPageIfBuilt() : nullptr;
    const bool designCurrent = (stateMachine != nullptr) && (design != nullptr) && stateMachine->isDesignPageCurrent();

    // The output window's Validation tab lists every open document that carries validation
    QList<MdiChild*> documents;
    for (QMdiSubWindow* sub : mMdiArea.subWindowList())
    {
        MdiChild* doc = (sub != nullptr) ? qobject_cast<MdiChild*>(sub->widget()) : nullptr;
        if ((doc != nullptr) && (doc->isClosing() == false) && (doc->documentModel() != nullptr))
        {
            documents.append(doc);
        }
    }

    mOutputDock.setDocuments(documents);

    // Let the active Design page's context menu render the correct check marks.
    if (design != nullptr)
    {
        design->setPlacementState(static_cast<int>(mPlaceToolbar), static_cast<int>(mPlaceProperties), static_cast<int>(mPlaceOutline));
        // The Properties panel opens as wide as the navigation tree, which is the navigation
        // window without its icon rail.
        if (mNaviDock.isContentCollapsed() == false)
        {
            design->setPropertiesWidth(mNaviDock.width() - mNaviDock.railWidth());
        }
    }

    // Toolbar: the drawing toolbar always shows its buttons in the Navigation Window (disabled
    // off the Design page).
    switch (mPlaceToolbar)
    {
    case eDesignPlace::InDesign:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignToolbar);
        if (design != nullptr) { design->setToolbarVisible(true); }
        break;

    case eDesignPlace::InNavigation:
        if (design != nullptr) { design->setToolbarVisible(false); }
        {
            // The Navigation Window form defaults to Icon and Text, since the vector icons are
            // hard to tell apart at nav width. A stored Toolbutton Mode choice wins over that.
            QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
            const Qt::ToolButtonStyle style = settings.contains(QStringLiteral("smDesign/naviToolbarStyle"))
                    ? static_cast<Qt::ToolButtonStyle>(settings.value(QStringLiteral("smDesign/naviToolbarStyle")).toInt())
                    : Qt::ToolButtonTextBesideIcon;
            mNaviToolbar->setDisplayStyle(style);
        }
        mNaviToolbar->bindDesign(design);
        mNaviToolbar->setToolsActive(designCurrent);
        mNaviDock.showDesignPanel(NavigationDock::NaviDesignToolbar, mNaviToolbar);
        break;

    case eDesignPlace::Hidden:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignToolbar);
        if (design != nullptr) { design->setToolbarVisible(false); }
        break;
    }

    // Properties: empty in the Navigation Window unless the Design page is the current tab.
    switch (mPlaceProperties)
    {
    case eDesignPlace::InDesign:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignProperties);
        if (design != nullptr) { design->setPropertiesVisible(true); }
        break;

    case eDesignPlace::InNavigation:
        if (design != nullptr) { design->setPropertiesVisible(false); }
        mNaviProperties->bindDesign(designCurrent ? design : nullptr);
        mNaviDock.showDesignPanel(NavigationDock::NaviDesignProperties, mNaviProperties);
        break;

    case eDesignPlace::Hidden:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignProperties);
        if (design != nullptr) { design->setPropertiesVisible(false); }
        break;
    }

    // Outline: same rule as Properties.
    switch (mPlaceOutline)
    {
    case eDesignPlace::InDesign:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignOutline);
        if (design != nullptr) { design->setOutlineVisible(true); }
        break;

    case eDesignPlace::InNavigation:
        if (design != nullptr) { design->setOutlineVisible(false); }
        mNaviOutline->bindDesign(designCurrent ? design : nullptr);
        mNaviDock.showDesignPanel(NavigationDock::NaviDesignOutline, mNaviOutline);
        break;

    case eDesignPlace::Hidden:
        mNaviDock.hideDesignPanel(NavigationDock::NaviDesignOutline);
        if (design != nullptr) { design->setOutlineVisible(false); }
        break;
    }

    updatePlacementActions();
}

void MdiMainWindow::onFsmToolbarStyle(QAction* action)
{
    if (action == nullptr)
    {
        return;
    }

    // Persist the choice and apply it to the active Design page and the Navigation Window host.
    // Every Design page seeds its toolbar from this stored style when it is built.
    const Qt::ToolButtonStyle style = static_cast<Qt::ToolButtonStyle>(action->data().toInt());
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue(QStringLiteral("smDesign/toolbarStyle"), static_cast<int>(style));
    // An explicit menu choice governs the Navigation Window toolbar too, replacing its Icon
    // and Text default.
    settings.setValue(QStringLiteral("smDesign/naviToolbarStyle"), static_cast<int>(style));

    StateMachine* stateMachine = qobject_cast<StateMachine*>(activeMdiChild());
    SMDesign* design = (stateMachine != nullptr) ? stateMachine->designPageIfBuilt() : nullptr;
    if (design != nullptr)
    {
        design->setToolbarStyle(style);
    }

    if (mNaviToolbar != nullptr)
    {
        mNaviToolbar->setDisplayStyle(style);
    }
}

void MdiMainWindow::onShowMenuDesign()
{
    mDesignMenu->clear();

    StateMachine* stateMachine = qobject_cast<StateMachine*>(activeMdiChild());
    SMDesign* design = (stateMachine != nullptr) ? stateMachine->designPageIfBuilt() : nullptr;
    if (design == nullptr)
    {
        // No Design page yet: show the full command set as grouped, disabled stand-ins so the user
        // still sees what exists. They are parented to the menu, so the next clear() frees them.
        const QList<SMDesign::ToolGroup> groups = SMDesign::placeholderToolGroups(*mDesignMenu);
        const QString undoText = SMDesign::tr("Undo");
        const QString redoText = SMDesign::tr("Redo");
        for (const SMDesign::ToolGroup& group : groups)
        {
            QMenu* subMenu = mDesignMenu->addMenu(group.title);
            for (QAction* action : group.actions)
            {
                if ((action->text() == undoText) || (action->text() == redoText))
                {
                    continue;
                }

                subMenu->addAction(action);
            }
        }
    }
    else
    {
        // The page owns the menu order so it cannot drift from the drawing toolbar.
        design->populateDesignMenu(*mDesignMenu);
    }

    LusanExtensions::populateMenu(NELusanExt::eAnchor::DesignEnd, *mDesignMenu, *this);
}

void MdiMainWindow::onShowMenuWorkspaces()
{
    mWorkspacesMenu->clear();

    const QString active{ LusanApplication::getActiveWorkspace().getWorkspaceRoot() };
    for (const WorkspaceEntry& entry : LusanApplication::getOptions().getWorkspaceList())
    {
        const QString root{ entry.getWorkspaceRoot() };
        QAction* action = mWorkspacesMenu->addAction(entry.getWorkspaceName() + "  --  " + root);
        action->setData(root);
        action->setToolTip(root);
        action->setCheckable(true);
        action->setChecked(root == active);
        connect(action, &QAction::triggered, this, &MdiMainWindow::onSwitchWorkspace);
    }

    mWorkspacesMenu->addSeparator();
    QAction* manage = mWorkspacesMenu->addAction(tr("&Manage Workspaces..."));
    connect(manage, &QAction::triggered, this, [this]() { showOptionPageWorkspace(); });
}

void MdiMainWindow::onSwitchWorkspace()
{
    QAction* action = qobject_cast<QAction*>(sender());
    if (action == nullptr)
        return;

    const QString root{ action->data().toString() };
    if (LusanApplication::switchWorkspace(root) == false)
    {
        QMessageBox::information( this
                                , tr("Switch Workspace") + " - Lusan"
                                , tr("The workspace was not switched. Either its directory is gone, or a document is still open."));
    }
}

int MdiMainWindow::showOptionPageWorkspace()
{
    ProjectSettings settings(this);
    emit signalOptionsOpening();
    settings.activatePage(ProjectSettings::eOptionPage::PageWorkspace);
    int result = settings.exec();
    emit signalOptionsClosed(result == static_cast<int>(QDialog::Accepted));

    return result;
}

void MdiMainWindow::onToolsOptions()
{
    ProjectSettings settings(this);
    emit signalOptionsOpening();
    int result = settings.exec();
    emit signalOptionsClosed(result == static_cast<int>(QDialog::Accepted));
}

QString MdiMainWindow::aboutText()
{
    const QString edition{ LusanExtensions::editionInfo() };
    QString text = QStringLiteral("<b>%1</b>").arg(edition.isEmpty() ? tr("Lusan") : edition.toHtmlEscaped());

    QStringList build;
    const QString version{ NEAppEdition::version() };
    if (version.isEmpty() == false)
    {
        build.append(tr("Version: %1").arg(version));
    }

    const QString source{ NEAppEdition::sourceRevision() };
    if (source.isEmpty() == false)
    {
        build.append(tr("Lusan sources: %1").arg(source));
    }

    const QString areg{ NEAppEdition::aregRevision() };
    if (areg.isEmpty() == false)
    {
        build.append(tr("Areg SDK: %1").arg(areg));
    }

    build.append(LusanExtensions::aboutDetails());
    if (build.isEmpty() == false)
    {
        for (QString& line : build)
        {
            line = line.toHtmlEscaped();
        }

        text += QStringLiteral("<p>%1</p>").arg(build.join(QStringLiteral("<br>")));
    }

    text += QStringLiteral("<p>%1</p><ul>").arg(tr("Document formats in use:"));
    const QStringList schemas = DocElementTable::sourceReport();
    for (const QString& line : schemas)
    {
        text += QStringLiteral("<li>%1</li>").arg(line.toHtmlEscaped());
    }

    text += QStringLiteral("</ul>");

    const QString homepage{ NEAppEdition::homepage().toHtmlEscaped() };
    const QString licenses{ QUrl::fromLocalFile(NELusanCommon::getDeliveredPath(QStringLiteral("licenses"))).toString() };
    text += QStringLiteral("<p>%1<br>%2<br>%3<br>%4</p>")
                .arg(NEAppEdition::copyright().toHtmlEscaped()
                   , tr("Licensed under the %1.").arg(NEAppEdition::license()).toHtmlEscaped()
                   , QStringLiteral("<a href=\"%1\">%2</a>").arg(licenses.toHtmlEscaped(), tr("License texts and third-party notices").toHtmlEscaped())
                   , QStringLiteral("<a href=\"%1\">%1</a>").arg(homepage));

    // The copyright of the libraries under the LGPL is shown together with the one of the application.
    const QString qtVersion{ QString::fromLatin1(qVersion()) };
    const QString qtSource{ QStringLiteral("https://download.qt.io/archive/qt/%1/%2/").arg(qtVersion.section(QLatin1Char('.'), 0, 1), qtVersion) };
    const QString copyright{ QChar(0x00A9) };
    text += QStringLiteral("<p>%1<br>%2 (<a href=\"%3\">%4</a>)<br>%5</p>")
                .arg(tr("This application uses these libraries under the GNU Lesser General Public License (LGPL):").toHtmlEscaped()
                   , tr("Qt %1, LGPL version 3, %2 The Qt Company Ltd. and other contributors").arg(qtVersion, copyright).toHtmlEscaped()
                   , qtSource
                   , tr("source code").toHtmlEscaped()
                   , tr("Qt Advanced Docking System, LGPL version 2.1, %1 2017 Uwe Kindler").arg(copyright).toHtmlEscaped());
    return text;
}

void MdiMainWindow::onHelpAbout()
{
    QMessageBox::about(this, tr("About Lusan"), aboutText());
}

void MdiMainWindow::onHelpOpenPage()
{
    const QAction* action{ qobject_cast<const QAction*>(sender()) };
    if (action == nullptr)
        return;

    const QUrl url{ action->data().toUrl() };
    if (QDesktopServices::openUrl(url) == false)
    {
        // The address is selectable, so it can be copied into a browser by hand.
        QMessageBox box(QMessageBox::Information, tr("Lusan"), tr("The web browser could not be started. The page is at:"), QMessageBox::Ok, this);
        box.setInformativeText(url.toString());
        box.setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
        box.exec();
    }
}

QAction* MdiMainWindow::_addHelpPage(const QString& text, const QString& statusTip, const QString& address)
{
    if (address.isEmpty())
        return nullptr;

    QAction* action{ mHelpMenu->addAction(text, this, &MdiMainWindow::onHelpOpenPage) };
    action->setStatusTip(statusTip);
    action->setData(QUrl(address));
    return action;
}

void MdiMainWindow::_createHelpMenu()
{
    mHelpMenu = menuBar()->addMenu(tr("&Help"));

    QAction* documentation{ _addHelpPage(tr("&Documentation"), tr("Open the user documentation in the web browser"), NEAppEdition::documentationUrl()) };
    _addHelpPage(tr("&Getting Started"), tr("Open the guide for the first start in the web browser"), NEAppEdition::gettingStartedUrl());
    _addHelpPage(tr("Release &Notes"), tr("Open the release notes in the web browser"), NEAppEdition::releaseNotesUrl());
    mHelpMenu->addSeparator();
    _addHelpPage(tr("&Report an Issue") + QChar(0x2026), tr("Open the form to report an issue in the web browser"), NEAppEdition::issuesUrl());
    mHelpMenu->addSeparator();
    LusanExtensions::populateMenu(NELusanExt::eAnchor::HelpEnd, *mHelpMenu, *this);

    // F1 opens the documentation, unless an entry of an extension has the key.
    const QKeySequence helpKey(Qt::Key_F1);
    const QList<QAction*> entries{ mHelpMenu->actions() };
    const bool isTaken{ std::any_of(entries.cbegin(), entries.cend(), [&helpKey](const QAction* entry) { return entry->shortcuts().contains(helpKey); }) };
    if ((documentation != nullptr) && (isTaken == false))
    {
        documentation->setShortcut(helpKey);
    }

    QAction* aboutQt{ mHelpMenu->addAction(tr("About &Qt"), qApp, &QApplication::aboutQt) };
    aboutQt->setStatusTip(tr("Show the version and the license of the Qt library"));
    aboutQt->setMenuRole(QAction::AboutQtRole);

    mActHelpAbout = mHelpMenu->addAction(tr("&About Lusan"), this, &MdiMainWindow::onHelpAbout);
    mActHelpAbout->setStatusTip(tr("Show the application's About box"));
    mActHelpAbout->setMenuRole(QAction::AboutRole);
}

bool MdiMainWindow::hasRecentFiles()
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    const int count = settings.beginReadArray(recentFilesKey());
    settings.endArray();
    return count > 0;
}

void MdiMainWindow::appendToRecentFiles(const QString& fileName)
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());

    const QStringList oldRecentFiles = readRecentFiles(settings);
    QStringList recentFiles = oldRecentFiles;
    recentFiles.removeAll(fileName);
    recentFiles.prepend(fileName);
    if (oldRecentFiles != recentFiles)
    {
        writeRecentFiles(recentFiles, settings);
    }

    setRecentFilesVisibility(!recentFiles.isEmpty());
}

void MdiMainWindow::setRecentFilesVisibility(bool visible)
{
    mActFileRecent->setVisible(visible);
    mFileSeparator->setVisible(visible);
}

void MdiMainWindow::onShowMenuRecent()
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());

    const QStringList recentFiles = readRecentFiles(settings);
    const int count = qMin(int(MaxRecentFiles), recentFiles.size());
    int i = 0;
    for (; i < count; ++i)
    {
        const QString fileName = QFileInfo(recentFiles.at(i)).fileName();
        mActsRecentFiles[i]->setText(tr("&%1 %2").arg(i + 1).arg(fileName));
        mActsRecentFiles[i]->setData(recentFiles.at(i));
        mActsRecentFiles[i]->setVisible(true);
    }

    for (; i < MaxRecentFiles; ++i)
    {
        mActsRecentFiles[i]->setVisible(false);
    }
}

void MdiMainWindow::onShowMenuWindow()
{
    mWindowMenu->clear();
    mWindowMenu->addAction(&mActFileClose);
    mWindowMenu->addAction(&mActFileCloseOthers);
    mWindowMenu->addAction(&mActFileCloseAll);
    mWindowMenu->addSeparator();
    mWindowMenu->addAction(&mActWindowsNext);
    mWindowMenu->addAction(&mActWindowsPrev);
    mWindowMenu->addAction(&mActWindowMenuSeparator);

    QList<QMdiSubWindow*> windows = mMdiArea.subWindowList();
    MdiChild* active = activeMdiChild();
    mActFileCloseOthers.setEnabled((active != nullptr) && (active->isClosing() == false) && (countOpenSubWindows(mMdiArea) > 1));
    mActWindowMenuSeparator.setVisible(!windows.isEmpty());

    for (int i = 0; i < windows.size(); ++i)
    {
        QMdiSubWindow* mdiSubWindow = windows.at(i);
        MdiChild* child = qobject_cast<MdiChild*>(mdiSubWindow->widget());

        QString text;
        if (i < 9)
        {
            text = tr("&%1 %2").arg(i + 1).arg(child->userFriendlyCurrentFile());
        }
        else
        {
            text = tr("%1 %2").arg(i + 1).arg(child->userFriendlyCurrentFile());
        }

        QAction* action = mWindowMenu->addAction(  text
                                                , mdiSubWindow
                                                , [this, mdiSubWindow]() {
                                                    mMdiArea.setActiveSubWindow(mdiSubWindow);
                                                    }
        );

        action->setCheckable(true);
        action->setChecked(child == active);
    }
}

void MdiMainWindow::onMdiChildClosed(MdiChild* mdiChild)
{
    if ((mdiChild != nullptr) && (MdiChild::MdiLogViewer == mdiChild->getMdiWindowType()))
    {
        mLogViewer = nullptr;
        mLiveLogWnd = nullptr;
    }

    MdiChild* active = activeMdiChild();
    mActFileCloseOthers.setEnabled((active != nullptr) && (active->isClosing() == false) && (countOpenSubWindows(mMdiArea) > 1));

    // The window is still in the MDI area until it is deleted, and it is already marked closing,
    // so re-syncing here is what drops it from the panels that list the open documents.
    syncDesignWidgets();
    refreshDocumentWatch();
    emit signalMdiWindowClosed(mdiChild);
}

void MdiMainWindow::onWorkspacePathsChanged(const QStringList& paths)
{
    if (paths.isEmpty() == false)
    {
        checkOpenDocuments();
    }
}

void MdiMainWindow::checkOpenDocuments()
{
    // The prompts run a nested event loop, and a window can be deleted while one is up, so the
    // documents to check are collected first and each is re-checked before it is used.
    QList<QPointer<MdiChild> > affected;
    const QList<QMdiSubWindow*> subWindows = mMdiArea.subWindowList();
    for (QMdiSubWindow* window : subWindows)
    {
        MdiChild* child = (window != nullptr) ? qobject_cast<MdiChild*>(window->widget()) : nullptr;
        if ((child != nullptr) && (child->isClosing() == false) && (child->isAnyLogViewerWindow() == false) && (child->currentFile().isEmpty() == false))
        {
            affected.append(QPointer<MdiChild>(child));
        }
    }

    if (affected.isEmpty())
        return;

    QTimer::singleShot(DocumentChangeSettleMs, this, [this, affected]()
    {
        if (mCheckingDocuments)
        {
            mRecheckDocuments = true;
            return;
        }

        mCheckingDocuments = true;
        refreshDocumentWatch();
        for (const QPointer<MdiChild>& child : affected)
        {
            if ((child.isNull() == false) && (child->isClosing() == false))
            {
                child->checkFileOnDisk();
            }
        }

        mCheckingDocuments = false;
        if (mRecheckDocuments)
        {
            mRecheckDocuments = false;
            checkOpenDocuments();
        }
    });
}

void MdiMainWindow::refreshDocumentWatch()
{
    if (WorkspaceWatcher::watchesSubtree())
        return;

    QStringList wanted;
    const QList<QMdiSubWindow*> subWindows = mMdiArea.subWindowList();
    for (QMdiSubWindow* window : subWindows)
    {
        MdiChild* child = (window != nullptr) ? qobject_cast<MdiChild*>(window->widget()) : nullptr;
        if ((child == nullptr) || child->isClosing() || child->isAnyLogViewerWindow() || child->currentFile().isEmpty())
            continue;

        // The file and every folder up to the workspace root, so a renamed or deleted folder is seen.
        QString path{ WorkspaceWatcher::normalizePath(child->currentFile()) };
        while (mWorkspaceWatcher.isUnderRoot(path) && (wanted.contains(path) == false))
        {
            wanted.append(path);
            const QString parent{ QFileInfo(path).path() };
            if (parent == path)
                break;

            path = parent;
        }
    }

    mWorkspaceWatcher.setClientPaths(QStringLiteral("documents"), wanted);
}

bool MdiMainWindow::reopenDocument(MdiChild& child)
{
    const QString path = child.currentFile();
    if (path.isEmpty())
    {
        return false;
    }

    // The reload deliberately drops what the editor holds, so the close must not ask about it.
    child.setModified(false);
    QMdiSubWindow* window = child.getMdiSubwindow();
    if (window != nullptr)
    {
        window->close();
    }
    else
    {
        child.close();
    }

    // The closed window is still alive until its deferred deletion runs, and openFile() would
    // simply activate it again; open the file once the event loop has let it go.
    QTimer::singleShot(0, this, [this, path]() { openFile(path); });
    return true;
}

void MdiMainWindow::onSubWindowActivated(QMdiSubWindow* mdiSubWindow)
{
    MdiChild * mdiActive = mdiSubWindow != nullptr ? qobject_cast<MdiChild *>(mdiSubWindow->widget()) : nullptr;
    bool hasMdiChild = (mdiActive != nullptr);
    // Where-used and Go to Declaration are FSM-only; Find and Problem stepping are per-view.
    const bool isStateMachine = (qobject_cast<StateMachine*>(mdiActive) != nullptr);
    const bool isLogWindow = hasMdiChild && mdiActive->isAnyLogViewerWindow();
    const bool canFind = hasMdiChild && mdiActive->canFind();
    const bool canStepProblem = hasMdiChild && (mdiActive->canStepProblem() || (mdiActive->documentModel() != nullptr));
    // A source viewer shows a file Lusan does not own and cannot change, so the commands that
    // would write to it are off rather than enabled and inert.
    const bool isWritable = hasMdiChild && (mdiActive->isSourceViewerWindow() == false) && (mdiActive->isToolViewWindow() == false);
    mActFileSave.setEnabled(isWritable && (isLogWindow == false));
    mActFileSaveAs.setEnabled(isWritable);
    mActFileSaveAs.setText(isLogWindow ? tr("Save a &Copy As...") : tr("Save &As..."));
    mActEditFind.setEnabled(canFind);
    mActEditFindNext.setEnabled(canFind);
    mActEditFindPrev.setEnabled(canFind);
    mActEditNextProblem.setEnabled(canStepProblem);
    mActEditPrevProblem.setEnabled(canStepProblem);
    mActEditWhereUsed.setEnabled(isStateMachine);
    mActEditGotoDef.setEnabled(isStateMachine);
    mActFileClose.setEnabled(hasMdiChild);
    mActFileCloseOthers.setEnabled(hasMdiChild && (countOpenSubWindows(mMdiArea) > 1));
    mActFileCloseAll.setEnabled(hasMdiChild);
    mActWindowsNext.setEnabled(hasMdiChild);
    mActWindowsPrev.setEnabled(hasMdiChild);
    mActWindowMenuSeparator.setVisible(hasMdiChild);

    // Undo/Redo and edit-action enablement follow the active child; re-wire live connections
    // on every activation (inert for views that keep the base defaults).
    disconnect(mCanUndoConn);
    disconnect(mCanRedoConn);
    disconnect(mEditActionsConn);
    mActEditUndo.setEnabled(hasMdiChild && mdiActive->canUndo());
    mActEditRedo.setEnabled(hasMdiChild && mdiActive->canRedo());
    if (hasMdiChild)
    {
        mCanUndoConn = connect(mdiActive, &MdiChild::signalCanUndoChanged, &mActEditUndo, &QAction::setEnabled);
        mCanRedoConn = connect(mdiActive, &MdiChild::signalCanRedoChanged, &mActEditRedo, &QAction::setEnabled);
        mEditActionsConn = connect(mdiActive, &MdiChild::signalEditActionsChanged, this, &MdiMainWindow::_updateEditActions);
    }

    if (mdiActive != nullptr)
    {
        mdiActive->onWindowActivated();
    }

    _updateEditActions();
    _updateSchemaIndicator(mdiActive);
    syncDesignWidgets();
    emit signalMdiWindowActivated(mdiActive);
}

void MdiMainWindow::onWarmupServiceInterface()
{
    if (mSIWarmupDone)
        return;

    mSIWarmupDone = true;
    DataTypeFactory::warmup();

    // Switching the workspace builds a new main window in the running process, where the
    // throwaway page has nothing left to warm up.
    static bool _pageWarmed{ false };
    if (_pageWarmed)
        return;

    _pageWarmed = true;
    DataTypeDocumentModel warmupDoc;
    DataTypePage warmupPage(warmupDoc.getDataTypeModel(), QString());
}

void MdiMainWindow::onShowMenuTheme()
{
    if (mThemeActions == nullptr)
        return;

    const int current = static_cast<int>(LusanApplication::getOptions().getTheme());
    const QList<QAction*> actions = mThemeActions->actions();
    for (QAction* action : actions)
    {
        action->setChecked(action->data().toInt() == current);
    }
}

void MdiMainWindow::onThemeSelected(QAction* action)
{
    if (action == nullptr)
        return;

    OptionsManager& options = LusanApplication::getOptions();
    const OptionsManager::eAppTheme theme = static_cast<OptionsManager::eAppTheme>(action->data().toInt());
    if (theme == options.getTheme())
        return;

    options.setTheme(theme);
    options.writeOptions();
    LusanApplication::applyConfiguredTheme();
}

MdiChild* MdiMainWindow::createMdiChild(const QString& filePath /*= QString()*/)
{
    MdiChild* result{nullptr};
    QFileInfo info(filePath);
    QString ext{info.suffix()};
    if (ext == ServiceInterface::fileExtension())
    {
        result = createServiceInterfaceView(filePath);
    }
    else if (ext == StateMachine::fileExtension())
    {
        result = createStateMachineView(filePath);
    }
    else if (ext == DataTypeDocument::fileExtension())
    {
        result = createDataTypeView(filePath);
    }
    else if (ext == OfflineLogViewer::fileExtension())
    {
        result = createOfflineLogViewer(filePath, false);
    }
    else
    {
        // Everything Lusan has no editor for: the C and C++ sources and headers the navigation
        // tree lists, and whatever else is picked in the Open dialog.
        result = createSourceViewer(filePath);
    }

    return result;
}

ServiceInterface* MdiMainWindow::createServiceInterfaceView(const QString& filePath /*= QString()*/)
{
    ServiceInterface* child = new ServiceInterface(this, filePath, &mMdiArea);
    if ((filePath.isEmpty() == false) && (child->openSucceeded() == false))
    {
        const QString reason{ child->openError() };
        delete child;
        QMessageBox::warning( this
                            , tr("Invalid Service Interface")
                            , tr("Failed to read the service interface file:\n%1\n\n%2").arg(filePath, reason.isEmpty() ? tr("The file is not accessible or has invalid format.") : reason));
        return nullptr;
    }

    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);
    mdiSub->setWindowIcon(NELusanCommon::iconServiceInterface(NELusanCommon::SizeSmall));
    child->setCurrentFile(filePath);
    mMdiArea.setActiveSubWindow(mdiSub);
    mdiSub->showMaximized();
    return child;
}

StateMachine* MdiMainWindow::createStateMachineView(const QString& filePath /*= QString()*/)
{
    QString sourcePath;
    if (filePath.isEmpty() == false)
    {
        QString autosavePath;
        if (StateMachineData::hasRecoverableAutosave(filePath, &autosavePath))
        {
            QMessageBox recovery(this);
            recovery.setWindowTitle(tr("State Machine Recovery"));
            recovery.setIcon(QMessageBox::Question);
            recovery.setText(tr("Unsaved changes were found for:\n%1").arg(filePath));
            recovery.setInformativeText(tr("Do you want to restore data from:\n%1").arg(autosavePath));
            QPushButton* restore = recovery.addButton(tr("Restore"), QMessageBox::AcceptRole);
            QPushButton* discard = recovery.addButton(tr("Discard"), QMessageBox::DestructiveRole);
            QPushButton* cancel  = recovery.addButton(QMessageBox::Cancel);
            // Size the box before showing it. QMessageBox pins its size in showEvent, by which
            // time the native window still carries the default geometry and a debug Qt complains.
            recovery.adjustSize();
            recovery.exec();

            if (recovery.clickedButton() == cancel)
            {
                return nullptr;
            }
            else if (recovery.clickedButton() == restore)
            {
                sourcePath = autosavePath;
            }
            else if (recovery.clickedButton() == discard)
            {
                StateMachineData::removeAutosave(filePath);
            }
        }
    }

    StateMachine* child = new StateMachine(this, filePath, sourcePath, &mMdiArea);
    if ((filePath.isEmpty() == false) && (child->openSucceeded() == false))
    {
        const QString reason{ child->openError() };
        delete child;
        QMessageBox::warning(this,
                             tr("Invalid State Machine"),
                             tr("Failed to read the state machine file:\n%1\n\n%2")
                                 .arg(sourcePath.isEmpty() ? filePath : sourcePath, reason.isEmpty() ? tr("The file is not accessible or has invalid format.") : reason));
        return nullptr;
    }

    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);
    mdiSub->setWindowIcon(NELusanCommon::iconStateMachine(NELusanCommon::SizeSmall));
    child->setCurrentFile(filePath);
    mMdiArea.setActiveSubWindow(mdiSub);
    mdiSub->showMaximized();
    return child;
}

DataTypeDocument* MdiMainWindow::createDataTypeView(const QString& filePath /*= QString()*/)
{
    DataTypeDocument* child = new DataTypeDocument(this, filePath, &mMdiArea);
    if ((filePath.isEmpty() == false) && (child->openSucceeded() == false))
    {
        const QString reason{ child->openError() };
        delete child;
        QMessageBox::warning( this
                            , tr("Invalid Data Type Document")
                            , tr("Failed to read the data type file:\n%1\n\n%2").arg(filePath, reason.isEmpty() ? tr("The file is not accessible or has invalid format.") : reason));
        return nullptr;
    }

    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);
    mdiSub->setWindowIcon(NELusanCommon::iconDataTypeDocument(NELusanCommon::SizeSmall));
    child->setCurrentFile(filePath);
    mMdiArea.setActiveSubWindow(mdiSub);
    mdiSub->showMaximized();
    return child;
}

LiveLogViewer* MdiMainWindow::createLogViewerView(const QString& filePath /*= QString()*/)
{
    LiveLogViewer* child = new LiveLogViewer(this, &mMdiArea);
    LusanExtensions::attachLogViewer(*child, *this);
    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);
    mdiSub->setWindowIcon(NELusanCommon::iconLiveLogWindow(NELusanCommon::SizeSmall));
    child->setCurrentFile(filePath);
    mdiSub->showMaximized();
    mNaviDock.showPanel(NavigationDock::eNaviWindow::NaviLiveLogs);
    return child;
}

OfflineLogViewer* MdiMainWindow::createOfflineLogViewer(const QString& filePath, bool cloneLive)
{
    OfflineLogViewer* child = cloneLive && (mLogViewer != nullptr) ? new OfflineLogViewer(this, *mLogViewer, &mMdiArea) : new OfflineLogViewer(this, &mMdiArea);
    LusanExtensions::attachLogViewer(*child, *this);
    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);
    mdiSub->setWindowIcon(NELusanCommon::iconOfflineLogWindow(NELusanCommon::SizeSmall));
    child->setCurrentFile(child->currentFile());
    mdiSub->showMaximized();
    mNaviDock.showPanel(NavigationDock::NaviOfflineLogs);
    mOutputDock.showLogging();
    OfflineLogsModel* logModel = static_cast<OfflineLogsModel *>(child->getLoggingModel());
    mNaviDock.getOfflineScopes().setLoggingModel(logModel);
    if (filePath.isEmpty() == false)
    {
        child->openDatabase(filePath);
    }

    return child;
}

SourceViewer* MdiMainWindow::createSourceViewer(const QString& filePath)
{
    SourceViewer* child = new SourceViewer(this, filePath, &mMdiArea);
    if (child->openSucceeded() == false)
    {
        const QString reason{ child->errorText() };
        delete child;
        QMessageBox::warning( this
                            , tr("Cannot Show File")
                            , tr("Lusan cannot show this file:\n%1\n\n%2").arg(filePath, reason));
        return nullptr;
    }

    QMdiSubWindow* mdiSub = mMdiArea.addSubWindow(child);
    child->setMdiSubwindow(mdiSub);

    // The platform's own icon for the file type: there is no Lusan icon for "some source file",
    // and the shell already has one the user recognises.
    mdiSub->setWindowIcon(QFileIconProvider().icon(QFileInfo(filePath)));
    child->setCurrentFile(filePath);
    mMdiArea.setActiveSubWindow(mdiSub);
    mdiSub->showMaximized();
    return child;
}

inline void MdiMainWindow::initAction(QAction& act, const QIcon& icon, QString txt)
{
    act.setParent(this);
    act.setText(txt);
    act.setIcon(icon);
}

void MdiMainWindow::_createActions()
{
    initAction(mActNewWorkspace, NELusanCommon::iconNewWorkspace(NELusanCommon::SizeBig), tr("New &Workspace"));
    mActNewWorkspace.setStatusTip(tr("Create a new workspace, restarts application"));
    connect(&mActNewWorkspace, &QAction::triggered, this, [](){LusanApplication::newWorkspace();});
    
    initAction(mActFileNewSI, NELusanCommon::iconServiceInterface(NELusanCommon::SizeBig), tr("New Service &Interface"));
    mActFileNewSI.setShortcut(QKeyCombination(Qt::Modifier::CTRL | Qt::Modifier::SHIFT, Qt::Key::Key_I));
    mActFileNewSI.setStatusTip(tr("Create a new service interface file"));
    connect(&mActFileNewSI, &QAction::triggered, this, &MdiMainWindow::onFileNewSI);

    initAction(mActFileNewFSM, NELusanCommon::iconStateMachine(NELusanCommon::SizeBig), tr("New State &Machine"));
    mActFileNewFSM.setShortcut(QKeyCombination(Qt::Modifier::CTRL | Qt::Modifier::SHIFT, Qt::Key::Key_M));
    mActFileNewFSM.setStatusTip(tr("Create a new state machine file"));
    connect(&mActFileNewFSM, &QAction::triggered, this, &MdiMainWindow::onFileNewFSM);

    initAction(mActFileNewDT, NELusanCommon::iconDataTypeDocument(NELusanCommon::SizeBig), tr("New &Data Types"));
    mActFileNewDT.setShortcut(QKeyCombination(Qt::Modifier::CTRL | Qt::Modifier::SHIFT, Qt::Key::Key_T));
    mActFileNewDT.setStatusTip(tr("Create a new data type document"));
    connect(&mActFileNewDT, &QAction::triggered, this, &MdiMainWindow::onFileNewDT);

    initAction(mActFileNewLog, NELusanCommon::iconNewLiveLogs(NELusanCommon::SizeBig), tr("New &Live Logs"));
    mActFileNewLog.setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_L));
    mActFileNewLog.setStatusTip(tr("Create a new live logs"));
    connect(&mActFileNewLog, &QAction::triggered, this, [this]() {mNaviDock.showPanel(NavigationDock::NaviLiveLogs); signalNewLiveLog();});
    
    initAction(mActFileOpen, NELusanCommon::iconOpenFile(NELusanCommon::SizeBig), tr("&Open..."));
    mActFileOpen.setShortcuts(QKeySequence::Open);
    mActFileOpen.setStatusTip(tr("Open an existing file"));
    connect(&mActFileOpen, &QAction::triggered, this, &MdiMainWindow::onFileOpen);
    
    initAction(mActFileOfflineLog, NELusanCommon::iconNewOfflineLogs(NELusanCommon::SizeBig), tr("Open O&ffline Logs"));
    // Ctrl+F is reserved for Edit > Find (document search); offline logs move to Ctrl+Shift+O.
    mActFileOfflineLog.setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_O));
    mActFileOfflineLog.setStatusTip(tr("Open offline logs"));
    connect(&mActFileOfflineLog, &QAction::triggered, this, [this]() {mNaviDock.showPanel(NavigationDock::NaviOfflineLogs); signalOpenOfflineLog();});
    
    initAction(mActFileSave, NELusanCommon::iconSaveDocument(NELusanCommon::SizeBig), tr("&Save"));
    mActFileSave.setShortcuts(QKeySequence::Save);
    mActFileSave.setStatusTip(tr("Save the document to disk"));
    connect(&mActFileSave, &QAction::triggered, this, &MdiMainWindow::onFileSave);

    initAction(mActFileSaveAs, NELusanCommon::iconSaveAsDocument(NELusanCommon::SizeBig), tr("Save &As..."));
    mActFileSaveAs.setShortcut(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_S));
    mActFileSaveAs.setStatusTip(tr("Save the document under a new name"));
    connect(&mActFileSaveAs, &QAction::triggered, this, &MdiMainWindow::onFileSaveAs);

    initAction(mActFileClose, QIcon(), tr("Clos&e"));
    mActFileClose.setShortcuts({ QKeySequence(Qt::CTRL | Qt::Key_W), QKeySequence(Qt::CTRL | Qt::Key_F4) });
    mActFileClose.setStatusTip(tr("Close the active window"));
    connect(&mActFileClose, &QAction::triggered, &mMdiArea, &QMdiArea::closeActiveSubWindow);

    initAction(mActFileCloseOthers, QIcon(), tr("Close &Others"));
    mActFileCloseOthers.setStatusTip(tr("Close all windows except the active window"));
    connect(&mActFileCloseOthers, &QAction::triggered, this, &MdiMainWindow::onFileCloseOthers);

    initAction(mActFileCloseAll, QIcon(), tr("Close &All"));
    mActFileCloseAll.setStatusTip(tr("Close all the windows"));
    connect(&mActFileCloseAll, &QAction::triggered, &mMdiArea, &QMdiArea::closeAllSubWindows);

    initAction(mActFileExit, NELusanCommon::iconApplicationExit(NELusanCommon::SizeBig), tr("E&xit"));
    mActFileExit.setParent(qApp);
    mActFileExit.setShortcuts(QKeySequence::Quit);
    mActFileExit.setStatusTip(tr("Exit the application"));
    connect(&mActFileExit, &QAction::triggered, qApp, &QApplication::closeAllWindows);
    
    initAction(mActEditCut, NELusanCommon::iconCut(NELusanCommon::SizeBig), tr("Cu&t"));
    mActEditCut.setShortcuts(QKeySequence::Cut);
    mActEditCut.setStatusTip(tr("Cut the current selection's contents to the clipboard"));
    mActEditCut.setEnabled(false);
    connect(&mActEditCut, &QAction::triggered, this, &MdiMainWindow::onEditCut);

    initAction(mActEditCopy, NELusanCommon::iconCopy(NELusanCommon::SizeBig), tr("&Copy"));
    mActEditCopy.setShortcuts(QKeySequence::Copy);
    mActEditCopy.setShortcutContext(Qt::ApplicationShortcut);
    mActEditCopy.setStatusTip(tr("Copy the current selection's contents to the clipboard"));
    mActEditCopy.setEnabled(false);
    connect(&mActEditCopy, &QAction::triggered, this, &MdiMainWindow::onEditCopy);

    initAction(mActEditPaste, NELusanCommon::iconPaste(NELusanCommon::SizeBig), tr("&Paste"));
    mActEditPaste.setShortcuts(QKeySequence::Paste);
    mActEditPaste.setStatusTip(tr("Paste the clipboard's contents into the current selection"));
    mActEditPaste.setEnabled(false);
    connect(&mActEditPaste, &QAction::triggered, this, &MdiMainWindow::onEditPaste);

    initAction(mActEditUndo, NELusanCommon::iconEditUndo(NELusanCommon::SizeBig), tr("&Undo"));
    mActEditUndo.setShortcuts(QKeySequence::Undo);
    mActEditUndo.setStatusTip(tr("Undo the last edit"));
    mActEditUndo.setEnabled(false);
    connect(&mActEditUndo, &QAction::triggered, this, &MdiMainWindow::onEditUndo);
    
    initAction(mActEditRedo, NELusanCommon::iconEditRedo(NELusanCommon::SizeBig), tr("&Redo"));
    mActEditRedo.setShortcuts(QKeySequence::Redo);
    mActEditRedo.setStatusTip(tr("Redo the last undone edit"));
    mActEditRedo.setEnabled(false);
    connect(&mActEditRedo, &QAction::triggered, this, &MdiMainWindow::onEditRedo);

    initAction(mActEditFind, NELusanCommon::iconSearch(NELusanCommon::SizeBig), tr("&Find..."));
    mActEditFind.setShortcut(QKeySequence::Find);
    mActEditFind.setStatusTip(tr("Find text or elements in the active window"));
    mActEditFind.setEnabled(false);
    connect(&mActEditFind, &QAction::triggered, this, &MdiMainWindow::onEditFind);

    initAction(mActEditFindNext, NELusanCommon::iconStepNext(NELusanCommon::SizeBig), tr("Find &Next"));
    mActEditFindNext.setShortcut(QKeySequence(Qt::Key_F3));
    mActEditFindNext.setStatusTip(tr("Find the next match"));
    mActEditFindNext.setEnabled(false);
    connect(&mActEditFindNext, &QAction::triggered, this, &MdiMainWindow::onEditFindNext);

    initAction(mActEditFindPrev, NELusanCommon::iconStepPrevious(NELusanCommon::SizeBig), tr("Find Pre&vious"));
    mActEditFindPrev.setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F3));
    mActEditFindPrev.setStatusTip(tr("Find the previous match"));
    mActEditFindPrev.setEnabled(false);
    connect(&mActEditFindPrev, &QAction::triggered, this, &MdiMainWindow::onEditFindPrev);

    initAction(mActEditNextProblem, QIcon(), tr("Next Pr&oblem"));
    mActEditNextProblem.setShortcut(QKeySequence(Qt::Key_F8));
    mActEditNextProblem.setStatusTip(tr("Step to the next error or warning"));
    mActEditNextProblem.setEnabled(false);
    connect(&mActEditNextProblem, &QAction::triggered, this, &MdiMainWindow::onEditNextProblem);

    initAction(mActEditPrevProblem, QIcon(), tr("Previous Pro&blem"));
    mActEditPrevProblem.setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F8));
    mActEditPrevProblem.setStatusTip(tr("Step to the previous error or warning"));
    mActEditPrevProblem.setEnabled(false);
    connect(&mActEditPrevProblem, &QAction::triggered, this, &MdiMainWindow::onEditPrevProblem);

    initAction(mActEditWhereUsed, NELusanCommon::iconSearchUsages(NELusanCommon::SizeBig), tr("Find &Usages"));
    mActEditWhereUsed.setShortcut(QKeySequence(Qt::SHIFT | Qt::Key_F12));
    mActEditWhereUsed.setStatusTip(tr("List everywhere the selected entry is referenced"));
    mActEditWhereUsed.setEnabled(false);
    connect(&mActEditWhereUsed, &QAction::triggered, this, &MdiMainWindow::onEditWhereUsed);

    initAction(mActEditGotoDef, NELusanCommon::iconGotoDefinition(NELusanCommon::SizeBig), tr("Go to &Declaration"));
    mActEditGotoDef.setShortcut(QKeySequence(Qt::Key_F12));
    mActEditGotoDef.setStatusTip(tr("Go to the declaration referenced by the selected state or transition"));
    mActEditGotoDef.setEnabled(false);
    connect(&mActEditGotoDef, &QAction::triggered, this, &MdiMainWindow::onEditGotoDef);

    initAction(mActViewNavigator, NELusanCommon::iconViewNavigationWindow(NELusanCommon::SizeBig), tr("&Navigation Window"));
    mActViewNavigator.setCheckable(true);
    mActViewNavigator.setStatusTip(tr("View Navigation Window"));
    connect(&mActViewNavigator, &QAction::triggered, this, [this](bool checked) {
        if (checked)
            showDock(mNaviDockWidget);
        else if (mNaviDockWidget != nullptr)
            mNaviDockWidget->toggleView(false);
    });

    initAction(mActViewOutput, NELusanCommon::iconViewOutputWindow(NELusanCommon::SizeBig), tr("&Output Window"));
    mActViewOutput.setCheckable(true);
    mActViewOutput.setShortcut(QKeyCombination(Qt::Modifier::CTRL, Qt::Key::Key_J));
    mActViewOutput.setStatusTip(tr("View Output Window"));
    connect(&mActViewOutput, &QAction::triggered, this, [this](bool checked) {
        if (checked)
            showDock(mOutputDockWidget);
        else if (mOutputDockWidget != nullptr)
            mOutputDockWidget->toggleView(false);
    });

    initAction(mActToolsOptions, NELusanCommon::iconSettings(NELusanCommon::SizeBig), tr("&Options"));
    mActToolsOptions.setStatusTip(tr("View Workspace Options"));
    connect(&mActToolsOptions, &QAction::triggered, this, &MdiMainWindow::onToolsOptions);

    initAction(mActWindowsNext, QIcon(), tr("Ne&xt"));
    mActWindowsNext.setShortcuts(QKeySequence::NextChild);
    mActWindowsNext.setStatusTip(tr("Move the focus to the next window"));
    connect(&mActWindowsNext, &QAction::triggered, &mMdiArea, &QMdiArea::activateNextSubWindow);

    initAction(mActWindowsPrev, QIcon(), tr("Pre&vious"));
    mActWindowsPrev.setShortcuts(QKeySequence::PreviousChild);
    mActWindowsPrev.setStatusTip(tr("Move the focus to the previous window"));
    connect(&mActWindowsPrev, &QAction::triggered, &mMdiArea, &QMdiArea::activatePreviousSubWindow);
    
    mActWindowMenuSeparator.setSeparator(true);
}

void MdiMainWindow::_createMenus()
{
    mFileMenu = menuBar()->addMenu(tr("&File"));
    mFileMenu->addAction(&mActFileNewSI);
    mFileMenu->addAction(&mActFileNewFSM);
    mFileMenu->addAction(&mActFileNewDT);
    mFileMenu->addAction(&mActFileNewLog);
    mFileMenu->addSeparator();
    mFileMenu->addAction(&mActFileOpen);
    mFileMenu->addAction(&mActFileOfflineLog);
    LusanExtensions::populateMenu(NELusanExt::eAnchor::FileOpen, *mFileMenu, *this);
    mFileMenu->addSeparator();
    mFileMenu->addAction(&mActFileSave);
    mFileMenu->addAction(&mActFileSaveAs);
    mFileMenu->addAction(&mActFileClose);
    mFileSeparator = mFileMenu->addSeparator();

    QMenu* recentMenu = mFileMenu->addMenu(tr("Recent..."));
    connect(recentMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuRecent);
    mActFileRecent = recentMenu->menuAction();
    for (int i = 0; i < MaxRecentFiles; ++i)
    {
        mActsRecentFiles[i] = recentMenu->addAction(QString(), this, &MdiMainWindow::onFileOpenRecent);
        mActsRecentFiles[i]->setVisible(false);
    }

    setRecentFilesVisibility(MdiMainWindow::hasRecentFiles());
    mFileMenu->addSeparator();
    mFileMenu->addAction(&mActNewWorkspace);
    mWorkspacesMenu = mFileMenu->addMenu(tr("S&witch Workspace"));
    connect(mWorkspacesMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuWorkspaces);
    LusanExtensions::populateMenu(NELusanExt::eAnchor::FileEnd, *mFileMenu, *this);
    mFileMenu->addSeparator();
    mFileMenu->addAction(&mActFileExit);

    mEditMenu = menuBar()->addMenu(tr("&Edit"));
    connect(mEditMenu, &QMenu::aboutToShow, this, &MdiMainWindow::_updateEditActions);
    mEditMenu->addAction(&mActEditUndo);
    mEditMenu->addAction(&mActEditRedo);
    mEditMenu->addSeparator();
    mEditMenu->addAction(&mActEditCut);
    mEditMenu->addAction(&mActEditCopy);
    mEditMenu->addAction(&mActEditPaste);
    mEditMenu->addSeparator();
    mEditMenu->addAction(&mActEditFind);
    mEditMenu->addAction(&mActEditFindNext);
    mEditMenu->addAction(&mActEditFindPrev);
    mEditMenu->addSeparator();
    mEditMenu->addAction(&mActEditNextProblem);
    mEditMenu->addAction(&mActEditPrevProblem);
    mEditMenu->addSeparator();
    mEditMenu->addAction(&mActEditWhereUsed);
    mEditMenu->addAction(&mActEditGotoDef);
    LusanExtensions::populateMenu(NELusanExt::eAnchor::EditEnd, *mEditMenu, *this);

    mViewMenu = menuBar()->addMenu(tr("&View"));

    // View > Navigation: the navigation dock, its explorer tabs, and the design widgets once moved
    // here. Every entry is checkable and refreshed from the live state when the menu opens.
    mNavigationMenu = mViewMenu->addMenu(tr("&Navigation"));
    connect(mNavigationMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuNavigation);

    mActNavWindow = mNavigationMenu->addAction(tr("Navigation &Window"));
    mActNavWindow->setCheckable(true);
    connect(mActNavWindow, &QAction::toggled, this, [this](bool on) {
        if (mNaviDockWidget != nullptr)
        {
            mNaviDockWidget->toggleView(on);
        }
    });

    const auto addNavPanel = [this](const QString& text, NavigationDock::eNaviWindow navi) -> QAction* {
        QAction* act = mNavigationMenu->addAction(text);
        act->setCheckable(true);
        act->setShortcut(NavigationDock::panelShortcut(navi));
        connect(act, &QAction::triggered, this, [this, navi]() {
            showNaviPanel(navi);
            onShowMenuNavigation();
        });
        return act;
    };

    mActNavWorkspace   = addNavPanel(tr("Wor&kspace Explorer"), NavigationDock::NaviWorkspace);
    mActNavLiveLogs    = addNavPanel(tr("&Live Logs"),          NavigationDock::NaviLiveLogs);
    mActNavOfflineLogs = addNavPanel(tr("&Offline Logs"),       NavigationDock::NaviOfflineLogs);

    mNavigationMenu->addSeparator();

    mActNavToolbar    = addNavPanel(tr("&Design Toolbar"),           NavigationDock::NaviDesignToolbar);
    mActNavProperties = addNavPanel(tr("State Machine &Properties"), NavigationDock::NaviDesignProperties);
    mActNavOutline    = addNavPanel(tr("State Machine &Outline"),    NavigationDock::NaviDesignOutline);

    mNavigationMenu->addSeparator();

    mActNavCollapse = mNavigationMenu->addAction(tr("&Collapse to Rail"));
    mActNavCollapse->setCheckable(true);
    mActNavCollapse->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
    connect(mActNavCollapse, &QAction::toggled, this, [this](bool on) {
        // The shortcut also serves a closed panel: it brings it back rather than collapsing it.
        if ((mNaviDockWidget != nullptr) && mNaviDockWidget->isClosed())
        {
            showDock(mNaviDockWidget);
            mNaviDock.setContentCollapsed(false);
        }
        else
        {
            mNaviDock.setContentCollapsed(on);
        }
    });

    mActNavLabels = mNavigationMenu->addAction(tr("Show Rail La&bels"));
    mActNavLabels->setCheckable(true);
    connect(mActNavLabels, &QAction::toggled, this, [this](bool on) {
        mNaviDock.setRailLabels(on);
    });

    // View > Design Page: the same three widgets when docked inside the active Design page. Each entry
    // is mutually exclusive with its Navigation counterpart.
    mViewDesignMenu = mViewMenu->addMenu(tr("Design &Page"));
    connect(mViewDesignMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuNavigation);

    mActDsgToolbar = mViewDesignMenu->addAction(tr("&Toolbar"));
    mActDsgToolbar->setCheckable(true);
    connect(mActDsgToolbar, &QAction::toggled, this, [this](bool on) {
        setDesignWidgetPlacement(eDesignWidget::Toolbar, on ? eDesignPlace::InDesign : eDesignPlace::Hidden);
    });

    mActDsgProperties = mViewDesignMenu->addAction(tr("&Properties"));
    mActDsgProperties->setCheckable(true);
    connect(mActDsgProperties, &QAction::toggled, this, [this](bool on) {
        setDesignWidgetPlacement(eDesignWidget::Properties, on ? eDesignPlace::InDesign : eDesignPlace::Hidden);
    });

    mActDsgOutline = mViewDesignMenu->addAction(tr("&Outline"));
    mActDsgOutline->setCheckable(true);
    connect(mActDsgOutline, &QAction::toggled, this, [this](bool on) {
        setDesignWidgetPlacement(eDesignWidget::Outline, on ? eDesignPlace::InDesign : eDesignPlace::Hidden);
    });

    mViewMenu->addSeparator();
    mOutputMenu = mViewMenu->addMenu(tr("&Output"));
    mOutputMenu->addAction(&mActViewOutput);
    connect(mOutputMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuOutput);
    LusanExtensions::populateMenu(NELusanExt::eAnchor::ViewPanels, *mViewMenu, *this);
    mViewMenu->addSeparator();

    mToolbarsMenu = mViewMenu->addMenu(tr("Tool&bars"));

    // Toolbutton Mode: how the FSM drawing toolbar renders its buttons (default Icon Only).
    QSettings toolbarSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    const Qt::ToolButtonStyle savedStyle = static_cast<Qt::ToolButtonStyle>(
            toolbarSettings.value(QStringLiteral("smDesign/toolbarStyle"), static_cast<int>(Qt::ToolButtonIconOnly)).toInt());

    QMenu* modeMenu = mViewMenu->addMenu(tr("Toolbutton &Mode"));
    QActionGroup* modeGroup = new QActionGroup(this);
    modeGroup->setExclusive(true);
    const QList<QPair<QString, Qt::ToolButtonStyle>> modes{
          { tr("&Icon Only"),     Qt::ToolButtonIconOnly }
        , { tr("&Text Only"),     Qt::ToolButtonTextOnly }
        , { tr("Icon &and Text"), Qt::ToolButtonTextBesideIcon }
    };
    for (const QPair<QString, Qt::ToolButtonStyle>& mode : modes)
    {
        QAction* modeAction = modeMenu->addAction(mode.first);
        modeAction->setCheckable(true);
        modeAction->setData(static_cast<int>(mode.second));
        modeAction->setChecked(mode.second == savedStyle);
        modeGroup->addAction(modeAction);
    }

    // The chosen style is persisted; each Design page seeds its in-page toolbar from it when
    // built, and onFsmToolbarStyle() applies a change to the active page's toolbar.
    connect(modeGroup, &QActionGroup::triggered, this, &MdiMainWindow::onFsmToolbarStyle);

    mViewMenu->addSeparator();
    mThemeMenu = mViewMenu->addMenu(tr("&Theme"));
    mThemeActions = new QActionGroup(this);
    mThemeActions->setExclusive(true);
    const QList<OptionsManager::eAppTheme> themes = NEAppThemes::allThemes();
    for (OptionsManager::eAppTheme theme : themes)
    {
        QAction* action = mThemeMenu->addAction(NEAppThemes::themeDisplayName(theme));
        action->setCheckable(true);
        action->setData(static_cast<int>(theme));
        mThemeActions->addAction(action);
    }

    connect(mThemeActions, &QActionGroup::triggered, this, &MdiMainWindow::onThemeSelected);
    connect(mThemeMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuTheme);

    mDesignMenu = menuBar()->addMenu(tr("&Design"));
    connect(mDesignMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuDesign);

    mToolsMenu = menuBar()->addMenu(tr("&Tools"));
    LusanExtensions::populateMenu(NELusanExt::eAnchor::ToolsBegin, *mToolsMenu, *this);
    mToolsMenu->addAction(&mActToolsOptions);
    LusanExtensions::populateMenu(NELusanExt::eAnchor::ToolsEnd, *mToolsMenu, *this);

    mWindowMenu = menuBar()->addMenu(tr("&Window"));
    connect(mWindowMenu, &QMenu::aboutToShow, this, &MdiMainWindow::onShowMenuWindow);

    menuBar()->addSeparator();
    _createHelpMenu();
}

void MdiMainWindow::_createToolBars()
{
    // One extent for the three toolbars, the same the navigation rail draws at, instead of
    // whatever the active style would pick.
    const QSize iconSize{ NELusanCommon::SizeToolbar };

    mFileToolBar = addToolBar(tr("File"));
    mFileToolBar->setObjectName(QStringLiteral("lusanFileToolBar"));
    mFileToolBar->setProperty("lusanMainToolBar", true);
    mFileToolBar->setIconSize(iconSize);
    mFileToolBar->addAction(&mActFileNewSI);
    mFileToolBar->addAction(&mActFileNewFSM);
    mFileToolBar->addAction(&mActFileNewDT);
    mFileToolBar->addAction(&mActFileNewLog);
    mFileToolBar->addAction(&mActFileOpen);
    mFileToolBar->addAction(&mActFileOfflineLog);
    mFileToolBar->addAction(&mActFileSave);
    mFileToolBar->addSeparator();
    LusanExtensions::populateToolBar(NELusanExt::eAnchor::ToolbarFile, *mFileToolBar, *this);

    mEditToolBar = addToolBar(tr("Edit"));
    mEditToolBar->setObjectName(QStringLiteral("lusanEditToolBar"));
    mEditToolBar->setProperty("lusanMainToolBar", true);
    mEditToolBar->setIconSize(iconSize);
    mEditToolBar->addAction(&mActEditUndo);
    mEditToolBar->addAction(&mActEditRedo);
    mEditToolBar->addSeparator();
    mEditToolBar->addAction(&mActEditCut);
    mEditToolBar->addAction(&mActEditCopy);
    mEditToolBar->addAction(&mActEditPaste);
    mEditToolBar->addSeparator();
    LusanExtensions::populateToolBar(NELusanExt::eAnchor::ToolbarEdit, *mEditToolBar, *this);

    mViewToolBar = addToolBar(tr("View"));
    mViewToolBar->setObjectName(QStringLiteral("lusanViewToolBar"));
    mViewToolBar->setProperty("lusanMainToolBar", true);
    mViewToolBar->setIconSize(iconSize);
    mViewToolBar->addAction(&mActViewNavigator);
    mViewToolBar->addAction(&mActViewOutput);
    LusanExtensions::populateToolBar(NELusanExt::eAnchor::ToolbarView, *mViewToolBar, *this);

    if (mToolbarsMenu != nullptr)
    {
        mToolbarsMenu->addAction(mFileToolBar->toggleViewAction());
        mToolbarsMenu->addAction(mEditToolBar->toggleViewAction());
        mToolbarsMenu->addAction(mViewToolBar->toggleViewAction());
    }
}

void MdiMainWindow::_createStatusBar()
{
    statusBar()->showMessage(tr("Ready"));

    mSchemaIndicator = new QLabel(this);
    mSchemaIndicator->setTextInteractionFlags(Qt::TextSelectableByMouse);
    statusBar()->addPermanentWidget(mSchemaIndicator);
    _updateSchemaIndicator(nullptr);
    LusanExtensions::populateStatusBar(NELusanExt::eAnchor::StatusBarRight, *statusBar(), *this);
}

void MdiMainWindow::_updateSchemaIndicator(MdiChild* active)
{
    if (mSchemaIndicator == nullptr)
        return;

    DocElementTable::eDocument doc{ DocElementTable::eDocument::StateMachine };
    if ((active == nullptr) || (DocElementTable::documentOfSuffix(active->fileSuffix(), doc) == false))
    {
        mSchemaIndicator->clear();
        mSchemaIndicator->setToolTip(QString());
        return;
    }

    mSchemaIndicator->setText(DocElementTable::sourceSummary(doc));
    mSchemaIndicator->setToolTip(DocElementTable::sourcePath(doc));
}

void MdiMainWindow::_createDockWindows()
{
    // The navigation and output contents are hosted in ADS dock widgets on the shared manager,
    // so they float, tab, and drag together with the State Machine design panels.
    mNaviDockWidget = new ads::CDockWidget(mDockManager, tr("Navigation"));
    mNaviDockWidget->setObjectName(QStringLiteral("NavigationDock"));
    // Insert the content directly: the default scroll area hides NavigationDock's size hints, so
    // ADS would size the dock generically and it would not narrow again.
    mNaviDockWidget->setWidget(&mNaviDock, ads::CDockWidget::ForceNoScrollArea);
    mNaviDockWidget->setMinimumSizeHintMode(ads::CDockWidget::MinimumSizeHintFromContentMinimumSize);
    mDockManager->addDockWidget(ads::LeftDockWidgetArea, mNaviDockWidget);

    connect(&mNaviDock, &NavigationDock::signalContentCollapsed, this, &MdiMainWindow::onNaviCollapsed);
    connect(&mNaviDock, &NavigationDock::signalCollapseRequested, this, [this]() {
        if (mNaviDockWidget != nullptr)
        {
            mNaviDockWidget->toggleView(false);
        }
    });

    connect(&mNaviDock, &NavigationDock::signalDesignPanelHidden, this, [this](NavigationDock::eNaviWindow navi) {
        setDesignWidgetPlacement(MdiMainWindow::designWidgetOf(navi), eDesignPlace::Hidden);
    });

    mNaviDockWidget->setTabToolTip(tr("Navigation panel"));
    connect(mNaviDockWidget, &ads::CDockWidget::viewToggled, this, [this](bool open) {
        mActViewNavigator.setChecked(open);
    });
    mActViewNavigator.setChecked(mNaviDockWidget->isClosed() == false);

    mOutputDockWidget = new ads::CDockWidget(mDockManager, tr("Output"));
    mOutputDockWidget->setObjectName(QStringLiteral("OutputDock"));
    mOutputDockWidget->setWidget(&mOutputDock, ads::CDockWidget::ForceNoScrollArea);
    mOutputDockWidget->setMinimumSizeHintMode(ads::CDockWidget::MinimumSizeHintFromContentMinimumSize);
    mDockManager->addDockWidget(ads::BottomDockWidgetArea, mOutputDockWidget);
    connect(mOutputDockWidget, &ads::CDockWidget::viewToggled, this, [this](bool open) {
        mActViewOutput.setChecked(open);
    });
    mActViewOutput.setChecked(mOutputDockWidget->isClosed() == false);

    for (const NELusanExt::sOutputPage& page : LusanExtensions::outputPages(mOutputDock, *this))
    {
        mOutputDock.addPage(*page.page, page.title, page.isLogPage);
    }

    // A dock dragged out and back keeps its floating size, which is far bigger than the strip
    // it came from; both docks are clamped back to a usable extent on re-docking.
    watchDockFloating(mNaviDockWidget);
    watchDockFloating(mOutputDockWidget);

    // The editor area starts empty, with only Navigation and Output around it. The State Machine
    // toolbar and panels are not global docks; each Design page hosts its own.
}

void MdiMainWindow::_createMdiArea()
{
    // One ADS dock manager owns the window: the MDI area is its non-closable central widget, and
    // every panel is a dock that can float, tab or dock anywhere against it.
    ads::CDockManager::setConfigFlag(ads::CDockManager::OpaqueSplitterResize, true);
    ads::CDockManager::setConfigFlag(ads::CDockManager::FocusHighlighting, true);
    mDockManager = new ads::CDockManager(this);

    mCentralDock = new ads::CDockWidget(mDockManager, tr("Editor"));
    mCentralDock->setObjectName(QStringLiteral("EditorCentral"));
    mCentralDock->setWidget(&mMdiArea);
    mCentralDock->setFeature(ads::CDockWidget::NoTab, true);
    mCentralArea = mDockManager->setCentralWidget(mCentralDock);

    // The dock area keeps the minimum its dock had when it was added, so it is set here instead.
    connect(&mMdiArea, &MdiArea::signalMinimumChanged, this, &MdiMainWindow::updateEditorMinimum);
    connect(&mMdiArea, &QMdiArea::subWindowActivated, this, &MdiMainWindow::onSubWindowActivated);

    // Every document window announces itself while it is built, and its close is subscribed to
    // there, so nothing listing the open documents waits for the deletion to notice one has gone.
    connect(this, &MdiMainWindow::signalMdiWindowCreated, this, [this](MdiChild* child)
    {
        if (child != nullptr)
        {
            connect(child, &MdiChild::signalMdiChildClosed, this, &MdiMainWindow::onMdiChildClosed);
        }
    });

    connect(&mWorkspaceWatcher, &WorkspaceWatcher::signalPathsChanged, this, &MdiMainWindow::onWorkspacePathsChanged);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState state)
    {
        if (state == Qt::ApplicationState::ApplicationActive)
        {
            checkOpenDocuments();
        }
    });
}

void MdiMainWindow::onNaviCollapsed(bool collapsed)
{
    ads::CDockAreaWidget* area = (mNaviDockWidget != nullptr) ? mNaviDockWidget->dockAreaWidget() : nullptr;
    if (area == nullptr)
        return;

    // The splitter sizes the dock area, so the width has to be driven there, not on the content.
    // The area title bar cannot render its name and buttons at rail width, so it steps aside.
    if (area->titleBar() != nullptr)
    {
        area->titleBar()->setVisible(collapsed == false);
    }

    if (collapsed)
    {
        mNaviExpandedWidth = qMax(area->width(), static_cast<int>(NELusanCommon::MIN_NAVI_WIDTH));
    }

    const int target = collapsed ? mNaviDock.railWidth() : mNaviExpandedWidth;

    // A maximum-width clamp alone only reaches the splitter when something else already forces
    // it to lay out again, so the splitter sizes are moved directly instead.
    area->setMaximumWidth(QWIDGETSIZE_MAX);

    // The dock area carries its own floor, and the splitter obeys that floor rather than the
    // size it is handed. Without this the panel stops short of the rail and leaves a dead strip.
    area->setMinimumWidth(collapsed ? target : 0);
    mNaviDockWidget->setMinimumWidth(collapsed ? target : 0);

    // The width is moved in one step. Every intermediate width lays the editor area out again,
    // which on a large document costs more than the whole gesture is allowed to take, so a run
    // of frames turns a click into a wait.
    applyNaviWidth(target);
    area->setMaximumWidth(collapsed ? target : QWIDGETSIZE_MAX);
    mMdiArea.viewport()->update();
}

void MdiMainWindow::applyNaviWidth(int width)
{
    ads::CDockAreaWidget* area = (mNaviDockWidget != nullptr) ? mNaviDockWidget->dockAreaWidget() : nullptr;
    if (area == nullptr)
        return;

    QSplitter* splitter = qobject_cast<QSplitter*>(area->parentWidget());
    const int index = (splitter != nullptr) ? splitter->indexOf(area) : -1;
    QList<int> sizes = (splitter != nullptr) ? splitter->sizes() : QList<int>();
    if ((index < 0) || (sizes.size() < 2))
    {
        area->setMaximumWidth(width);
        return;
    }

    // What the panel gives up goes to the pane next to it, so the editor grows by the same amount.
    const int neighbour = (index == 0) ? 1 : (index - 1);
    sizes[neighbour] += (sizes.at(index) - width);
    sizes[index] = width;
    splitter->setSizes(sizes);
}

void MdiMainWindow::showDock(ads::CDockWidget* dock)
{
    if (dock != nullptr)
    {
        dock->toggleView(true);     // opens the dock if it was closed; no-op when already open
        dock->raise();              // brings it to the front of its tab group
    }
}

void MdiMainWindow::readSettings()
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    const QByteArray geometry = settings.value("geometry", QByteArray()).toByteArray();
    if (geometry.isEmpty())
    {
        const QRect availableGeometry = screen()->availableGeometry();
        resize(availableGeometry.width() / 3, availableGeometry.height() / 2);
        move((availableGeometry.width() - width()) / 2, (availableGeometry.height() - height()) / 2);
    }
    else
    {
        restoreGeometry(geometry);
    }

    const QByteArray state = settings.value("windowState", QByteArray()).toByteArray();
    if (!state.isEmpty())
    {
        restoreState(state);
    }

    LusanExtensions::restoreSessionState(settings);
}

void MdiMainWindow::writeSettings()
{
    QSettings settings(QCoreApplication::organizationName(), QCoreApplication::applicationName());
    settings.setValue("geometry", saveGeometry());
    settings.setValue("windowState", saveState());
    LusanExtensions::saveSessionState(settings);

    // Every log window has already handed its columns to the options while it closed, so this
    // is the one write that puts the whole run on disk.
    LusanApplication::getOptions().writeOptions();
}

MdiChild* MdiMainWindow::activeMdiChild() const
{
    QMdiSubWindow* activeSubWindow = mMdiArea.activeSubWindow();
    return (activeSubWindow != nullptr ? qobject_cast<MdiChild*>(activeSubWindow->widget()) : nullptr);
}

QMdiSubWindow* MdiMainWindow::findMdiChild(const QString& fileName) const
{
    QMdiSubWindow* result{ nullptr };
    QString canonicalFilePath = QFileInfo(fileName).canonicalFilePath();

    const QList<QMdiSubWindow*> subWindows = mMdiArea.subWindowList();
    for (QMdiSubWindow* window : subWindows)
    {
        MdiChild* mdiChild = (window != nullptr) ? qobject_cast<MdiChild*>(window->widget()) : nullptr;
        if ((mdiChild != nullptr) && (mdiChild->isClosing() == false) && (mdiChild->isToolViewWindow() == false) && (mdiChild->currentFile() == canonicalFilePath))
        {
            result = window;
            break;
        }
    }

    return result;
}
