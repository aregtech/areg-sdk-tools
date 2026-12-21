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
 *  \file        lusan/model/log/LiveLogsModel.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Log Viewer Model.
 *
 ************************************************************************/

#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/data/log/LogObserver.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/data/common/WorkspaceEntry.hpp"
#include "areg/base/File.hpp"

#include <algorithm>


QString LiveLogsModel::generateFileName()
{
    QString result{ "log_%time%.sqlog" };

    LogObserver::Component* logObserver = LogObserver::getComponent();
    if (logObserver != nullptr)
    {
        QString fileName = LogObserver::getConfigDatabaseName();
        if (fileName.isEmpty() == false)
        {
            result = fileName;
        }
    }

    return QString::fromStdString(areg::File::normalize_path(result.toStdString()).as_string());
}

QString LiveLogsModel::newFileName()
{
    QString result;
    
    WorkspaceEntry workspace = LusanApplication::getActiveWorkspace();
    QString dir = workspace.getDirLogs();
    if (dir.isEmpty())
    {
        dir = LogObserver::getConfigDatabaseLocation();
    }
    
    if (dir.isEmpty() == false)
    {
        dir = QString::fromStdString(areg::File::normalize_path(dir.toStdString()).as_string());
        QString fileName = generateFileName();
        
        std::filesystem::path fPath(dir.toStdString().c_str());
        fPath /= fileName.toStdString().c_str();
        result = QString(fPath.c_str());
    }
    
    return result;
}

LiveLogsModel::LiveLogsModel(QObject *parent)
    : LoggingModelBase(LoggingModelBase::eLogging::LoggingLive, parent)

    , mIsConnected              (false)
    , mAddress                  ( )
    , mPort                     (areg::InvalidPort)
    , mSignalsSetup             (false)
    , mConLogger                ( )
    , mConLogs                  ( )
    , mConInstancesConnect      ( )
    , mConInstancesDisconnect   ( )
    , mConServiceDisconnected   ( )
    , mConRegisterScopes        ( )
    , mConUpdateScopes          ( )

    , mParked                   (false)
    , mAtStart                  (true)
    , mAtEnd                    (true)
    , mNewLogs                  (0u)
    , mLastId                   (0u)
    , mLastPlace                ( )
    , mFloorId                  (0u)
    , mFloorPlace               ( )
    , mTailLostId               (0u)
    , mTailLogs                 ( )
    , mTailIds                  ( )
{
}

LiveLogsModel::~LiveLogsModel()
{
    _setupSignals(false);
}

bool LiveLogsModel::connectService(const QString& hostName /*= ""*/, unsigned short portNr /*= 0u*/)
{
    return false;
}

void LiveLogsModel::disconnectService()
{
    // Closes the read connection while the observer closes the file.
    const QString dbPath{ _releaseDatabase() };
    LogObserver::disconnect();
    _restoreDatabase(dbPath);
}

void LiveLogsModel::setupModel()
{
    _setupSignals(true);
}

void LiveLogsModel::releaseModel()
{
    _setupSignals(false);
}

void LiveLogsModel::serviceConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath)
{
    mIsConnected = isConnected;
    mAddress     = address;
    mPort        = port;

    // Subscribe on connect and drop the subscription on disconnect, so that a model that
    // outlives a session does not stay deaf after the service comes back.
    _setupSignals(isConnected);

    openDatabase(dbPath, true);
}

void LiveLogsModel::pauseLogging()
{
    LogObserver::pause();
}

void LiveLogsModel::resumeLogging()
{
    LogObserver::resume();
}

void LiveLogsModel::stopLogging()
{
    // Closes the read connection while the observer closes the file.
    const QString dbPath{ _releaseDatabase() };
    LogObserver::stop();
    _restoreDatabase(dbPath);
}

void LiveLogsModel::restartLogging(const QString& dbName /*= QString()*/)
{
    beginResetModel();
    cleanLogs();
    _resetWindowState(0u, areg::logger::LogSqliteDatabase::LogPosition{});
    mLastId    = 0u;
    mLastPlace = areg::logger::LogSqliteDatabase::LogPosition{};
    const QString dbPath{ _releaseDatabase() };
    if (LogObserver::restart(dbName) == false)
    {
        _restoreDatabase(dbPath);
    }

    endResetModel();
}

void LiveLogsModel::_setupSignals(bool doSetup)
{
    if (doSetup)
    {
        if (mSignalsSetup)
            return;
        
        LogObserver* log = LogObserver::getComponent();
        if (log == nullptr)
            return;

        mSignalsSetup = true;
        mConLogs                = connect(log, &LogObserver::signalLogBatchReady         , this, &LiveLogsModel::slotLogBatchReady);
        mConInstancesDisconnect = connect(log, &LogObserver::signalLogInstancesDisconnect, this, &LiveLogsModel::slotLogInstancesDisconnect);
        
        mConLogger              = connect(log, &LogObserver::signalLogServiceConnected   , this, []() {
        });
        mConInstancesConnect    = connect(log, &LogObserver::signalLogInstancesConnect   , this, [this](const std::vector<areg::ConnectedInstance>& instances) {
            addInstances(instances, true);
            emit signalInstanceAvailable(instances);
        });
        mConServiceDisconnected = connect(log, &LogObserver::signalLogServiceDisconnected, this, [this] {
            emit signalLogServiceDisconnected();
        });
        mConRegisterScopes      = connect(log, &LogObserver::signalLogRegisterScopes     , this, [this](ITEM_ID cookie, const std::vector<areg::ScopeEntry>& scopes) {
            mScopes[cookie] = scopes;
            emit signalScopesAvailable(cookie, scopes);
        });
        mConUpdateScopes        = connect(log, &LogObserver::signalLogUpdateScopes       , this, [this](ITEM_ID cookie, const std::vector<areg::ScopeEntry>& scopes) {
            mScopes[cookie] = scopes;
            emit signalScopesUpdated(cookie, scopes);
        });
    }
    else if (mSignalsSetup)
    {
        disconnect(mConLogger);
        disconnect(mConLogs);
        disconnect(mConInstancesConnect);
        disconnect(mConInstancesDisconnect);
        disconnect(mConServiceDisconnected);
        disconnect(mConRegisterScopes);
        disconnect(mConUpdateScopes);
        mSignalsSetup = false;
    }
}
    
void LiveLogsModel::slotLogMessage(const areg::SharedBuffer& logMessage, uint32_t rowId)
{
    if (logMessage.is_empty())
        return;

    _receiveLogs(std::vector<areg::SharedBuffer>{ logMessage }, std::vector<uint32_t>{ rowId });
}

void LiveLogsModel::slotLogBatchReady(uint64_t sequence)
{
    std::vector<areg::SharedBuffer> logs;
    std::vector<uint32_t> rowIds;
    uint32_t skipped{ LogObserver::takeLogBatches(sequence, logs, rowIds) };
    if (mParked)
    {
        _receiveLogs(std::move(logs), std::move(rowIds));
        return;
    }

    if (logs.size() > LiveLogsModel::LIVE_LOG_CAPACITY)
    {
        const std::ptrdiff_t extra{ static_cast<std::ptrdiff_t>(logs.size() - LiveLogsModel::LIVE_LOG_CAPACITY) };
        logs.erase(logs.begin(), logs.begin() + extra);
        rowIds.erase(rowIds.begin(), rowIds.begin() + extra);
        skipped += static_cast<uint32_t>(extra);
    }

    _receiveLogs(std::move(logs), std::move(rowIds));
    if (skipped != 0u)
    {
        emit signalLogsSkipped(skipped);
    }
}

void LiveLogsModel::_receiveLogs(std::vector<areg::SharedBuffer>&& logs, std::vector<uint32_t>&& rowIds)
{
    if (logs.empty())
        return;

    rowIds.resize(logs.size(), 0u);
    for (std::size_t i = 0u; i < logs.size(); ++i)
    {
        if (rowIds[i] > mLastId)
        {
            const areg::LogEntry* entry{ reinterpret_cast<const areg::LogEntry*>(logs[i].buffer()) };
            mLastId    = rowIds[i];
            mLastPlace = areg::logger::LogSqliteDatabase::LogPosition{ entry != nullptr ? entry->logTimestamp : 0, mLastId };
        }
    }

    if (mParked)
    {
        mNewLogs += static_cast<uint32_t>(logs.size());
        for (std::size_t i = 0u; i < logs.size(); ++i)
        {
            mTailLogs.push_back(std::move(logs[i]));
            mTailIds.push_back(rowIds[i]);
        }

        while (mTailLogs.size() > LiveLogsModel::LIVE_LOG_TAIL)
        {
            mTailLostId = std::max(mTailLostId, mTailIds.front());
            mTailLogs.pop_front();
            mTailIds.pop_front();
        }

        emit signalNewLogs(mNewLogs);
        return;
    }

    const uint32_t total{ static_cast<uint32_t>(mLogs.size() + logs.size()) };
    if (total > LiveLogsModel::LIVE_LOG_CAPACITY)
    {
        evictOldest(std::max(LiveLogsModel::LIVE_LOG_EVICT_BLOCK, total - LiveLogsModel::LIVE_LOG_CAPACITY));
        mAtStart = false;
    }

    appendLogBatch(std::move(logs), std::move(rowIds), mLoadGeneration);
}

void LiveLogsModel::park()
{
    if (mParked)
        return;

    mParked     = true;
    mNewLogs    = 0u;
    mTailLostId = 0u;
    mTailLogs.clear();
    mTailIds.clear();
}

int LiveLogsModel::readEarlierRows()
{
    if (hasEarlierRows() == false)
        return 0;

    const sWindowRead read{ readRowsNextTo(true, LiveLogsModel::LIVE_LOG_READ_BLOCK, LiveLogsModel::LIVE_LOG_CAPACITY, mFloorId) };
    if ((read.read < static_cast<int>(LiveLogsModel::LIVE_LOG_READ_BLOCK)) || (read.floored > 0) || mLogs.empty())
    {
        mAtStart = true;
    }

    if (read.cut > 0)
    {
        mAtEnd = false;
    }

    return read.added;
}

int LiveLogsModel::readLaterRows()
{
    if (hasLaterRows() == false)
        return 0;

    const sWindowRead read{ readRowsNextTo(false, LiveLogsModel::LIVE_LOG_READ_BLOCK, LiveLogsModel::LIVE_LOG_CAPACITY, mFloorId) };
    if ((read.read < static_cast<int>(LiveLogsModel::LIVE_LOG_READ_BLOCK)) || mLogs.empty())
    {
        mAtEnd = true;
    }

    if (read.cut > 0)
    {
        mAtStart = false;
    }

    return read.added;
}

bool LiveLogsModel::readFirstRows()
{
    if (hasEarlierRows() == false)
        return false;

    const sWindowRead read{ readRowsFrom(mFloorPlace, false, LiveLogsModel::LIVE_LOG_CAPACITY, mFloorId) };
    mAtStart = true;
    mAtEnd   = (read.read < static_cast<int>(LiveLogsModel::LIVE_LOG_CAPACITY));
    return true;
}

void LiveLogsModel::resumeFollowing()
{
    if (mParked == false)
        return;

    mParked = false;
    uint32_t newest{ mRowIds.empty() ? 0u : *std::max_element(mRowIds.begin(), mRowIds.end()) };
    if (((mAtEnd == false) || (mTailLostId > newest)) && mDatabase.is_operable())
    {
        // The window does not reach the newest rows, so it is read again from the end of the file.
        const sWindowRead read{ readRowsFrom(areg::logger::LogSqliteDatabase::LogPosition{}, true, LiveLogsModel::LIVE_LOG_CAPACITY, mFloorId) };
        mAtStart = (read.read < static_cast<int>(LiveLogsModel::LIVE_LOG_CAPACITY)) || (read.floored > 0);
        newest   = mRowIds.empty() ? mFloorId : *std::max_element(mRowIds.begin(), mRowIds.end());
    }

    mAtEnd = true;
    std::vector<areg::SharedBuffer> logs;
    std::vector<uint32_t> ids;
    logs.reserve(mTailLogs.size());
    ids.reserve(mTailIds.size());
    for (std::size_t i = 0u; i < mTailLogs.size(); ++i)
    {
        if ((mTailIds[i] > newest) || (mTailIds[i] == 0u))
        {
            logs.push_back(std::move(mTailLogs[i]));
            ids.push_back(mTailIds[i]);
        }
    }

    mNewLogs    = 0u;
    mTailLostId = 0u;
    mTailLogs.clear();
    mTailIds.clear();
    _receiveLogs(std::move(logs), std::move(ids));
    emit signalNewLogs(0u);
}

void LiveLogsModel::clearWindow()
{
    dataReset();
    _resetWindowState(mLastId, mLastPlace);
    emit signalNewLogs(0u);
}

void LiveLogsModel::_resetWindowState(uint32_t floorId, const areg::logger::LogSqliteDatabase::LogPosition& floorPlace)
{
    mAtStart    = true;
    mAtEnd      = true;
    mNewLogs    = 0u;
    mFloorId    = floorId;
    mFloorPlace = floorPlace;
    mTailLostId = 0u;
    mTailLogs.clear();
    mTailIds.clear();
}

QString LiveLogsModel::_releaseDatabase()
{
    const QString dbPath{ mDatabase.is_operable() ? getDatabasePath() : QString() };
    _quitThread();
    _disconnectDatabase();
    return dbPath;
}

void LiveLogsModel::_restoreDatabase(const QString& dbPath)
{
    if (dbPath.isEmpty() == false)
    {
        openDatabase(dbPath, true);
    }
}

void LiveLogsModel::slotLogInstancesDisconnect(const std::vector<areg::ConnectedInstance>& instances)
{
    removeInstances(instances);
    std::vector<ITEM_ID> ids(instances.size());
    for (int i = 0; i < static_cast<int>(instances.size()); ++i)
    {
        ids[i] = instances[i].ciCookie;
    }

    emit signalInstanceUnavailable(ids);
}
