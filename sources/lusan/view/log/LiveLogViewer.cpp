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
 *  \file        lusan/view/log/LiveLogViewer.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, log view widget.
 *
 ************************************************************************/

#include "lusan/view/log/LiveLogViewer.hpp"

#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NaviLiveLogsScopes.hpp"
#include "lusan/view/log/LogSessionBar.hpp"
#include "lusan/data/log/LogObserver.hpp"
#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/LogFlatRowsModel.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"

#include "areglogger/client/LogObserverApi.h"

#include <algorithm>

#include <QApplication>
#include <QHeaderView>
#include <QLocale>
#include <QScrollBar>
#include <QTableView>
#include <QWheelEvent>
#include <QTimer>
#include <QToolButton>
#include <QMdiSubWindow>

const QString   LiveLogViewer::_tooltipPauseLogging     (tr("Pause logging. The database stays open."));
const QString   LiveLogViewer::_tooltipResumeLogging    (tr("Resume logging into the same database."));
const QString   LiveLogViewer::_tooltipStopLogging      (tr("Stop logging and close the database. The connection stays."));
const QString   LiveLogViewer::_tooltipRestartLogging   (tr("Resume logging in a new database."));

LiveLogViewer::LiveLogViewer(MdiMainWindow *wndMain, QWidget *parent)
    : LogViewerBase (MdiChild::eMdiWindow::MdiLogViewer, nullptr, wndMain, parent)
    , mReleased     (false)
    , mFollowTimer  (new QTimer(this))
    , mSaveTimer    (new QTimer(this))
    , mSkippedLogs  (0u)
    , mDroppedLogs  (0u)
    , mUserScroll   (false)
    , mReadingEdge  (false)
{
    mSaveTimer->setInterval(LiveLogViewer::SAVE_CHECK_MS);
    connect(mSaveTimer, &QTimer::timeout, this, &LiveLogViewer::onCheckSaveQueue);

    mFollowTimer->setSingleShot(true);
    mFollowTimer->setInterval(LiveLogViewer::FOLLOW_SCROLL_MS);
    connect(mFollowTimer, &QTimer::timeout, this, [this]() {
                // The row a menu was opened for stays under it.
                if (QApplication::activePopupWidget() != nullptr)
                {
                    mFollowTimer->start();
                    return;
                }

                if ((mReleased == false) && getSessionBar()->isFollowing())
                {
                    scrollFollowing();
                }
            });

    mLogModel = new LiveLogsModel(this);
    setupWidgets();

    updateToolbuttons(false, false);
    ctrlPause()->setEnabled(false);
    ctrlStop()->setEnabled(false);

    setupSignals(true);

    QScrollBar* scroll{ mLogTable->verticalScrollBar() };
    connect(scroll, &QAbstractSlider::actionTriggered, this, [this](int) {
                mUserScroll = true;
                QTimer::singleShot(0, this, [this]() { mUserScroll = false; });
            });
    connect(scroll, &QAbstractSlider::valueChanged, this, [this, scroll](int value) {
                if (mUserScroll && (scroll->isSliderDown() == false))
                {
                    mUserScroll = false;
                    if ((value <= scroll->minimum()) || (value >= scroll->maximum()))
                    {
                        const bool up{ value <= scroll->minimum() };
                        QTimer::singleShot(0, this, [this, up]() { _scrolledToEdge(up); });
                    }
                }
            });
    connect(scroll, &QAbstractSlider::sliderReleased, this, [this, scroll]() {
                if ((scroll->value() <= scroll->minimum()) || (scroll->value() >= scroll->maximum()))
                {
                    _scrolledToEdge(scroll->value() <= scroll->minimum());
                }
            });
    mLogTable->viewport()->installEventFilter(this);
}

LiveLogViewer::~LiveLogViewer()
{
    cleanResources();
}

void LiveLogViewer::logServiceConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath)
{
    if (mLogModel == nullptr)
        return;
    
    LiveLogsModel* logModel = static_cast<LiveLogsModel*>(mLogModel);
    logModel->serviceConnected(isConnected, address, port, dbPath);
    if (isConnected)
    {
        Q_ASSERT(mMdiSubWindow != nullptr);
        getSessionBar()->setDatabasePath(dbPath);
        updateWindowTitle();
        ctrlPause()->setEnabled(true);
        ctrlStop()->setEnabled(true);
        updateToolbuttons(false, false);
        mSaveTimer->start();
    }
    else if (mMdiSubWindow != nullptr)
    {
        mSaveTimer->stop();
        Q_ASSERT(logModel->getDatabasePath() == dbPath);
        ctrlPause()->setEnabled(false);
        ctrlStop()->setEnabled(false);
        updateToolbuttons(false, false);
    }
}

void LiveLogViewer::logDatabaseCreated(const QString& dbPath)
{
    Q_ASSERT(mLogModel != nullptr);
    mLogModel->openDatabase(dbPath, true);
    if (mMdiSubWindow != nullptr)
    {
        updateWindowTitle();
        getSessionBar()->setDatabasePath(dbPath);
    }
}

bool LiveLogViewer::isServiceConnected() const
{
    Q_ASSERT(mLogModel != nullptr);
    return static_cast<LiveLogsModel *>(mLogModel)->isConnected();
}

bool LiveLogViewer::isSourceReady() const
{
    return isServiceConnected();
}

bool LiveLogViewer::isEmpty() const
{
    Q_ASSERT(mLogModel != nullptr);
    return mLogModel->isEmpty();
}

void LiveLogViewer::detachLiveLog()
{
    Q_ASSERT(mLogModel != nullptr);
    if (mMdiSubWindow != nullptr)
    {
        updateWindowTitle();
        ctrlPause()->setEnabled(false);
        ctrlStop()->setEnabled(false);
        updateToolbuttons(false, false);
    }
}

QString LiveLogViewer::userFriendlyCurrentFile()
{
    const QString fileName{ mLogModel != nullptr ? mLogModel->getLogFileName() : QString() };
    return (fileName.isEmpty() ? tr("Live Logs") : tr("Live Logs - %1").arg(fileName));
}

void LiveLogViewer::updateWindowTitle()
{
    if (mMdiSubWindow != nullptr)
    {
        mMdiSubWindow->setWindowTitle(userFriendlyCurrentFile());
        mMainWindow->setTabBarTooltip(mMdiSubWindow, mLogModel != nullptr ? mLogModel->getLogFilePath() : QString());
    }
}

void LiveLogViewer::onRowsInserted(const QModelIndex& parent, int first, int last)
{
    Q_UNUSED(parent);
    Q_UNUSED(first);
    Q_UNUSED(last);

    if (getSessionBar()->isFollowing() && (mFollowTimer->isActive() == false))
    {
        mFollowTimer->start();
    }
}

void LiveLogViewer::onCurrentRowChanged(const QModelIndex &current, const QModelIndex &previous)
{
    Q_UNUSED(previous);
    
    Q_ASSERT(mLogModel != nullptr);
    mLogModel->setSelectedLog(current);
}

QToolButton* LiveLogViewer::ctrlPause()
{
    return getSessionBar()->ctrlPause();
}

QToolButton* LiveLogViewer::ctrlStop()
{
    return getSessionBar()->ctrlStop();
}

QToolButton* LiveLogViewer::ctrlClear()
{
    return getSessionBar()->ctrlClear();
}

void LiveLogViewer::updateToolbuttons(bool isPaused, bool isStopped)
{
    const QSignalBlocker blockPause(ctrlPause());
    const QSignalBlocker blockStop(ctrlStop());

    if (isPaused)
    {
        ctrlPause()->setChecked(true);
        ctrlPause()->setIcon(NELusanCommon::iconPlay(NELusanCommon::SizeBig));
        ctrlPause()->setToolTip(_tooltipResumeLogging);
    }
    else
    {
        ctrlPause()->setChecked(false);
        ctrlPause()->setIcon(NELusanCommon::iconPause(NELusanCommon::SizeBig));
        ctrlPause()->setToolTip(_tooltipPauseLogging);
    }

    if (isStopped)
    {
        ctrlStop()->setChecked(true);
        ctrlStop()->setIcon(NELusanCommon::iconRecord(NELusanCommon::SizeBig));
        ctrlStop()->setToolTip(_tooltipRestartLogging);
        ctrlPause()->setEnabled(false);
    }
    else
    {
        ctrlStop()->setChecked(false);
        ctrlStop()->setIcon(NELusanCommon::iconStop(NELusanCommon::SizeBig));
        ctrlStop()->setToolTip(_tooltipStopLogging);
    }

    LogSessionBar::eLiveState state{ LogSessionBar::eLiveState::StateDisconnected };
    if (isServiceConnected())
    {
        state = isStopped ? LogSessionBar::eLiveState::StateStopped
              : (isPaused ? LogSessionBar::eLiveState::StatePaused
                          : LogSessionBar::eLiveState::StateConnected);
    }

    LiveLogsModel* logModel{ static_cast<LiveLogsModel *>(mLogModel) };
    getSessionBar()->setLiveState(state, logModel->getLofServiceAddress(), logModel->getLogServicePort());
}

void LiveLogViewer::onPauseClicked(bool checked)
{
    Q_ASSERT(mLogModel != nullptr);
    LiveLogsModel  * logModel = static_cast<LiveLogsModel *>(mLogModel);
    if (checked)
    {
        logModel->pauseLogging();
        updateToolbuttons(true, false);
    }
    else
    {
        logModel->resumeLogging();
        updateToolbuttons(false, false);
    }
}

void LiveLogViewer::onStopClicked(bool checked)
{
    Q_ASSERT(mLogModel != nullptr);
    LiveLogsModel  * logModel = static_cast<LiveLogsModel *>(mLogModel);
    if (checked)
    {
        logModel->stopLogging();
        updateToolbuttons(false, true);
    }
    else
    {
        logModel->restartLogging();
        ctrlPause()->setEnabled(true);
        updateToolbuttons(false, false);
    }
}

void LiveLogViewer::onClearClicked()
{
    Q_ASSERT(mLogModel != nullptr);
    static_cast<LiveLogsModel*>(mLogModel)->clearWindow();
    mSkippedLogs = 0u;
    getSessionBar()->hideNotice(LogSessionBar::eNotice::NoticeSkipped);
}

void LiveLogViewer::onLogsSkipped(uint32_t count)
{
    mSkippedLogs += count;
    getSessionBar()->showNotice(LogSessionBar::eNotice::NoticeSkipped
                              , tr("%1 logs are not in this window, it could not draw them as fast as they arrived. The log file has all of them.")
                                    .arg(QLocale().toString(static_cast<qulonglong>(mSkippedLogs))));
}

void LiveLogViewer::onCheckSaveQueue()
{
    LogQueueState state{};
    if ((mReleased == false) && LogObserver::queryQueueState(state))
    {
        if (state.lqDropped < mDroppedLogs)
        {
            mDroppedLogs = 0u;
        }

        if (state.lqDropped > mDroppedLogs)
        {
            mDroppedLogs = state.lqDropped;
            getSessionBar()->showNotice(LogSessionBar::eNotice::NoticeDropped
                                      , tr("%1 logs were not saved, the log file could not keep up with the rate they arrived at.")
                                            .arg(QLocale().toString(static_cast<qulonglong>(mDroppedLogs))));
        }
    }
}

QString LiveLogViewer::getDatabasePath() const
{
    Q_ASSERT(mLogModel != nullptr);
    return mLogModel->getDatabasePath();
}

void LiveLogViewer::onWindowClosing(bool isActive)
{
    Q_ASSERT(mMainWindow != nullptr);
    
    LogViewerBase::onWindowClosing(isActive);
    mMainWindow->getNaviLiveScopes().setLoggingModel(nullptr);
    if (mLogModel != nullptr)
    {
        setupSignals(false);
        cleanResources();
    }
}

void LiveLogViewer::setupSignals(bool doSetup)
{
    Q_ASSERT(mLogModel != nullptr);
    if (mSessionBar == nullptr)
        return;

    if (doSetup)
    {
        connect(mLogModel       , &LoggingModelBase::rowsInserted, this,&LiveLogViewer::onRowsInserted);
        connect(static_cast<LiveLogsModel*>(mLogModel), &LiveLogsModel::signalLogsSkipped, this, &LiveLogViewer::onLogsSkipped);
        connect(static_cast<LiveLogsModel*>(mLogModel), &LiveLogsModel::signalNewLogs, this, &LiveLogViewer::_newLogs);
        connect(getSessionBar() , &LogSessionBar::signalFollowingChanged, this, &LiveLogViewer::_followingChanged);
        connect(getSessionBar() , &LogSessionBar::signalNoticeAction, this, [this](LogSessionBar::eNotice which) {
                    if (which == LogSessionBar::eNotice::NoticeNewLogs)
                    {
                        getSessionBar()->setFollowing(true);
                    }
                });
        connect(getSessionBar()->ctrlMoveTop(), &QToolButton::clicked, this, [this]() {
                    // Runs after the window parked: the first rows of the session come from the log file.
                    if (static_cast<LiveLogsModel*>(mLogModel)->readFirstRows())
                    {
                        moveToTop(false);
                    }
                });
        connect(ctrlPause()     , &QToolButton::toggled         , this, &LiveLogViewer::onPauseClicked);
        connect(ctrlStop()      , &QToolButton::toggled         , this, &LiveLogViewer::onStopClicked);
        connect(ctrlClear()     , &QToolButton::clicked         , this, &LiveLogViewer::onClearClicked);
        connect(getSessionBar() , &LogSessionBar::signalDisconnectRequested, this, [this]() {
                    mMainWindow->getNaviLiveScopes().disconnectLogging();
                });
    }
    else
    {
        disconnect(mLogModel    , &LoggingModelBase::rowsInserted, this,&LiveLogViewer::onRowsInserted);
        disconnect(static_cast<LiveLogsModel*>(mLogModel), &LiveLogsModel::signalLogsSkipped, this, &LiveLogViewer::onLogsSkipped);
        disconnect(static_cast<LiveLogsModel*>(mLogModel), &LiveLogsModel::signalNewLogs, this, &LiveLogViewer::_newLogs);
        disconnect(getSessionBar(), &LogSessionBar::signalFollowingChanged, this, &LiveLogViewer::_followingChanged);
        disconnect(getSessionBar(), &LogSessionBar::signalNoticeAction, this, nullptr);
        disconnect(getSessionBar()->ctrlMoveTop(), &QToolButton::clicked, this, nullptr);
        disconnect(ctrlPause()  , &QToolButton::toggled         , this, &LiveLogViewer::onPauseClicked);
        disconnect(ctrlStop()   , &QToolButton::toggled         , this, &LiveLogViewer::onStopClicked);
        disconnect(ctrlClear()  , &QToolButton::clicked         , this, &LiveLogViewer::onClearClicked);
        disconnect(getSessionBar(), &LogSessionBar::signalDisconnectRequested, this, nullptr);
    }
}

void LiveLogViewer::cleanResources()
{
    if (mReleased)
    {
        Q_ASSERT(mLogModel == nullptr);
        Q_ASSERT(mFilter == nullptr);
        return;
    }

    Q_ASSERT(mLogModel != nullptr);
    Q_ASSERT(mFilter != nullptr);

    saveLayout();
    setupSignals(false);
    mFollowTimer->stop();
    mSaveTimer->stop();
    disconnect(mFilter, nullptr, this, nullptr);
    disconnect(mLogModel, nullptr, this, nullptr);

    QTableView* view = ctrlTable();
    view->setModel(nullptr);
    view->setHorizontalHeader(nullptr);
    mFilter->setSourceModel(nullptr);
    mSearch.setLogModel(nullptr);

    // The read connection closes before the log observer closes the log file.
    mLogModel->closeDatabase();
    LogObserver::releaseLogObserver();

    mReleased = true;

    delete mMdiWindow;
    mMdiWindow = nullptr;
    mHeader = nullptr;
    mLogTable = nullptr;
    mLogSearch = nullptr;
    mHighlight = nullptr;
    mSessionBar = nullptr;
    mEmptyState = nullptr;
    mHitMap = nullptr;
    mHighlightColumn = -1;
    
    delete mFlat;
    mFlat = nullptr;

    delete mFilter;
    mFilter = nullptr;
    
    delete mLogModel;
    mLogModel = nullptr;
}

bool LiveLogViewer::eventFilter(QObject* watched, QEvent* event)
{
    if ((mReleased == false) && (mLogTable != nullptr) && (watched == mLogTable->viewport()) && (event->type() == QEvent::Type::Wheel))
    {
        // A wheel turned at an edge moves nothing, so the scrollbar does not tell it.
        const QScrollBar* scroll{ mLogTable->verticalScrollBar() };
        const int delta{ static_cast<QWheelEvent*>(event)->angleDelta().y() };
        if ((delta > 0) && (scroll->value() <= scroll->minimum()))
        {
            QTimer::singleShot(0, this, [this]() { _scrolledToEdge(true); });
        }
        else if ((delta < 0) && (scroll->value() >= scroll->maximum()))
        {
            QTimer::singleShot(0, this, [this]() { _scrolledToEdge(false); });
        }
    }

    return LogViewerBase::eventFilter(watched, event);
}

void LiveLogViewer::_followingChanged(bool following)
{
    LiveLogsModel* model{ static_cast<LiveLogsModel*>(mLogModel) };
    if (mReleased || (model == nullptr))
        return;

    if (following == false)
    {
        model->park();
        return;
    }

    // The rows change under the table here; that must not read as the reader scrolling away.
    mFollowScroll = true;
    model->resumeFollowing();
    mFollowScroll = false;
    getSessionBar()->hideNotice(LogSessionBar::eNotice::NoticeNewLogs);
    scrollFollowing();
}

void LiveLogViewer::_newLogs(uint32_t count)
{
    if (count == 0u)
    {
        getSessionBar()->hideNotice(LogSessionBar::eNotice::NoticeNewLogs);
    }
    else
    {
        getSessionBar()->showNotice(LogSessionBar::eNotice::NoticeNewLogs
                                  , count == 1u ? tr("1 new log since the table stopped following.")
                                                : tr("%1 new logs since the table stopped following.").arg(QLocale().toString(static_cast<qulonglong>(count)))
                                  , tr("Show the newest"));
    }
}

void LiveLogViewer::_scrolledToEdge(bool up)
{
    LiveLogsModel* model{ static_cast<LiveLogsModel*>(mLogModel) };
    if (mReleased || (model == nullptr) || mReadingEdge)
        return;

    if (up)
    {
        // A table with too few rows for a scrollbar still parks when the reader turns the wheel up.
        if (model->hasEarlierRows())
        {
            getSessionBar()->setFollowing(false);
            _readEdgeRows(true);
        }
    }
    else if (model->isParked() && model->hasLaterRows())
    {
        _readEdgeRows(false);
    }
    else if (model->isParked())
    {
        getSessionBar()->setFollowing(true);
    }
}

void LiveLogViewer::_readEdgeRows(bool earlier)
{
    LiveLogsModel* model{ static_cast<LiveLogsModel*>(mLogModel) };
    QScrollBar* scroll{ mLogTable->verticalScrollBar() };
    const int top{ std::max(0, mLogTable->rowAt(0)) };
    const uint32_t anchorId{ mLogTable->model()->rowCount() > 0 ? mLogTable->rowIdAt(top) : 0u };
    const int anchorRow{ anchorId != 0u ? mLogTable->rowOfId(anchorId) : -1 };
    const int offset{ anchorRow >= 0 ? top - anchorRow : 0 };
    const int rowHeight{ std::max(1, mLogTable->verticalHeader()->defaultSectionSize()) };
    const int screen{ std::max(1, mLogTable->viewport()->height() / rowHeight) };
    constexpr int maxReads{ static_cast<int>(LiveLogsModel::LIVE_LOG_CAPACITY / LiveLogsModel::LIVE_LOG_READ_BLOCK) };

    mReadingEdge  = true;
    mFollowScroll = true;
    for (int reads = 0; reads < maxReads; ++reads)
    {
        const int added{ earlier ? model->readEarlierRows() : model->readLaterRows() };
        const int row{ anchorId != 0u ? mLogTable->rowOfId(anchorId) : -1 };
        const int beside{ row < 0 ? 0 : (earlier ? row : mLogTable->model()->rowCount() - row - 1) };
        if ((added > 0) && (beside >= screen))
            break;

        if ((earlier ? model->hasEarlierRows() : model->hasLaterRows()) == false)
            break;
    }

    const int row{ anchorId != 0u ? mLogTable->rowOfId(anchorId) : -1 };
    if (row >= 0)
    {
        mLogTable->scrollTo(mLogTable->model()->index(row, 0), QAbstractItemView::ScrollHint::PositionAtTop);
        scroll->setValue(row + offset);
    }

    mFollowScroll = false;
    mReadingEdge  = false;
}
