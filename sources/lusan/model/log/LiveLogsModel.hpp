#ifndef LUSAN_MODEL_LOG_LIVELOGSMODEL_HPP
#define LUSAN_MODEL_LOG_LIVELOGSMODEL_HPP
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
 *  \file        lusan/model/log/LiveLogsModel.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Log Viewer Model.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/model/log/LoggingModelBase.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areglogger/client/LogObserverApi.h"

#include <QList>
#include <QMap>

#include <deque>

/**
 * \brief   The model for the log viewer window.
 **/
class LiveLogsModel : public LoggingModelBase
{
    Q_OBJECT
    
//////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   The number of received log entries the live view keeps in memory.
     *          When it is reached, the oldest entries are dropped. They stay
     *          readable in the log database, which the offline view opens.
     **/
    static constexpr uint32_t   LIVE_LOG_CAPACITY   { 100000u };

    /**
     * \brief   The number of oldest entries dropped in one block once the capacity
     *          is reached. Dropping a block keeps the cost of one received message
     *          close to a plain append.
     **/
    static constexpr uint32_t   LIVE_LOG_EVICT_BLOCK{ 10000u };

    /**
     * \brief   The number of rows read from the log file in one step at an edge of the window.
     **/
    static constexpr uint32_t   LIVE_LOG_READ_BLOCK { 10000u };

    /**
     * \brief   The number of newest received logs kept while the window is parked. They cover the
     *          logs the log file has not saved yet when the window follows the logs again.
     **/
    static constexpr uint32_t   LIVE_LOG_TAIL       { 10000u };

//////////////////////////////////////////////////////////////////////////
// Static methods
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Generates and returns file name of the log database base on the information set in the initialization file.
     *          Normalizes the file name if it contains a mask, such as "log_%time%.sqlog".
     **/
    static QString generateFileName();
    
    /**
     * \brief   Generates and returns the path to the log database new file.
     *          The log database location and file name are set in the initialization file.
     *          Normalizes the file name if it contains a mask, such as "log_%time%.sqlog".
     **/
    static QString newFileName();
    
//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit LiveLogsModel(QObject *parent = nullptr);
    
    virtual ~LiveLogsModel();

//////////////////////////////////////////////////////////////////////////
// Operations and attributes
//////////////////////////////////////////////////////////////////////////
public:
    
    /**
     * \brief   Setup logging model.
     **/    
    void setupModel() override;
    
    /**
     * \brief   Release logging model.
     **/    
    void releaseModel() override;
    
    /**
     * \brief   Call to start connection to the log collector service.
     * \param   hostName    The host name of the log collector service.
     * \param   portNr      The port number of the log collector service.
     * \return  True if the connection process started, false otherwise.
     **/
    bool connectService(const QString& hostName = "", unsigned short portNr = 0u);

    /**
     * \brief   Disconnects the log observer from the log collector service. The model closes
     *          its read connection before the observer closes the log file, and opens the file
     *          again afterwards.
     **/
    void disconnectService();

    /**
     * \brief   Triggered when service is connected.
     * \param   isConnected  True if the service is connected, false otherwise.
     * \param   address      The address of the service.
     * \param   port         The port of the service.
     * \param   dbPath       The path to the database.
     **/
    void serviceConnected(bool isConnected, const QString& address, uint16_t port, const QString& dbPath);

    /**
     * \brief   Returns true if application is connected to the log collector service.
     **/
    inline bool isConnected() const;

    /**
     * \brief   Returns the address of the log collector service.
     **/
    inline QString getLofServiceAddress() const;

    /**
     * \brief   Returns the port of the log collector service.
     **/
    inline uint16_t getLogServicePort() const;

    /**
     * \brief   Call to pause logging. When logging is paused,
     *          on resume it continues writing logs in the same database.
     **/
    void pauseLogging();

    /**
     * \brief   Call to resume logging. When logging is resumed,
     *          it continues writing logs in the same database.
     *          Only paused logging can be resumed.
     **/
    void resumeLogging();

    /**
     * \brief   Call to stop logging. When logging is stopped,
     *          it closes the database and stops writing logs.
     *          On restart, it creates new database. The model reads
     *          the closed database afterwards.
     **/
    void stopLogging();

    /**
     * \brief   Call to restart logging. When logging is restarted,
     *          it creates new database.
     * \param   dbName  The database name to restart logging.
     *                  If empty string, uses the name set in the configuration file.
     *                  The name may have a mask, such as "log_%time%.sqlog",
     **/
    void restartLogging(const QString & dbName = QString());

    /**
     * \brief   Parks the window: received logs are counted and kept aside, the rows of the
     *          window stay as they are. Following the logs again goes through resumeFollowing().
     **/
    void park();

    /**
     * \brief   Returns true while the window is parked.
     **/
    inline bool isParked() const;

    /**
     * \brief   Returns the number of logs received since the window was parked.
     **/
    inline uint32_t newLogCount() const;

    /**
     * \brief   Returns true if the log file has rows before the first row of the window.
     **/
    inline bool hasEarlierRows() const;

    /**
     * \brief   Returns true if the log file has rows after the last row of the window.
     **/
    inline bool hasLaterRows() const;

    /**
     * \brief   Reads a block of rows before the first row of the window from the log file. The
     *          window drops rows at its end to stay within its capacity.
     * \return  The number of rows added to the window.
     **/
    int readEarlierRows();

    /**
     * \brief   Reads a block of rows after the last row of the window from the log file. The
     *          window drops rows at its start to stay within its capacity.
     * \return  The number of rows added to the window.
     **/
    int readLaterRows();

    /**
     * \brief   Fills the window with the first rows of the log file, if the window does not
     *          start there already.
     * \return  True if the rows of the window were replaced.
     **/
    bool readFirstRows();

    /**
     * \brief   Ends the parking: the window gets the newest logs and follows them again.
     **/
    void resumeFollowing();

    /**
     * \brief   Empties the window. The rows it held are not read back from the log file.
     **/
    void clearWindow();

//////////////////////////////////////////////////////////////////////////
// Signals.
//////////////////////////////////////////////////////////////////////////
signals:
    /**
     * \brief   The signal is triggered when received log messages were not added to the window
     *          because it did not take them in time. The log database has them.
     * \param   count   The number of log messages left out.
     **/
    void signalLogsSkipped(uint32_t count);

    /**
     * \brief   The signal is triggered when the number of logs received while parked changes.
     * \param   count   The number of logs received since the window was parked, 0 when it follows again.
     **/
    void signalNewLogs(uint32_t count);

//////////////////////////////////////////////////////////////////////////
// Slots.
//////////////////////////////////////////////////////////////////////////
private slots:
    /**
     * \brief   The slot is triggered when receive message to log.
     * \param   logMessage  The structure of the message to log.
     * \param   rowId       The database id of the message, 0 if the message is not in the database.
     **/
    void slotLogMessage(const areg::SharedBuffer& logMessage, uint32_t rowId);

    /**
     * \brief   The slot is triggered when a new batch of received log messages waits for the window.
     *          Adds every waiting batch up to the given one with one insertion.
     * \param   sequence    The sequence number of the batch.
     **/
    void slotLogBatchReady(uint64_t sequence);
    
    /**
     * \brief   The slot is triggered when receive the list of disconnected instances that make logs.
     * \param   instances   The list of IDs of the disconnected instances.
     **/
    void slotLogInstancesDisconnect(const std::vector<areg::ConnectedInstance >& instances);
    
//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:

    void _setupSignals(bool doSetup);

    /**
     * \brief   Closes the read connection of the model and returns the path of the file it read.
     **/
    QString _releaseDatabase();

    /**
     * \brief   Opens the file again with a read connection.
     * \param   dbPath  The path of the file to open. Nothing is opened if empty.
     **/
    void _restoreDatabase(const QString& dbPath);

    /**
     * \brief   Adds received logs at the bottom of the window, or keeps them aside while parked.
     **/
    void _receiveLogs(std::vector<areg::SharedBuffer>&& logs, std::vector<uint32_t>&& rowIds);

    /**
     * \brief   Forgets the parking and the edges of the window, for a new or emptied window.
     **/
    void _resetWindowState(uint32_t floorId, const areg::logger::LogSqliteDatabase::LogPosition& floorPlace);

//////////////////////////////////////////////////////////////////////////
// Member variable
//////////////////////////////////////////////////////////////////////////
private:
    bool                    mIsConnected;           //!< Flag to indicate whether application is connected to log collector service
    QString                 mAddress;               //!< The address of the log collector service
    uint16_t                mPort;                  //!< The port of the log collector service
    bool                    mSignalsSetup;          //!< The flag, indicating that the signals were setup
    QMetaObject::Connection mConLogger;             //!< The connection signal for log messages
    QMetaObject::Connection mConLogs;               //!< The connection signal for service connection
    QMetaObject::Connection mConInstancesConnect;   //!< The connection signal for instances connect
    QMetaObject::Connection mConInstancesDisconnect;//!< The connection signal for instances disconnect
    QMetaObject::Connection mConServiceDisconnected;//!< The connection signal for service disconnected
    QMetaObject::Connection mConRegisterScopes;     //!< The connection signal for register scopes
    QMetaObject::Connection mConUpdateScopes;       //!< The connection signal for update scopes

    bool                    mParked;                //!< True while received logs are kept aside.
    bool                    mAtStart;               //!< True if the window starts at the first row of the log file.
    bool                    mAtEnd;                 //!< True if the window ends at the newest row it knows of.
    uint32_t                mNewLogs;               //!< The logs received since the window was parked.
    uint32_t                mLastId;                //!< The greatest id of a received log.
    areg::logger::LogSqliteDatabase::LogPosition mLastPlace;   //!< The place of the newest received log.
    uint32_t                mFloorId;               //!< The rows up to this id were cleared and are not read back.
    areg::logger::LogSqliteDatabase::LogPosition mFloorPlace;  //!< The place of the row of mFloorId.
    uint32_t                mTailLostId;            //!< The greatest id of a log the parked tail let go.
    std::deque<areg::SharedBuffer>  mTailLogs;      //!< The newest logs received while parked.
    std::deque<uint32_t>    mTailIds;               //!< The ids of mTailLogs, in the same order.
};

//////////////////////////////////////////////////////////////////////////
// LiveLogsModel class inline methods.
//////////////////////////////////////////////////////////////////////////

inline bool LiveLogsModel::isConnected() const
{
    return mIsConnected;
}

inline QString LiveLogsModel::getLofServiceAddress() const
{
    return mAddress;
}

inline uint16_t LiveLogsModel::getLogServicePort() const
{
    return mPort;
}

inline bool LiveLogsModel::isParked() const
{
    return mParked;
}

inline uint32_t LiveLogsModel::newLogCount() const
{
    return mNewLogs;
}

inline bool LiveLogsModel::hasEarlierRows() const
{
    return (mAtStart == false) && mDatabase.is_operable();
}

inline bool LiveLogsModel::hasLaterRows() const
{
    return (mAtEnd == false) && mDatabase.is_operable();
}

#endif // LUSAN_MODEL_LOG_LiveLogsModel_HPP
