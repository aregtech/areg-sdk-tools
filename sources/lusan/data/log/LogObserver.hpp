#ifndef LUSAN_DATA_LOG_LOGOBSERVER_HPP
#define LUSAN_DATA_LOG_LOGOBSERVER_HPP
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
 *  \file        lusan/data/log/LogObserver.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Log observer component with empty service provider.
 *
 ************************************************************************/
/************************************************************************
 * Include files.
 ************************************************************************/

#include "lusan/common/NELusanCommon.hpp"
#include "areg/base/areg_global.h"

#include "lusan/data/log/LogObserverEvent.hpp"
#include "areg/base/SocketDefs.hpp"
#include "areg/component/Component.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areg/component/StubBase.hpp"
#include "areg/logging/areg_log.h"

#include <QObject>
#include <QString>
#include <QMap>

#include <atomic>

/************************************************************************
 * Dependencies.
 ************************************************************************/
class LogCollectorClient;
struct ScopeInfo;
struct LogQueueState;

//!< The callback to notify that the service component started.
typedef void (*FuncLogObserverStarted)();

/**
 * \brief   The log observer component which runs in the multithreading environment.
 *          It is used to support multithreading environment when receives and sends log data from the log collector.
 **/
class LogObserver   : public    QObject
                    , public    areg::Component
                    , protected areg::StubBase
                    , protected LogObserverEventConsumer
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////
public:

    //!< The name of the component thread.
    static constexpr const char* const LogobserverThread    { "LusanLogObserverThread"   };
    //!< The name of the model.
    static constexpr const char* const LogobserverModel     { "LusanLogObserverModel"    };
    //!< The name of the component.
    static constexpr const char* const LogObserverComponent { "LusanLogObserverComponent"};

//////////////////////////////////////////////////////////////////////////
// Public static methods
//////////////////////////////////////////////////////////////////////////
public:
    
    /**
     * \brief   Creates and starts the log observer component.
     * \return  Returns true if the component is started successfully. Otherwise, returns false.
     **/
    static bool createLogObserver(FuncLogObserverStarted callbackStarted);

    /**
     * \brief   Stops the log observer component.
     *          The function stops the log observer component and unloads the model.
     **/
    static void releaseLogObserver();

    /**
     * \brief   Returns the `SocketAddress` object of the connected log collector service.
     **/
    static const areg::SocketAddress& getLogServiceAddress();

    /**
     * \brief   Returns the IP-address of connected log collector.
     **/
    static QString getConnectedAddress();

    /**
     * \brief   Returns the host name of connected log collector service.
     *          If the host name is not set or was not able to resolve,
     *          returns IP-address of the log collector service.
     **/
    static QString getConnectedHostName();

    /**
     * \brief   Returns the port number of connected log collector.
     **/
    static uint16_t getConnectedPort();

    /**
     * \brief    The function returns the path to the database, which is used to log messages.
     **/
    static QString getActiveDatabase();

    /**
     * \brief   Returns the path to the database, which is set in the initialization file.
     *          The path may contain a mask.
     **/
    static QString getInitDatabase();

    /**
     * \brief   Returns the name of the database, which is set in the initialization file.
     *          The name may contain a mask.
     **/
    static QString getConfigDatabaseName();

    /**
     * \brief   Returns the location of the database, which is set in the initialization file.
     *          The location may contain a mask.
     **/
    static QString getConfigDatabaseLocation();

    /**
     * \brief   Sets the name of the database to set in the initialization file.
     *          The name may contain a mask.
     * \param   dbName  The name of the database to set in the initialization file.
     * \return  Returns true if operation succeeds. Otherwise, returns false.
     **/
    static bool setConfigDatabaseName(const QString& dbName);

    /**
     * \brief   Sets the location of the database to set in the initialization file.
     *          The location may contain a mask.
     * \param   dbLocation  The relative or absolute path to the database. The path may contain a mask.
     * \return  Returns true if operation succeeds. Otherwise, returns false.
     **/
    static bool setConfigDatabaseLocation(const QString& dbLocation);

    /**
     * \brief   Returns true if log observer is connected to the log collector.
     **/
    static bool isConnected();

    /**
     * \brief   Connects to the log collector service.
     * \param   address     The IP address of the log collector service.
     * \param   port        The IP port number of the log collector service.
     * \param   dbLocation  The relative or absolute path to the database. The path may contain a mask.
     * \return  Returns true if connected successfully. Otherwise, returns false.
     **/
    static bool connect(const QString& address, uint16_t port, const QString& dbLocation);

    /**
     * \brief   Disconnects from the log collector service. The log observer component remains connected.
     **/
    static void disconnect();

    /**
     * \brief   Pauses running log observer component. It stops logging messages, but keeps database active.
     *          On resume it will continue log messages in the active database.
     * \return  Returns true if operation succeeds. Otherwise, returns false.
     **/
    static bool pause();

    /**
     * \brief   Resumes the log observer component. It starts logging messages in the active database.
     * \return  Returns true if operation succeeds. Otherwise, returns false.
     **/
    static bool resume();

    /**
     * \brief   Stops the log observer component. It stops logging messages and closes the database.
     *          On next start it will create new database.
     **/
    static void stop();

    /**
     * \brief   Restarts stopped log observer component. On start it creates new logging database.
     * \param   dbLocation  The relative or absolute path to the database. The path may contain a mask.
     * \return  Returns true if operation succeeds. Otherwise, returns false.
     **/
    static bool restart(const QString & dbLocation = QString());
    
    /**
     * \brief   Requests the list of connected instances that make logs.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestInstances();
    
    /**
     * \brief   Requests the list of registered scopes of the specified connected instance.
     * \param   target  The cookie ID of the target instance to receive the list of registered scopes.
     *                  If the target is areg::TARGET_ALL (or 0), it receives the list of scopes of all connected instances.
     *                  Otherwise, should be indicated the valid cookie ID of the connected log instance.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestScopes(ITEM_ID target = areg::TARGET_ALL);
    
    /**
     * \brief   Requests to update the priority of the logging message to receive.
     *          The indicated scopes can be scope group.
     * \param   target  The valid cookie ID of the target to update the log message priority.
     *                  This value cannot be areg::TARGET_ALL (or 0).
     * \param   scopes  The list of scopes of scope group to update the priority.
     *                  The scope group should  end with '*'. For example 'areg_base_*'.
     *                  In this case the ID of the scope can be 0.
     * \param   count   The number of scope entries in the list.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestChangeScopePrio(ITEM_ID target, const ScopeInfo* scopes, uint32_t count);
    
    /**
     * \brief   Requests to save current configuration of the specified target. This is normally called when update the log priority of the instance,
     *          so that on next start the application logs message of the scopes and priorities currently set.
     * \param   target  The cookie ID of the target instance to save the configuration.
     *                  If the target is areg::TARGET_ALL (or 0), the request is sent to all connected instances.
     *                  Otherwise, should be indicated the valid cookie ID of the connected log instance.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestSaveConfig(ITEM_ID target = areg::TARGET_ALL);

    /**
     * \brief   Requests the specified target to read its log configuration file again, so that its
     *          scope priorities go back to what the file holds. The updated scope list follows.
     * \param   target  The cookie ID of the target instance.
     *                  If the target is areg::TARGET_ALL (or 0), the request is sent to all connected instances.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestRestoreConfig(ITEM_ID target = areg::TARGET_ALL);

    /**
     * \brief   Requests the specified target to start or stop sending the logs it produces. A stopped
     *          target keeps generating its logs and drops them, and its priorities are not touched.
     * \param   target  The cookie ID of the target instance.
     *                  If the target is areg::TARGET_ALL (or 0), the request is sent to all connected instances.
     * \param   state   The state the target should take.
     * \return  Returns true if processed with success. Otherwise, returns false.
     **/
    static bool requestSourceState(ITEM_ID target, areg::LogSourceState state);
    
    /**
     * \brief   Saves the configuration of the log observer in the configuration file.
     **/
    static void saveLoggerConfig();
    
    /**
     * \brief   Called by system to instantiate the component.
     * \param   entry   The entry of registry, which describes the component.
     * \param   owner   The component owning thread.
     * \return  Returns instantiated component to run in the system
     **/
    static areg::Component * CreateComponent( const areg::ComponentEntry & entry, areg::ComponentThread & owner );
    
    /**
     * \brief   Called by system to delete component and free resources.
     * \param   compObject  The instance of component previously created by CreateComponent method.
     * \param   entry   The entry of registry, which describes the component.
     **/
    static void DeleteComponent( areg::Component & compObject, const areg::ComponentEntry & entry );
    
    /**
     * \brief   Returns the pointer of log observer component if loaded. Otherwise, returns null.
     **/
    static LogObserver* getComponent();
    
    /**
     * \brief   Call to query and get list of names of connected instances from log database.
     * \param   names   On output, contains the list of names of connected instances.
     **/
    static void queryLogInstanceNames(std::vector<areg::String>& names);
    
    /**
     * \brief   Call to query and get list of IDs of connected instances from log database
     * \param   ids     On output, contains the list of IDs of connected instances.
     **/
    static void queryLogInstances(std::vector<ITEM_ID>& ids);
    
    /**
     * \brief   Call to query and get list of names of threads of the connected instances from log database.
     * \param   names   On output, contains the list of all thread names that sent messages.
     **/
    static void queryLogThreadNames(std::vector<areg::String>& names);
    
    /**
     * \brief   Call to query and get list of IDs of threads of the connected instances from log database.
     * \param   ids     On output, contains the list of all thread IDs that sent messages.
     **/
    static void queryLogThreads(std::vector<ITEM_ID>& ids);
    
    /**
     * \brief   Call to get the list of log priorities.
     * \param   names   On output, contains the names of all priorities.
     **/
    static void queryPriorityNames(std::vector<areg::String>& names);
    
    /**
     * \brief   Call to query and get information of connected instances from log database.
     *          This query will receive list of all registered instances.
     * \param   infos   On output, contains the list of information of all registered instances in database.
     **/
    static void queryLogInstanceInfos(std::vector< areg::ConnectedInstance>& infos);
    
    /**
     * \brief   Call to query and get information of log scopes of specified instance from log database.
     *          This query will receive list of all registered scopes.
     * \param   scopes  On output, contains the list of all registered scopes in database related with the specified instance ID.
     * \param   instID  The ID of the instance.
     **/
    static void queryLogInstScopes(std::vector<areg::ScopeEntry>& scopes, ITEM_ID instId);
    
    /**
     * \brief   Call to get all log messages from log database.
     * \param   messages   On output, contains the list of all log messages.
     **/
    static void queryLogMessages(std::vector<areg::SharedBuffer>& messages);
    
    /**
     * \brief   Call to get log messages of the specified instance from log database.
     *          If `instId` is `areg::COOKIE_ANY` it receives the list of all instances
     *          similar to the call to `getLogMessages()`.
     * \param   messages    On output, contains the list of log messages of the specified instance.
     * \param   instId  The ID of the instance to get log messages.
     *                  If `areg::COOKIE_ANY` it receives log messages of all instances.
     **/
    static void queryLogInstMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId = areg::COOKIE_ANY);
    
    /**
     * \brief   Call to get log messages of the specified scope from log database.
     *          If `scopeId` is `0` it receives the list of all scopes
     *          similar to the call to `getLogMessages()`.
     * \param   messages    On output, contains the list of log messages of the specified scope.
     * \param   scopeId     The ID of the scope to get log messages.
     *                      If `0` it receives log messages of all scopes.
     **/
    static void queryLogScopeMessages(std::vector<areg::SharedBuffer>& messages, uint32_t scopeId = 0);
    
    /**
     * \brief   Call to get log messages of the specified instance and log scope ID from log database.
     *          If `instId` is `areg::COOKIE_ANY` and `scopeId` is `0`, it receives the list of all logs
     *          similar to the call to `getLogMessages()`.
     * \param   messages    On output, contains the list of log messages of the specified instance and scope.
     * \param   instId      The ID of the instance to get log messages.
     *                      If `areg::COOKIE_ANY` it receives log messages of all instances.
     * \param   scopeId     The ID of the scope to get log messages.
     *                      If `0` it receives log messages of all scopes.
     **/
    static void queryLogMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId, uint32_t scopeId);

    /**
     * \brief   Moves the received log messages of every batch up to the given one into the lists.
     *          Called by the live window when signalLogBatchReady() reaches it.
     * \param   sequence    The sequence number of the newest batch to take.
     * \param[out] logs     The log messages are appended, oldest first.
     * \param[out] rowIds   The database id of every message is appended, 0 if not in the database.
     * \return  The number of messages dropped from the taken batches because the window did not
     *          take them in time. The database has them.
     **/
    static uint32_t takeLogBatches(uint64_t sequence, std::vector<areg::SharedBuffer>& logs, std::vector<uint32_t>& rowIds);

    /**
     * \brief   Reads the state of the queue of log messages that wait to be saved in the log file.
     * \param[out] state    The state of the queue.
     * \return  Returns true if the logs are saved in a log file now.
     **/
    static bool queryQueueState(LogQueueState& state);
    
private:
    
    /**
     * \brief   Instantiates the component object.
     * \param   entry   The entry of registry, which describes the component.
     * \param   ownerThread The instance of component owner thread.
     **/
    LogObserver(const areg::ComponentEntry & entry, areg::ComponentThread & ownerThread);
    
    virtual ~LogObserver();
    
//////////////////////////////////////////////////////////////////////////
// Static methods
//////////////////////////////////////////////////////////////////////////
private:
    /**
     * \brief   Returns instance of the client. The log observer component should be already loaded.
     **/
    static LogCollectorClient& getClient();

//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:

    /**
     * \brief   The signal is triggered when initializing and configuring the observer.
     * \param   isEnabled       The flag, indicating whether the logging service is enabled or not.
     * \param   address         The IP address of the log collector service set in the configuration file.
     * \param   port            The IP port number of the log collector service set in the configuration file.
     **/
    void signalLogObserverConfigured(bool isEnabled, const QString& address, uint16_t port);

    /**
     * \brief   The signal event triggered when initializing and configuring the observer.
     * \param   isEnabled       The flag, indicating whether the logging in the database is enabler or not.
     * \param   dbName          The name of the  supported database.
     * \param   dbLocation      The relative or absolute path the database. The path may contain a mask.
     * \param   dbUser          The database user to use when log in. If null or empty, the database may not require the user name.
     **/
    void signalLogDbConfigured(bool isEnabled, const QString& dbName, const QString& dbLocation, const QString& dbUser);

    /**
     * \brief   The signal is triggered when the observer connects or disconnects from the log collector service.
     * \param   isConnected     Flag, indicating whether observer is connected or disconnected.
     * \param   address         The IP address of the log collector service to connect or disconnect.
     * \param   port            The IP port number of the log collector service to connect or disconnect.
     **/
    void signalLogServiceConnected(bool isConnected, const QString& address, uint16_t port);

    /**
     * \brief   The signal trigger when starting or pausing the log observer.
     * \param   isStarted       The flag indicating whether the lob observer is started or paused.
     **/
    void signalLogObserverStarted(bool isStarted);

    /**
     * \brief   The signal is triggered when the logging database is created.
     * \param   dbLocation      The relative or absolute path to the logging database.
     **/
    void signalLogDbCreated(const QString& dbLocation);

    /**
     * \brief   The signal is triggered when fails to send or receive message.
     **/
    void signalLogMessagingFailed();

    /**
     * \brief   The signal is triggered when receive the list of connected instances that make logs.
     * \param   instances   The list of the connected instances.
     **/
    void signalLogInstancesConnect(const std::vector<areg::ConnectedInstance>& instances);

    /**
     * \brief   The signal is triggered when receive the list of disconnected instances that make logs.
     * \param   instances   The list of IDs of the disconnected instances.
     * \param   count       The number of entries in the list.
     **/
    void signalLogInstancesDisconnect(const std::vector<areg::ConnectedInstance>& instances);

    /**
     * \brief   The signal is triggered when connection with the log collector service is lost.
     * \param   instances   The list of disconnected instances.
     **/
    void signalLogServiceDisconnected();

    /**
     * \brief   The signal is triggered when receive the list of the scopes registered in an application.
     * \param   cookie  The cookie ID of the connected instance / application. Same as sLogInstance::liCookie
     * \param   scopes  The list of the scopes registered in the application. Each entry contains the ID of the scope, message priority and the full name.
     **/
    void signalLogRegisterScopes(ITEM_ID cookie, const std::vector<areg::ScopeEntry>& scopes);

    /**
     * \brief   The signal is triggered when receive the list of previously registered scopes with new priorities.
     * \param   cookie  The cookie ID of the connected instance / application. Same as sLogInstance::liCookie
     * \param   scopes  The list of previously registered scopes. Each entry contains the ID of the scope, message priority and the full name.
     **/
    void signalLogUpdateScopes(ITEM_ID cookie, const std::vector <areg::ScopeEntry>& scopes);

    /**
     * \brief   The signal is triggered when a new batch of received log messages waits for the
     *          live window. The receiver takes it with takeLogBatches().
     * \param   sequence    The sequence number of the batch.
     **/
    void signalLogBatchReady(uint64_t sequence);

    /**
     * \brief   The signal is triggered when the log observer instance is activated or shutdown.
     * \param   isStarted       The flag indicating whether the log observer instance is started or stopped.
     * \param   address         The IP address of the log observer instance.
     * \param   port            The TCP port number of the log observer instance.
     * \param   filePath        The file path of the log file, if any. If empty, no file is used.
     **/
    void signalLogObserverInstance(bool isStarted, const QString& address, uint16_t port, const QString& filePath);

    /**
     * \brief   The signal is triggered when a log source started or stopped sending the logs it produces.
     * \param   cookie      The cookie ID of the log source.
     * \param   state       The state of the source: it sends its logs, or it drops them.
     * \param   byObserver  The cookie ID of the observer that asked for it, zero when the collector did.
     **/
    void signalLogSourceState(ITEM_ID cookie, uint8_t state, ITEM_ID byObserver);

    /**
     * \brief   The signal is triggered when a log source read its configuration file again.
     * \param   cookie      The cookie ID of the log source.
     **/
    void signalLogConfigRestored(ITEM_ID cookie);

/************************************************************************/
// IELogObserverEventConsumer overrides
/************************************************************************/
protected:
    void process_event(const LogObserverEventData & data) override;

/************************************************************************/
// StubBase overrides. Triggered by Component on startup.
/************************************************************************/

    /**
     * \brief   This function is triggered by Component when starts up.
     * \param   holder  The holder component of service interface of Stub.
     **/
    void startup_service_interface( areg::Component & holder ) override;

    /**
     * \brief   This function is triggered by Component when shuts down.
     * \param   holder  The holder component of service interface of Stub.
     **/
    void shutdown_service_interface( areg::Component & holder ) noexcept override;

//////////////////////////////////////////////////////////////////////////
// These methods must exist, but can have empty body
//////////////////////////////////////////////////////////////////////////
protected:
/************************************************************************/
// StubBase overrides. Public pure methods
/************************************************************************/

    /**
     * \brief   Sends update notification message to all clients.
     **/
    void send_notification(uint32_t /*attrIndex*/) override;

    /**
     * \brief   Sends error message to clients.
     **/
    void error_request(areg::CallType /*kind*/, uint32_t /*index*/, bool /*msgCancel*/) override;

/************************************************************************/
// IEStubEventConsumer interface overrides.
/************************************************************************/

    /**
     * \brief   Triggered to process service request event.
     **/
    void process_request_event(areg::ServiceRequestEvent& /*eventElem*/) override;

    /**
     * \brief   Triggered to process attribute update notification event.
     **/
    void process_attribute_event(areg::ServiceRequestEvent& /*eventElem*/) override;

//////////////////////////////////////////////////////////////////////////
// slots
//////////////////////////////////////////////////////////////////////////
private slots:
/************************************************************************
 * LogObserver component slots
 ************************************************************************/

    /**
     * \brief   The callback of the event triggered when initializing and configuring the observer.
     *          The callback indicates the IP address and port number of the log collector service set
     *          in the configuration file.
     * \param   isEnabled       The flag, indicating whether the logging service is enabled or not.
     * \param   address         The null-terminated string of the IP address of the log collector service set in the configuration file.
     * \param   port            The IP port number of the log collector service set in the configuration file.
     **/
    void slotLogObserverConfigured(bool isEnabled, const std::string & address, uint16_t port);

    /**
     * \brief   The callback of the event triggered when initializing and configuring the observer.
     *          The callback indicates the supported database, the database location or URI and
     *          the database user name.
     * \param   isEnabled       The flag, indicating whether the logging in the database is enabler or not.
     * \param   dbName          The name of the  supported database.
     * \param   dbLocation      The relative or absolute path the database. The path may contain a mask.
     * \param   dbUser          The database user to use when log in. If null or empty, the database may not require the user name.
     **/
    void slotLogDbConfigured(bool isEnabled, const std::string & dbName, const std::string & dbLocation, const std::string & dbUser);

    /**
     * \brief   The callback of the event triggered when the observer connects or disconnects from the log collector service.
     * \param   isConnected     Flag, indicating whether observer is connected or disconnected.
     * \param   address         The IP address of the log collector service to connect or disconnect.
     * \param   port            The IP port number of the log collector service to connect or disconnect.
     **/
    void slotLogServiceConnected(bool isConnected, const std::string & address, uint16_t port);

    /**
     * \brief   The callback of the event trigger when starting or pausing the log observer.
     *          If the log observer is paused, on start it continues to write logs in the same file.
     *          If the log observer is stopped (disconnected is called), on start it creates new file.
     * \param   isStarted       The flag indicating whether the lob observer is started or paused.
     **/
    void slotLogObserverStarted(bool isStarted);

    /**
     * \brief   The callback of the event triggered when the logging database is created.
     * \param   dbLocation      The relative or absolute path to the logging database.
     **/
    void slotLogDbCreated(const std::string & dbLocation);

    /**
     * \brief   The callback of the event triggered when fails to send or receive message.
     **/
    void slotLogMessagingFailed();

    /**
     * \brief   The callback of the event triggered when receive the list of connected instances that make logs.
     * \param   instances   The list of the connected instances.
     **/
    void slotLogInstancesConnect(const std::vector< areg::ConnectedInstance > & instances);

    /**
     * \brief   The callback of the event triggered when receive the list of disconnected instances that make logs.
     * \param   instances   The list of IDs of the disconnected instances.
     * \param   count       The number of entries in the list.
     **/
    void slotLogInstancesDisconnect(const std::vector< areg::ConnectedInstance > & instances);

    /**
     * \brief   The callback of the event triggered when connection with the log collector service is lost.
     * \param   instances   The list of disconnected instances.
     **/
    void slotLogServiceDisconnected();

    /**
     * \brief   The callback of the event triggered when receive the list of the scopes registered in an application.
     * \param   cookie  The cookie ID of the connected instance / application. Same as sLogInstance::liCookie
     * \param   scopes  The list of the scopes registered in the application. Each entry contains the ID of the scope, message priority and the full name.
     * \param   count   The number of scope entries in the list.
     **/
    void slotLogRegisterScopes(ITEM_ID cookie, const ScopeInfo* scopes, int count);

    /**
     * \brief   The callback of the event triggered when receive the list of previously registered scopes with new priorities.
     * \param   cookie  The cookie ID of the connected instance / application. Same as sLogInstance::liCookie
     * \param   scopes  The list of previously registered scopes. Each entry contains the ID of the scope, message priority and the full name.
     * \param   count   The number of scope entries in the list.
     **/
    void slotLogUpdateScopes(ITEM_ID cookie, const ScopeInfo* scopes, int count);

    /**
     * \brief   The callback of the event triggered when the first log message of a new batch is received.
     * \param   sequence    The sequence number of the batch.
     **/
    void slotLogBatchReady(uint64_t sequence);

    /**
     * \brief   The callback of the event triggered when a log source started or stopped sending its logs.
     * \param   cookie      The cookie ID of the log source.
     * \param   state       The state of the source: it sends its logs, or it drops them.
     * \param   byObserver  The cookie ID of the observer that asked for it, zero when the collector did.
     **/
    void slotLogSourceState(ITEM_ID cookie, uint8_t state, ITEM_ID byObserver);

    /**
     * \brief   The callback of the event triggered when a log source read its configuration file again.
     * \param   cookie      The cookie ID of the log source.
     **/
    void slotLogConfigRestored(ITEM_ID cookie);

private:
    inline LogObserver& self();

    /**
     * \brief   Passes the data of a log collector callback to the component thread.
     *          It does nothing while the service is not running, so a callback arriving on a
     *          socket thread during shutdown is dropped instead of reaching a dispatcher
     *          that has already been torn down.
     * \param   data    The data of the event to deliver.
     **/
    void postObserverEvent(LogObserverEventData && data);

private:
    LogCollectorClient& mLogClient;     //!< Log observer client.
    areg::String        mConfigFile;    //!< The path to config file.
    std::atomic_bool    mIsRunning;     //!< True between the startup and the shutdown of the service.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    LogObserver() = delete;
    AREG_NOCOPY_NOMOVE( LogObserver );
};

//////////////////////////////////////////////////////////////////////////
// LogObserver class inline methods
//////////////////////////////////////////////////////////////////////////

inline LogObserver& LogObserver::self()
{
    return (*this);
}

#endif  // LUSAN_DATA_LOG_LOGOBSERVER_HPP
