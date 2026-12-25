#ifndef LUSAN_MODEL_LOG_LOGGINGMODELBASE_HPP
#define LUSAN_MODEL_LOG_LOGGINGMODELBASE_HPP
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
 *  \file        lusan/model/log/LoggingModelBase.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Logging model base class.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/model/common/TableModelBase.hpp"
#include "lusan/model/log/IELogChildRows.hpp"

#include "areg/base/File.hpp"
#include "areg/base/SharedBuffer.hpp"
#include "areg/base/String.hpp"
#include "areg/base/SyncPrimitives.hpp"
#include "areg/base/Thread.hpp"
#include "areg/base/ThreadConsumer.hpp"
#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/areg_log.h"
#include "areglogger/db/LogSqliteDatabase.hpp"
#include "areglogger/db/SqliteStatement.hpp"

#include <QHash>
#include <QList>
#include <QSet>
#include <QString>
#include <QVariant>

#include <any>
#include <map>
#include <vector>


/************************************************************************
 * Dependencies
 ************************************************************************/
class IELogColumn;
class LogViewerFilter;
class ScopeLogViewerFilter;
class ScopeRoot;

/**
 * \brief   Base class for log viewer models (live and offline).
 *          Provides common data and interface for log models.
 **/
class LoggingModelBase  : public    TableModelBase
                        , protected areg::ThreadConsumer
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
public:

    //!< The index of columns (reusing LoggingModelBase columns for compatibility)
    //!< The role that answers whether the row belongs to the call the Scope Analyzer holds.
    //!< A delegate reads it to mark the row apart without taking any width from the cell.
    static constexpr int    AnalyzedRole    { Qt::ItemDataRole::UserRole + 2 };

    //!< The role that answers whether the row is the first of a calendar day. A delegate
    //!< reads it to draw the boundary, so a day change is found while scrolling.
    static constexpr int    DayChangeRole   { Qt::ItemDataRole::UserRole + 3 };

    //!< The role that answers the database id of the row, the `logs.id` of the log file.
    //!< Zero if the row has no id in the file.
    static constexpr int    RowIdRole       { Qt::ItemDataRole::UserRole + 4 };

    //!< The role that answers the level of the most severe marker of the row, as an int.
    //!< Nothing if the row has no marker.
    static constexpr int    MarkerRole      { Qt::ItemDataRole::UserRole + 5 };

    //!< The role that answers the id an extension gave a child row of a log row, as an
    //!< unsigned int. Nothing on a log row.
    static constexpr int    ChildIdRole     { Qt::ItemDataRole::UserRole + 6 };

    //!< The role that answers the text the search reads in a child row, as a string.
    //!< Nothing on a log row, where the search reads the message of the log.
    static constexpr int    SearchTextRole  { Qt::ItemDataRole::UserRole + 7 };

    //!< The role that answers the text a copy writes for a child row, as a string, if the
    //!< extension gave one. Nothing on a log row.
    static constexpr int    CopyTextRole    { Qt::ItemDataRole::UserRole + 8 };

    //!< A marker of a log row, as the log file keeps it.
    using LogMarker     = areg::logger::LogSqliteDatabase::LogMarker;

    //!< The markers of the log rows, by the database id of the row, each list in the order set.
    using MapMarkers    = QHash<uint32_t, std::vector<LogMarker>>;

    enum class eColumn : int
    {
          LogColumnInvalid  = -1    //!< Invalid column index, used for error checking
        , LogColumnPriority = 0     //!< Log message priority
        , LogColumnTimestamp        //!< Log message timestamp
        , LogColumnTimeReceived     //!< Log message time received logs
        , LogColumnTimeDuration     //!< Duration in milliseconds since scope message is activated
        , LogColumnSource           //!< Log message source name
        , LogColumnSourceId         //!< Log message source ID
        , LogColumnThread           //!< Log message thread name
        , LogColumnThreadId         //!< Log message thread ID
        , LogColumnScopeId          //!< Log message scope ID
        , LogColumnMessage          //!< Log message text
        , LogColumnRail             //!< The narrow leading column carrying the priority rail

        , LogColumnCount            //!< Maximum number of columns

        , LogColumnExtensionFirst = 64  //!< The id of the first column an extension adds
    };

    //!< The logging type, indicating the state of the logging model
    enum class eLogging : int
    {
          LoggingUndefined  = 0 // Undefined logging state
        , LoggingLive           // Live logging, connected to the log collector service
        , LoggingOffline        // Offline logging, reading from a database file
        , LoggingDisconneced    // Logging was live, it is disconnected from the log collector service, but still is connected to the database.
    };

    //!< The width of the leading rail column, in pixels. It never changes.
    static constexpr int        RailWidth       { 20 };

    //!< Number of entries the reading thread pulls from the database in one step.
    //!< Used when the caller did not ask for an explicit step size.
    static constexpr int32_t    READ_CHUNK_SIZE { 1000 };

    /**
     * \brief   One stretch of time during which a scope is kept out of the view. A span with
     *          no end is still open, and a span that starts at zero covers the whole session.
     **/
    struct sRefusedSpan
    {
        TIME64  from    { 0 };  //!< The moment the scope stopped being shown.
        TIME64  to      { 0 };  //!< The moment it started being shown again, 0 while still refused.
    };

    using   ListSpans       = QList<LoggingModelBase::sRefusedSpan>;
    using   MapScopeSpans   = QHash<uint32_t, LoggingModelBase::ListSpans>;
    using   MapRefused      = QHash<ITEM_ID, LoggingModelBase::MapScopeSpans>;

    using   ListColumns     = QList<LoggingModelBase::eColumn>;
    using   ListLogs        = std::vector<areg::SharedBuffer>;
    using   ListRowIds      = std::vector<uint32_t>;
    using   ListInstances   = std::vector< areg::ConnectedInstance>;

    /**
     * \brief   The time a process was connected to the log collector, in microseconds since the epoch.
     **/
    struct sConnection
    {
        ITEM_ID     cookie          { areg::COOKIE_UNKNOWN };   //!< The ID of the process.
        int64_t     connected       { 0 };  //!< The time the process connected, as it reports it itself.
        int64_t     disconnected    { 0 };  //!< The time it disconnected. 0 if it was connected when the log file ended.
    };

    using   ListScopes      = std::vector< areg::ScopeEntry>;
    using   MapScopes       = std::map<ITEM_ID, ListScopes>;
    using   ListExpanded    = std::vector<QModelIndex>;
    using   RootList        = std::vector<ScopeRoot*>;

//////////////////////////////////////////////////////////////////////////
// Static methods
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Returns the file extension of the logs database.
     **/
    static const QString & getFileExtension();

    /**
     * \brief   Returns the fixed list of header names.
     **/
    static const QStringList&  getHeaderList();

    /**
     * \brief   Returns the fixed list of header sizes.
     *          The sizes are in pixels and correspond to the header names.
     **/
    static const QList<int>& getHeaderWidths();
    
    /**
     * \brief   Returns the columns a table shows when it has no saved layout, with the
     *          extension columns that are shown by default.
     **/
    static QList<LoggingModelBase::eColumn> getDefaultColumns();

    /**
     * \brief   Returns every column a table can show, the extension columns last.
     **/
    static QList<LoggingModelBase::eColumn> allColumns();

    /**
     * \brief   Returns the text of the header of the column, empty for an unknown column.
     **/
    static QString getColumnTitle(LoggingModelBase::eColumn column);

    /**
     * \brief   Returns the name of the column in the column lists and menus, empty for an
     *          unknown column.
     **/
    static QString getColumnName(LoggingModelBase::eColumn column);

    /**
     * \brief   Returns the width in pixels the column has when it is first shown.
     **/
    static int getColumnWidth(LoggingModelBase::eColumn column);

    /**
     * \brief   Adds a column of an extension to every log table. The columns are added once,
     *          before the first log window is created, and live until they are cleared.
     * \param   column  The column. Its key must differ from the key of every other column.
     * \return  The id of the column, or LogColumnInvalid if its key is empty or taken.
     **/
    static LoggingModelBase::eColumn addExtensionColumn(IELogColumn& column);

    /**
     * \brief   Removes every column of the extensions. Called after the last log window is closed.
     **/
    static void clearExtensionColumns();

    /**
     * \brief   Returns the extension column of the id, or nullptr if the id is not one.
     **/
    static IELogColumn* getExtensionColumn(LoggingModelBase::eColumn column);

    /**
     * \brief   Returns the number of extension columns.
     **/
    static int extensionColumnCount();

    /**
     * \brief   Returns true if the id is in the range of the extension columns.
     **/
    static inline bool isExtensionColumn(LoggingModelBase::eColumn column);

    /**
     * \brief   Returns the index in the log model of an index of a view, through the filters
     *          between them, or an invalid index if no log model is under the view.
     **/
    static QModelIndex toLogModelIndex(const QModelIndex& index);

    /**
     * \brief   Returns the stored name of the given column.
     * \param   column  The column to name.
     * \return  A short name, empty for an unknown column.
     * \note    This is what a saved setting is keyed by, so it never changes and is never
     *          translated. The header name the reader sees is `getHeaderName`.
     **/
    static QString getColumnKey(LoggingModelBase::eColumn column);

    /**
     * \brief   Returns the column of the given stored name.
     * \param   key     The name written by `getColumnKey`.
     * \return  The column, or LogColumnInvalid when the name is not known.
     **/
    static LoggingModelBase::eColumn getColumnByKey(const QString& key);

    /**
     * \brief   Returns true when the table places the column itself and the reader cannot
     *          move it, hide it or drop it. The rail and the message are such columns.
     **/
    static bool isPinnedColumn(LoggingModelBase::eColumn column);

    /**
     * \brief   Puts a list of columns in a shape the table can take: the rail first, the
     *          message last, every column named once, and nothing unknown.
     * \param   columns The list to shape. An empty list gives the default columns back.
     **/
    static QList<LoggingModelBase::eColumn> shapeColumns(const QList<LoggingModelBase::eColumn>& columns);

    /**
     * \brief   Adds to the shown columns of a saved layout the columns the layout does not
     *          name and that are shown by default, each at its place.
     * \param   shown   The columns the saved layout shows, in their order.
     * \param   named   The keys of every column the saved layout names, shown or hidden.
     **/
    static QList<LoggingModelBase::eColumn> withNewColumns(const QList<LoggingModelBase::eColumn>& shown, const QStringList& named);

    /**
     * \brief   Returns the place a column takes when it is shown, so that every way of
     *          showing it puts it in the same place.
     * \param   active  The columns the table shows now.
     * \param   column  The column being shown.
     * \return  The index to insert at. The column lands after the last shown column that
     *          comes before it in the fixed order, and always before the message.
     **/
    static int placeOfColumn(const QList<LoggingModelBase::eColumn>& active, LoggingModelBase::eColumn column);

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit LoggingModelBase(LoggingModelBase::eLogging logsType, QObject* parent = nullptr);
    virtual ~LoggingModelBase();

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:
    // Header:
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    // Basic functionality. A log row is on the top level, the rows an extension places
    // under it are its children:
    QModelIndex index(int row, int column, const QModelIndex& parent = QModelIndex()) const override;
    QModelIndex parent(const QModelIndex& child) const override;
    QModelIndex sibling(int row, int column, const QModelIndex& index) const override;
    bool hasChildren(const QModelIndex& parent = QModelIndex()) const override;
    Qt::ItemFlags flags(const QModelIndex& index) const override;
    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;

    using QObject::parent;

    // Add/Remove data:
    bool insertRows(int row, int count, const QModelIndex& parent = QModelIndex()) override;
    bool insertColumns(int column, int count, const QModelIndex& parent = QModelIndex()) override;
    bool removeRows(int row, int count, const QModelIndex& parent = QModelIndex()) override;
    bool removeColumns(int column, int count, const QModelIndex& parent = QModelIndex()) override;

    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;

//////////////////////////////////////////////////////////////////////////
// Operations and attributes
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Returns the header name of the specified column.
     * \param   colIndex The zero-based index of the column.
     **/
    QString getHeaderName(int colIndex) const;

    /**
     * \brief   Returns the alignment flags the given column is drawn with. The header and
     *          the cells share them, so a column reads as one block.
     * \param   column  The column to answer for.
     **/
    int getAlignmentData(eColumn column) const;

    /**
     * \brief   Returns the text one column carries for one log entry, whether or not the
     *          table shows that column. A time column answers with its full clock reading.
     * \param   logMessage  The entry to write. An empty string when it is null.
     * \param   column      The column to write it for.
     **/
    QString getCellData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Returns the name of the given scope of the given target.
     * \param   target  The ID of the target the scope belongs to.
     * \param   scopeId The ID of the scope.
     * \return  The scope name, or an empty string when the target never announced it.
     **/
    QString getScopeName(ITEM_ID target, uint32_t scopeId) const;

    /**
     * \brief   Finds the index of the specified column.
     * \param   col The column to find.
     * \return  The index of the column, or -1 if not found.
     **/
    inline int findColumn(LoggingModelBase::eColumn col) const;

    /**
     * \brief   Returns the list of active columns.
     *          The active columns are the ones that are currently visible in the log viewer.
     **/
    inline const QList<LoggingModelBase::eColumn> & getActiveColumns() const;

    /**
     * \brief   Returns maximum number of columns that is possible to set in the log viewer.
     **/
    inline int getMaxColumCount() const;

    /**
     * \brief   Returns true if the model is empty, i.e. contains no log messages.
     **/
    inline bool isEmpty() const;

    /**
     * \brief   Resets the data in the model.
     *          Clears the list of log messages and resets the model.
     **/
    inline void dataReset();

    /**
     * \brief   Converts the column to its index in the active columns list.
     **/
    inline int fromColumnToIndex(LoggingModelBase::eColumn col) const;

    /**
     * \brief   Converts the index to its column in the active columns list.
     *          Returns LogColumnInvalid if index is invalid.
     * \param   logicalIndex  The logical index of the column.
     **/
    inline LoggingModelBase::eColumn fromIndexToColumn(int logicalIndex) const;

    /**
     * \brief   Adds a column at a given position of active columns list.
     *          If -1, adds a column before the "Log messages" column.
     * \param   col     The column to add.
     * \param   pos     The position of column to add.
     *                  If -1, adds column before "Log messages" column.
     **/
    void addColumn(LoggingModelBase::eColumn col, int pos = -1);

    /**
     * \brief   Removes specified column from the active columns list.
     * \param   col     The column to remove.
     **/
    void removeColumn(LoggingModelBase::eColumn col);

    /**
     * \brief   Sets list of active columns. If empty, it resets the default columns
     * \param   columns     The list of active columns to set.
     *                      If empty, resets the columns.
     **/
    void setActiveColumns(const QList< LoggingModelBase::eColumn>& columns);

    /**
     * \brief   Return the file name of the log database to set as a title of the log viewer window.
     **/
    inline QString getLogFileName() const;

    /**
     * \brief   Returns the full path to the log file.
     *          If the log file is not set, returns an empty string.
     **/
    inline QString getLogFilePath() const;

    /**
     * \brief   Marks the logging model as disconnected logging.
     *          It should be called the live logging is disconnected
     *          from the log collector service.
     **/
    inline void markDisconnected();

    /**
     * \brief   Returns the type of logging.
     *          It can be either live, offline or disconnected logging.
     **/
    inline LoggingModelBase::eLogging getLoggingType() const;

    /**
     * \brief   Returns true if logging type is live logging.
     *          It means that the log collector service is connected to the log collector service.
     **/
    inline bool isLiveLogging() const;

    /**
     * \brief   Returns true if logging type is offline logging.
     *          It means that the log database is opened and ready to read.
     **/
    inline bool isOfflineLogging() const;

    /**
     * \brief   Returns true if logging type is disconnected logging.
     *          It means that the log collector service was connected, but now it is disconnected.
     *          The model is still connected to the log database and can read logs from it.
     **/
    inline bool isDisconnectedLogging() const;

    /**
     * \brief   Returns the list of root nodes of scopes.
     **/
    inline LoggingModelBase::RootList& getRootList();
    inline const LoggingModelBase::RootList& getRootList() const;

    /**
     * \brief   Returns the number of root nodes in the list.
     **/
    inline int rootCount() const;

    /**
     * \brief   Returns the index of the currently selected scope node.
     **/
    inline const QModelIndex& getSelectedScope() const;

    /**
     * \brief   Sets the index of the currently selected scope node.
     * \param   idxScope   The index of the selected scope node to set.
     **/
    inline void setSelectedScope(const QModelIndex& idxScope);

    /**
     * \brief   Returns the index of the currently selected log message.
     **/
    inline const QModelIndex& getSelectedLog() const;

    /**
     * \brief   Sets the index of the currently selected log message.
     * \param   idxLog     The index of the selected log message to set.
     **/
    inline void setSelectedLog(const QModelIndex& idxLog);

    /**
     * \brief   Selects the bottom log message in the model.
     **/
    inline void selectBottom();

    /**
     * \brief   Selects the top log message in the model.
     **/
    inline void selectTop();

    /**
     * \brief   Returns the logging message structure of specified row.
     **/
    inline const areg::LogEntry* getLogData(int row) const;

    /**
     * \brief   Returns the database id of the row, the `logs.id` of the log file.
     *          Returns 0 if the row does not exist or has no id in the file.
     * \param   row     The row of the model.
     **/
    inline uint32_t getRowId(int row) const;

    /**
     * \brief   Returns the row of the log with the given database id, or -1 if the model does
     *          not hold that log.
     **/
    int findRowOfId(uint32_t rowId) const;

    /**
     * \brief   Returns true if the entry is a problem row, meaning warning priority or worse.
     *          The scrollbar marks and the step to the next problem read the same answer here.
     * \param   entry   The entry to weigh, may be nullptr.
     **/
    static inline bool isProblemEntry(const areg::LogEntry* entry);

    /**
     * \brief   Return the logging message entry of specified row and column.
     **/
    inline QString getLogEntry(int row, int col) const;

    /**
     * \brief   Sets the scope logs filter object can be nullptr if the scope logs are not filtered.
     **/
    inline void setScopeFiler(ScopeLogViewerFilter* filter);
    
    inline areg::logger::LogSqliteDatabase& getDatabase();

    /**
     * \brief   Returns the markers of the log row with the given database id, in the order
     *          they were set, or nullptr if the row has none.
     **/
    const std::vector<LogMarker>* getMarkers(uint32_t rowId) const;

    /**
     * \brief   Returns the text that describes the markers of a log row: per marker its type,
     *          author, time and note. Empty if the row has no marker.
     **/
    QString getMarkersText(uint32_t rowId) const;

    /**
     * \brief   Returns the name of a marker level: Bookmark, Info, Warning or Error.
     **/
    static QString getMarkerName(areg::LogPriority level);

    /**
     * \brief   Returns the most severe of the given markers: Error, then Warning, Info and Bookmark.
     **/
    static areg::LogPriority getMarkerLevel(const std::vector<LogMarker>& markers);

/************************************************************************
 * Child rows of a log row
 ************************************************************************/

    /**
     * \brief   Adds rows an extension places under log rows. The model does not own them, and
     *          they must be removed before they are destroyed. Adding them twice does nothing.
     **/
    void addChildRows(IELogChildRows& rows);

    /**
     * \brief   Removes rows added by addChildRows().
     **/
    void removeChildRows(IELogChildRows& rows);

    /**
     * \brief   Asks the extensions again for the rows under a log row and tells the views
     *          what changed.
     * \param   rowId   The database id of the log row, or 0 for every log row.
     **/
    void refreshChildRows(uint32_t rowId = 0u);

    /**
     * \brief   Returns the database ids of the log rows that have child rows.
     **/
    QList<uint32_t> getChildParents() const;

    /**
     * \brief   Returns the number of log rows that have child rows.
     **/
    inline int getChildParentCount() const;

    /**
     * \brief   Returns the row of the log row with the database id, if it has child rows,
     *          or -1. Faster than findRowOfId() for those rows.
     **/
    int findChildParentRow(uint32_t rowId) const;

    /**
     * \brief   Returns true if the index is a child row of a log row.
     **/
    static inline bool isChildRow(const QModelIndex& index);
    inline const areg::logger::LogSqliteDatabase& getDatabase() const;

/************************************************************************
 * Signals
 ************************************************************************/
public:

    /**
     * \brief   Keeps the given scopes of one target out of the view, or lets them back in.
     *          A refusal acts from the given moment on, so the rows already collected stay.
     *          Pass zero to cover the whole session, which is what an archive does.
     * \param   target      The ID of the target the scopes belong to.
     * \param   scopeIds    The scopes to refuse or to let back in.
     * \param   refuse      True to keep them out, false to let them back in.
     * \param   since       The moment the change acts from, or zero for the whole session.
     **/
    void setScopesRefused(ITEM_ID target, const QSet<uint32_t>& scopeIds, bool refuse, TIME64 since);

    /**
     * \brief   Returns true if the entry falls in a stretch of time its scope is refused.
     * \param   entry   The log entry to check. A null entry is never refused.
     **/
    bool isEntryRefused(const areg::LogEntry* entry) const;

    /**
     * \brief   Returns true if any scope is currently kept out of the view.
     **/
    bool hasRefusedScopes(void) const;

    /**
     * \brief   Returns the scopes that are refused now, by the process they belong to.
     **/
    QHash<ITEM_ID, QSet<uint32_t>> refusedScopes(void) const;

    /**
     * \brief   Lets every refused scope back in.
     **/
    void clearRefusedScopes(void);

    /**
     * \brief   Asks the panel that owns the scope tree to show every scope again. A log window
     *          cannot reach the tree, and the tree is the only place that can put its
     *          checkboxes back, so the request travels through the model both surfaces share.
     **/
    void requestShowAllScopes(void);

signals:

    /**
     * \brief   Signal emitted when the set of refused scopes changed, so that the views
     *          filtering on it can run their predicate again.
     **/
    void signalRefusedScopesChanged(void);

    /**
     * \brief   Signal emitted when a log window asks for every scope to be shown again.
     *          The panel that owns the scope tree answers it.
     **/
    void signalShowAllScopesRequested(void);

    /**
     * \brief   Signal emitted when the model opened a log file without a reset of its rows,
     *          as a live window does when its session creates the file.
     **/
    void signalLogFileOpened(void);

    /**
     * \brief   Signal emitted when connected to the logging service.
     *          This signal is emitted during live mode.
     *          Ignore in case of offline or disconnected modes.
     **/
    void signalLogServiceConnected();

    /**
     * \brief   Signal emitted when disconnected from the logging service.
     *          This signal is emitted during live mode.
     *          Ignore in case of offline or disconnected modes.
     **/
    void signalLogServiceDisconnected();

    /**
     * \brief   Signal emitted when one or more instances are available.
     *          This can be either instances connected to the log collector service in live mode
     *          of instances read from the log database in offline mode.
     *          In case of disconnected mode this signal is not triggered.
     * \param   instances   The list of instances available.
     **/
    void signalInstanceAvailable(const std::vector< areg::ConnectedInstance>& instances);

    /**
     * \brief   Signal emitted when one or more instances are disconnected.
     *          This can be instances disconnected from the log collector service in live mode.
     *          In case of offline or disconnected modes this signal is not triggered.
     * \param   instIds     The list of IDs of disconnected instances.
     **/
    void signalInstanceUnavailable(const std::vector<ITEM_ID>& instIds);

    /**
     * \brief   Signal emitted when scopes of the specified instance are available.
     *          This can be either scopes received in the live mode 
     *          or scopes read from the log database in offline mode.
     *          In case of disconnected mode this signal is not triggered.
     * \param   instId      The ID of an instance, which scopes are available.
     * \param   scopes      The list of scopes available for the specified instance.
     **/
    void signalScopesAvailable(ITEM_ID instId, const std::vector<areg::ScopeEntry>& scopes);

    /**
     * \brief   Signal emitted when scopes of the specified instance are updated.
     *          This can be scopes received in the live mode.
     *          In case of offline or disconnected modes this signal is not triggered.
     * \param   instId      The ID of an instance, which scopes are updated.
     * \param   scopes      The list of scopes available for the specified instance.
     **/
    void signalScopesUpdated(ITEM_ID instId, const std::vector<areg::ScopeEntry>& scopes);

//////////////////////////////////////////////////////////////////////////
// LoggingModelBase overrides
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Resets the model to refresh the view.
     **/
    virtual void refresh();
    
    /**
     * \brief   Setup logging model.
     **/    
    virtual void setupModel();
    
    /**
     * \brief   Release logging model.
     **/    
    virtual void releaseModel();

    /**
     * \brief   Opens logging database file.
     * \param   dbPath      The path to the database.
     * \param   readOnly    If true, the database is opened in read-only mode.
     **/
    virtual void openDatabase(const QString& dbPath, bool readOnly);

    /**
     * \brief   Returns the path to the log data database.
     **/
    virtual QString getDatabasePath() const;

    /**
     * \brief   Closes the currently opened database.
     **/
    virtual void closeDatabase();

    /**
     * \brief   Returns true if the model is operable, i.e. it can perform operations like querying log messages.
     **/
    virtual bool isOperable() const;

    /**
     * \brief   Call to query and get list of names of connected instances from log database.
     * \param   names   On output, contains the list of names of connected instances.
     **/
    virtual void getLogInstanceNames(std::vector<areg::String>& names);

    /**
     * \brief   Call to query and get list of IDs of connected instances from log database
     * \param   ids     On output, contains the list of IDs of connected instances.
     **/
    virtual void getLogInstanceIds(std::vector<ITEM_ID>& ids);

    /**
     * \brief   Call to get the processes a log can be filtered by: the known instances and every
     *          process that has a loaded log, also when it is not connected any more.
     * \param   names   On output, contains the names, one for each ID, sorted by ID.
     * \param   ids     On output, contains the IDs, each of them once.
     **/
    virtual void getLogInstances(std::vector<areg::String>&names, std::vector<std::any>& ids);

    /**
     * \brief   Call to query and get list of names of threads of the connected instances from log database.
     * \param   names   On output, contains the list of all thread names that sent messages.
     **/
    virtual void getLogThreadNames(std::vector<areg::String>& names);

    /**
     * \brief   Call to query and get list of IDs of threads of the connected instances from log database.
     * \param   ids     On output, contains the list of all thread IDs that sent messages.
     **/
    virtual void getLogThreads(std::vector<ITEM_ID>& ids);

    /**
     * \brief   Call to get the threads that have a loaded log. Entries of the two lists at the same
     *          position belong to the same thread.
     * \param   names       On output, contains the thread names.
     * \param   ids         On output, contains the thread IDs.
     * \param   sortByName  If true, the lists are sorted by name. Otherwise, they are sorted by ID.
     **/
    virtual void getLogThreadValues(std::vector<areg::String>& names, std::vector<std::any>& ids, bool sortByName);

    /**
     * \brief   Call to get the list of log priorities.
     * \param   names   On output, contains the names of all priorities.
     **/
    virtual void getPriorityNames(std::vector<areg::String>& names);

    /**
     * \brief   Call to get the list of log priority values.
     * \param   values  On output, contains the values of all priorities.
     **/
    virtual void getPriorityValues(std::vector<areg::String>& names, std::vector<std::any>& values);

    /**
     * \brief   Call to query and get information of connected instances from log database.
     *          This query will receive list of all registered instances.
     **/
    virtual const std::vector<areg::ConnectedInstance> & getLogInstances();

    /**
     * \brief   Reads from the open log file when each process connected and disconnected.
     *          A process that is still connected in a live log has no time of the disconnect.
     * \return  One entry for each process, or an empty list if no file is open.
     **/
    std::vector<LoggingModelBase::sConnection> readConnections();

    /**
     * \brief   Call to query and get information of log scopes of specified instance from log database.
     *          This query will receive list of all registered scopes.
     * \param   instId  The ID of the instance.
     **/
    virtual const std::vector<areg::ScopeEntry>& getLogInstScopes(ITEM_ID instId);

    /**
     * \brief   Call to get all log messages from log database.
     **/
    virtual const std::vector<areg::SharedBuffer>& getLogMessages();

    /**
     * \brief   Call to get log messages of the specified instance from log database.
     *          If `instId` is `areg::COOKIE_ANY` it receives the list of all instances
     *          similar to the call to `getLogMessages()`.
     * \param   messages    On output, contains the list of log messages of the specified instance.
     * \param   instId  The ID of the instance to get log messages.
     *                  If `areg::COOKIE_ANY` it receives log messages of all instances.
     **/
    virtual void getLogInstMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId = areg::COOKIE_ANY);

    /**
     * \brief   Call to get log messages of the specified scope from log database.
     *          If `scopeId` is `0` it receives the list of all scopes
     *          similar to the call to `getLogMessages()`.
     * \param   messages    On output, contains the list of log messages of the specified scope.
     * \param   scopeId     The ID of the scope to get log messages.
     *                      If `0` it receives log messages of all scopes.
     **/
    virtual void getLogScopeMessages(std::vector<areg::SharedBuffer>& messages, uint32_t scopeId = 0);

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
    virtual void getLogMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId, uint32_t scopeId);

    /**
     * \brief   Find the instance with the given ID and returns valid index if found.
     *          Otherwise returns NECommon::INVALID_INDEX (-1).
     * \param   instId  The ID of the instance to find.
     **/
    virtual int findInstanceEntry(ITEM_ID instId);

    /**
     * \brief   Returns the instance entry with the given ID.
     *          If not found, returns instance object with empty and invalid data.
     * \param   instId  The ID of the instance to get.
     **/
    virtual const areg::ConnectedInstance& getInstanceEntry(ITEM_ID instId);

    /**
     * \brief   Adds an instance entry to the model.
     *          If `unique` is true, it checks if the instance already exists and does not add it again.
     * \param   instance   The instance to add.
     * \param   unique     If true, adds the instance only if it is not already present.
     * \return  True if the instance was added successfully, false otherwise.
     **/
    virtual bool addInstanceEntry(const areg::ConnectedInstance& instance, bool unique);

    /**
     * \brief   Removes the instance entry with the given ID from the model.
     * \param   instId  The ID of the instance to remove.
     * \return  Returns NECommon::INVALID_INDEX if not found, otherwise returns index of removed instance.
     **/
    virtual int removeInstanceEntry(ITEM_ID instId);

    /**
     * \brief   Adds list of instances to the list. Triggered, when instances are connected.
     * \param   instances   The list of connected instances.
     * \param   unique      Flag, indicating whether each instance should be unique in the list.
     * \return  Returns number of instances added to the list.
     **/
    virtual int addInstances(const std::vector<areg::ConnectedInstance>& instances, bool unique);

    /**
     * \brief   Removes list of instances from the list. Triggered, when instances are disconnected.
     * \param   instances   The list of disconnected instances.
     * \return  Returns number of instances removed from the list.
     **/
    virtual int removeInstances(const std::vector<areg::ConnectedInstance>& instances);

    /**
     * \brief   Transfers the data from given model. Copies the list of connected instances, scopes and logs.
     * \param   logModel    The source of data to copy. On output the list of existing data may be empty.
     **/
    virtual void dataTransfer(LoggingModelBase& logModel);

    /**
     * \brief   Reads logs from the database asynchronously in a separate thread.
     * \param   maxEntries  The maximum number of log entries to read in one loop.
     *                      If -1, reads all available entries.
     **/
    virtual void readLogsAsynchronous(int maxEntries = -1);

    /**
     * \brief   Returns true if the model reads the rows that the scope filters pass, and false if it
     *          reads every row. By default, it reads every row.
     **/
    virtual bool readsFilteredLogs() const;

    /**
     * \brief   Slides the loaded window to a new position in the dataset. A move shorter than the
     *          window reads only the rows that enter it, by keyset from the first or the last row.
     *          A longer move reads the window at the row number once.
     * \param   newStartRow     The index of the first row in the new window.
     **/
    void slideWindow(uint32_t newStartRow);

    /**
     * \brief   Returns the index of the first row of the loaded window in the dataset.
     **/
    inline uint32_t getWindowStart() const;

    /**
     * \brief   Returns the number of rows the dataset holds for the current query.
     **/
    inline uint32_t getTotalLogCount() const;
    /**
     * \brief   Applies the filters to the log query.
     * \param   instId  The ID of the instance to apply filters. Applies filters for all instances if `areg::TARGET_ALL`.
     * \param   filter  The list of scope filters to apply.
     * \return  True if filters are applied successfully, false otherwise.
     **/

    virtual bool applyFilters(uint32_t instId, const areg::ArrayList<areg::logger::LogSqliteDatabase::ScopeFilter>& filter);

    /**
     * \brief   Resets the filters for the specified instance.
     *          If `instId` is `areg::TARGET_ALL`, resets filters for all instances.
     * \param   instId  The ID of the instance to reset filters. If `areg::TARGET_ALL`, resets for all instances.
     * \return  True if filters are reset successfully, false otherwise.
     **/
    virtual bool resetFilters(uint32_t instId = areg::TARGET_ALL);

    /**
     * \brief   Disables the filters for the specified instance.
     *          If `instId` is `areg::TARGET_ALL`, disables filters for all instances.
     * \param   instId  The ID of the instance to disable filters. If `areg::TARGET_ALL`, disables for all instances.
     * \return  True if filters are disabled successfully, false otherwise.
     **/
    virtual bool disableFilters(uint32_t instId = areg::TARGET_ALL);

//////////////////////////////////////////////////////////////////////////
// Helper methods
//////////////////////////////////////////////////////////////////////////
protected:

    /**
     * \brief   Appends a batch of log entries read from the database to the model.
     *          Runs in the thread that owns the model. The reading thread hands its
     *          batches over by a queued call, it does not touch the model itself.
     * \param   logs        The entries to append. The list is emptied on output.
     * \param   rowIds      The database ids of the entries, one per entry, in the same order.
     * \param   generation  The read session the batch belongs to.
     *                      Batches of an already replaced session are dropped.
     **/
    void appendLogBatch(std::vector<areg::SharedBuffer>&& logs, std::vector<uint32_t>&& rowIds, uint32_t generation);

    /**
     * \brief   Appends one received log entry at the bottom of the model.
     * \param   log     The log entry.
     * \param   rowId   The database id of the entry, 0 if it has none.
     **/
    void appendLogEntry(const areg::SharedBuffer& log, uint32_t rowId);

    /**
     * \brief   Drops the given number of oldest entries from the top of the model.
     * \param   count   The number of entries to drop. Limited by the number of entries.
     **/
    void evictOldest(uint32_t count);

    /**
     * \brief   What one read of rows from the database did to the model.
     **/
    struct sWindowRead
    {
        int     read    { 0 };  //!< The rows the database gave.
        int     added   { 0 };  //!< The rows put into the model.
        int     floored { 0 };  //!< The rows left out for an id at or below the floor.
        int     cut     { 0 };  //!< The rows dropped at the far end to stay within the capacity.
    };

    /**
     * \brief   Reads rows of the database next to the loaded rows, by keyset from the first or the
     *          last loaded row, and adds the ones that are not loaded yet. Then drops rows at the
     *          other end until the model holds at most the capacity.
     * \param   before      If true, reads the rows before the first loaded row, else the rows after the last.
     * \param   count       The greatest number of rows to read.
     * \param   capacity    The greatest number of rows the model holds afterwards.
     * \param   floorId     Rows with an id at or below it are left out. 0 leaves out none.
     **/
    sWindowRead readRowsNextTo(bool before, uint32_t count, uint32_t capacity, uint32_t floorId);

    /**
     * \brief   Replaces the loaded rows with the rows of the database after or before a keyset place.
     * \param   place       The place to read from. A zeroed place starts at the first or the last row.
     * \param   backward    If true, reads the rows before the place, else the rows after it.
     * \param   count       The greatest number of rows to read.
     * \param   floorId     Rows with an id at or below it are left out. 0 leaves out none.
     **/
    sWindowRead readRowsFrom(const areg::logger::LogSqliteDatabase::LogPosition& place, bool backward, uint32_t count, uint32_t floorId);

    /**
     * \brief   Returns the number of rows the current query reads from the database.
     **/
    uint32_t countDatabaseLogs();

    /**
     * \brief   Prepares the statement to read one window of rows by keyset.
     * \param   place       The row to continue from. A zeroed place starts at the first or the last row.
     * \param   limit       The greatest number of rows to read.
     * \param   backward    If true, reads the rows before the place, newest first.
     * \return  True if the statement is ready to be read.
     **/
    bool setupWindowStatement(const areg::logger::LogSqliteDatabase::LogPosition& place, int32_t limit, bool backward);

    /**
     * \brief   Prepares the statement to read one window of rows starting at a row number.
     * \param   offset  The number of the first row of the window.
     * \param   limit   The greatest number of rows to read.
     * \return  True if the statement is ready to be read.
     **/
    bool setupWindowStatementAt(uint32_t offset, int32_t limit);

    /**
     * \brief   Closes the database connection. The statement is released first, so the connection
     *          closes at once.
     **/
    inline void _disconnectDatabase();

    /**
     * \brief   Closes currently opened log database file without triggering signal.
     **/
    inline void _closeDatabase();

    /**
     * \brief   Reads the markers of the open log file, unless an extension shows them itself.
     *          Runs before the reading thread starts, as the database is not shared then.
     **/
    void readMarkers();

    /**
     * \brief   Quits the worker thread, which reads log messages from database.
     **/
    inline void _quitThread();

    /**
     * \brief   Helper to get display data for a log message and column.
     **/
    QString getDisplayData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Returns the time of a row in the shape chosen in the options. The row is
     *          needed because the elapsed and the delta shapes count from another row.
     * \param   row         The row of the model.
     * \param   logMessage  The entry that row holds.
     * \param   column      The time column to write, created or received.
     **/
    QString getTimeDisplay(int row, const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Returns true when the row opens a calendar day that the row above did not.
     *          The first row of the model opens no day, it has nothing above it.
     * \param   row The row of the model.
     **/
    bool isDayChange(int row) const;

    /**
     * \brief   Returns the tooltip of the given cell. The message column reports the
     *          full text, and how much of it was cut when the entry did not hold it all.
     **/
    QString getTooltipData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Helper to get background color data for a log message and column.
     **/
    QBrush getBackgroundData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Helper to get foreground color data for a log message and column.
     **/
    QColor getForegroundData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Helper to get decoration (icon) data for a log message and column.
     **/
    QIcon getDecorationData(const areg::LogEntry* logMessage, eColumn column) const;

    /**
     * \brief   Call to clean logs and set the number of actual initialized logs objects to 0. 
     **/
    inline void cleanLogs();

/************************************************************************/
// areg::ThreadConsumer interface overrides
/************************************************************************/
protected:

    /**
     * \brief   This callback function is called from Thread object, when it is 
     *          running and fully operable. If thread needs run in loop, the loop 
     *          should be implemented here. When consumer exits this function, 
     *          the thread will complete work. To restart thread running, 
     *          createThread() method should be called again.
     **/
    void on_run() override;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:

    //!< Cleans the nodes of root list and deletes them.
    inline void _cleanNodes();

    inline LoggingModelBase& self();

    //!< Returns the number of rows a window or a read step holds.
    inline int32_t _windowSize() const;

    //!< Replaces the loaded rows with the window that starts at the row number.
    void _readWindowAt(uint32_t startRow, int32_t windowSize);

    //!< Moves the loaded window down by the number of rows, reading the rows after the last one.
    void _moveWindowForward(uint32_t count);

    //!< Moves the loaded window up by the number of rows, reading the rows before the first one.
    void _moveWindowBack(uint32_t count);

    //!< Returns the keyset place of the loaded row.
    inline areg::logger::LogSqliteDatabase::LogPosition _rowPlace(int row) const;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
protected:
    areg::logger::LogSqliteDatabase       mDatabase;      //!< The SQLite database object to read log data.
    areg::logger::SqliteStatement         mStatement;     //!< The SQLite statement to query log data.
    eLogging                mLoggingType;   //!< The type of logging, either live or offline.
    ListColumns             mActiveColumns; //!< The list of active columns.
    RootList                mRootList;      //!< The list of root nodes
    ListLogs                mLogs;          //!< The list of log messages.
    ListRowIds              mRowIds;        //!< The database id of each log message, in the order of mLogs.
    ListInstances           mInstances;     //!< The list of connected instances.
    QModelIndex             mSelectedScope; //!< The selected node of the tree;
    QModelIndex             mSelectedLog;   //!< The selected entry of the log;
    MapScopes               mScopes;        //!< The map of scopes, where key is instance ID and value is the list of scopes.
    int                     mLogChunk;      //!< The number of entries to read from the database in one step.
    uint32_t                mLogCount;      //!< The number of log entries held by the model.
    uint32_t                mTotalLogCount; //!< Total number of rows the database holds for the current query.
    uint32_t                mWindowStart;   //!< First row index of the loaded window.
    uint32_t                mLoadGeneration;//!< Identifies the running read session, so that batches of an abandoned read are dropped.
    areg::Thread            mReadThread;    //!< The thread to run the model operations.
    areg::Mutex             mQuitThread;    //!< The event to notify when data is ready.
    ScopeLogViewerFilter*   mScopeFilter;   //<!< The filter for scope logs, can be nullptr.
    MapRefused              mRefused;       //!< The stretches of time each scope is kept out of the view.
    MapMarkers              mMarkers;       //!< The markers of the open log file, by row id.
    QList<IELogChildRows*>  mChildRows;     //!< The extensions that place rows under log rows.
    QHash<uint32_t, int>    mChildCounts;   //!< The number of child rows, by the database id of the log row.
    mutable QHash<uint32_t, int> mParentRows;   //!< The row of each log row with child rows, by its database id.
    mutable bool            mParentRowsValid;   //!< False after the rows moved, until mParentRows is built again.

//////////////////////////////////////////////////////////////////////////
// Child rows, hidden members
//////////////////////////////////////////////////////////////////////////
private:
    //!< Returns the row of a log row that has child rows, or -1.
    int _parentRowOf(uint32_t rowId) const;

    //!< Sets the number of child rows of a log row and tells the views.
    void _setChildCount(uint32_t rowId, int count);

    //!< Returns the data of a child row.
    QVariant _childData(const QModelIndex& index, int role) const;

    //!< Returns the most severe marker priority among the child rows of a log row, or -1.
    int _childMarkerLevel(uint32_t rowId) const;

    //!< Returns the lines the child rows of a log row add to the tooltip of its rail.
    QString _childRowsText(uint32_t rowId) const;
};

//////////////////////////////////////////////////////////////////////////
// LoggingModelBase class inline methods.
//////////////////////////////////////////////////////////////////////////

inline bool LoggingModelBase::isChildRow(const QModelIndex& index)
{
    return index.isValid() && (index.internalId() != 0u);
}

inline int LoggingModelBase::findColumn(LoggingModelBase::eColumn col) const
{
    return static_cast<int>(mActiveColumns.indexOf(col));
}

inline const QList<LoggingModelBase::eColumn>& LoggingModelBase::getActiveColumns() const
{
    return mActiveColumns;
}

inline bool LoggingModelBase::isExtensionColumn(LoggingModelBase::eColumn column)
{
    return (static_cast<int>(column) >= static_cast<int>(eColumn::LogColumnExtensionFirst));
}

inline int LoggingModelBase::getMaxColumCount() const
{
    return static_cast<int>(eColumn::LogColumnCount);
}

inline bool LoggingModelBase::isEmpty() const
{
    return mLogs.empty();
}

inline void LoggingModelBase::dataReset()
{
    beginResetModel();
    cleanLogs();
    endResetModel();
}

inline int LoggingModelBase::fromColumnToIndex(LoggingModelBase::eColumn col) const
{
    return mActiveColumns.indexOf(col);
}

inline LoggingModelBase::eColumn LoggingModelBase::fromIndexToColumn(int logicalIndex) const
{
    return ((logicalIndex >= 0) && (logicalIndex < static_cast<int>(mActiveColumns.size())) ? mActiveColumns[logicalIndex] : LoggingModelBase::eColumn::LogColumnInvalid);
}

inline QString LoggingModelBase::getLogFileName() const
{
    areg::String dbPath = mDatabase.database_path();
    return QString(!dbPath.is_empty() ? areg::File::name_with_extension(dbPath).as_string() : "");
}

inline QString LoggingModelBase::getLogFilePath() const
{
    return QString::fromStdString(mDatabase.database_path().data());
}

inline void LoggingModelBase::markDisconnected()
{
    mLoggingType = LoggingModelBase::eLogging::LoggingDisconneced;
}

inline LoggingModelBase::eLogging LoggingModelBase::getLoggingType() const
{
    return mLoggingType;
}

inline bool LoggingModelBase::isLiveLogging() const
{
    return (mLoggingType == eLogging::LoggingLive);
}

inline bool LoggingModelBase::isOfflineLogging() const
{
    return (mLoggingType == eLogging::LoggingOffline);
}

inline bool LoggingModelBase::isDisconnectedLogging() const
{
    return (mLoggingType == eLogging::LoggingDisconneced);
}

inline LoggingModelBase::RootList& LoggingModelBase::getRootList()
{
    return mRootList;
}

inline const LoggingModelBase::RootList& LoggingModelBase::getRootList() const
{
    return mRootList;
}

inline int LoggingModelBase::rootCount() const
{
    return static_cast<int>(mRootList.size());
}

inline const QModelIndex& LoggingModelBase::getSelectedScope() const
{
    return  mSelectedScope;
}

inline void LoggingModelBase::setSelectedScope(const QModelIndex& idxScope)
{
    mSelectedScope = idxScope;
}

inline const QModelIndex& LoggingModelBase::getSelectedLog() const
{
    return mSelectedLog;
}

inline void LoggingModelBase::setSelectedLog(const QModelIndex& idxLog)
{
    mSelectedLog = idxLog;
}

inline void LoggingModelBase::selectBottom()
{
    int rows = rowCount();
    mSelectedLog = rows > 0 ? index(rows - 1, 0) : QModelIndex();
}

inline void LoggingModelBase::selectTop()
{
    int rows = rowCount();
    mSelectedLog = rows > 0 ? index(0, 0) : QModelIndex();
}

inline const areg::LogEntry* LoggingModelBase::getLogData(int row) const
{
    return ((row >= 0) && (row < static_cast<int>(mLogs.size())) ? reinterpret_cast<const areg::LogEntry*>(mLogs[row].buffer()) : nullptr);
}

inline int LoggingModelBase::getChildParentCount() const
{
    return static_cast<int>(mChildCounts.size());
}

inline uint32_t LoggingModelBase::getRowId(int row) const
{
    return ((row >= 0) && (row < static_cast<int>(mRowIds.size())) ? mRowIds[static_cast<size_t>(row)] : 0u);
}

inline uint32_t LoggingModelBase::getWindowStart() const
{
    return mWindowStart;
}

inline uint32_t LoggingModelBase::getTotalLogCount() const
{
    return mTotalLogCount;
}

inline bool LoggingModelBase::isProblemEntry(const areg::LogEntry* entry)
{
    constexpr uint16_t problems{ static_cast<uint16_t>(areg::LogPriority::PrioWarning)
                               | static_cast<uint16_t>(areg::LogPriority::PrioError)
                               | static_cast<uint16_t>(areg::LogPriority::PrioFatal) };

    return (entry != nullptr) && ((static_cast<uint16_t>(entry->logMessagePrio) & problems) != 0);
}

inline QString LoggingModelBase::getLogEntry(int row, int col) const
{
    return ((row >= 0) && (row < static_cast<int>(mLogs.size())) ? getDisplayData(reinterpret_cast<const areg::LogEntry*>(mLogs[row].buffer()), static_cast<eColumn>(col)) : QString());
}

inline void LoggingModelBase::setScopeFiler(ScopeLogViewerFilter* filter)
{
    mScopeFilter = filter;
}

inline void LoggingModelBase::_closeDatabase()
{
    _quitThread();
    _disconnectDatabase();
    mMarkers.clear();
    dataReset();
}

inline void LoggingModelBase::_disconnectDatabase()
{
    mStatement.finalize();
    mDatabase.disconnect();
}

inline void LoggingModelBase::_quitThread()
{
    if (mReadThread.is_valid())
    {
        mQuitThread.lock(areg::WAIT_INFINITE);
        mReadThread.shutdown(areg::WAIT_INFINITE);
        mQuitThread.unlock();
    }
}

inline void LoggingModelBase::cleanLogs()
{
    // Stepping the generation makes the batches of a read that is being abandoned obsolete.
    ++ mLoadGeneration;
    mLogCount       = 0;
    mTotalLogCount  = 0;
    mWindowStart    = 0;
    mLogs.clear();
    mRowIds.clear();
}

inline areg::logger::LogSqliteDatabase& LoggingModelBase::getDatabase()
{
    return mDatabase;
}

inline const areg::logger::LogSqliteDatabase& LoggingModelBase::getDatabase() const
{
    return mDatabase;
}

inline LoggingModelBase& LoggingModelBase::self()
{
    return (*this);
}

inline int32_t LoggingModelBase::_windowSize() const
{
    return (mLogChunk > 0 ? mLogChunk : LoggingModelBase::READ_CHUNK_SIZE);
}

inline areg::logger::LogSqliteDatabase::LogPosition LoggingModelBase::_rowPlace(int row) const
{
    const areg::LogEntry* entry{ getLogData(row) };
    return areg::logger::LogSqliteDatabase::LogPosition{ entry != nullptr ? entry->logTimestamp : 0, getRowId(row) };
}

#endif // LUSAN_MODEL_LOG_LOGGINGMODELBASE_HPP
