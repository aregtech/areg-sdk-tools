#ifndef LUSAN_MODEL_LOG_LOGGINGSCOPESMODELBASE_HPP
#define LUSAN_MODEL_LOG_LOGGINGSCOPESMODELBASE_HPP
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
 *  \file        lusan/model/log/LoggingScopesModelBase.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Base class for log scopes models.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QAbstractItemModel>
#include <QHash>
#include <QList>
#include <QMap>
#include <QSet>
#include <QStringList>

#include "lusan/data/log/ScopeNodes.hpp"

#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/areg_log.h"

/************************************************************************
 * Dependencies
 ************************************************************************/
class TableModelBase;
class LoggingModelBase;
class ScopeNodeBase;
class QTimer;

/**
 * \brief   Base class for log scope models (live and offline).
 *          Provides common functionality for scope tree navigation.
 **/
class LoggingScopesModelBase : public QAbstractItemModel
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constants
//////////////////////////////////////////////////////////////////////////
public:
    //!< The leading column, which carries the show and hide box of the scope.
    static constexpr int    ColumnShow  { 0 };

    //!< The column of the scope name and its charger. The tree lives in this column.
    static constexpr int    ColumnName  { 1 };

    //!< The number of columns the scope tree has.
    static constexpr int    ColumnCount { 2 };

    //!< The role that carries the scope node behind an index.
    static constexpr int    RoleNode        { Qt::ItemDataRole::UserRole };

    //!< The role that carries what the target knows about the priorities of a process.
    static constexpr int    RoleTargetState { Qt::ItemDataRole::UserRole + 1 };

    //!< The role that carries how strongly the target mark is drawn, from 1.0 down to 0.0.
    static constexpr int    RoleTargetFade  { Qt::ItemDataRole::UserRole + 2 };

    //!< The role that carries the way a process produces and sends its logs, as areg::LogSourceState.
    static constexpr int    RoleSourceState { Qt::ItemDataRole::UserRole + 3 };

    //!< The role that carries whether a request to change the source state waits for its answer.
    static constexpr int    RoleSourceWait  { Qt::ItemDataRole::UserRole + 4 };

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Initializes the scope model object.
     * @param   parent  The pointer to the parent object.
     */
    explicit LoggingScopesModelBase(QObject* parent = nullptr);

    virtual ~LoggingScopesModelBase();

//////////////////////////////////////////////////////////////////////////
// Common operations
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Checks if the given index belongs to this model and addresses an existing cell.
     * \param   index   The index to check.
     * \return  True if the index is valid, false otherwise.
     * \note    It accepts every column of the model. A caller that serves one column has to
     *          test the column itself.
     **/
    inline bool isValidIndex(const QModelIndex& index) const;

    /**
     * \brief   Returns root index.
     **/
    inline const QModelIndex& getRootIndex() const;

    /**
     * \brief   Returns the logging model associated with this scopes model. Returns `nullptr` if not set.
     **/
    inline LoggingModelBase* getLoggingModel() const;

    /**
     * \brief   Call to set the index of the expanded scope node.
     * \param   idxNode     The index of the expanded scope node.
     **/
    void nodeExpanded(const QModelIndex& idxNode);

    /**
     * \brief   Call to set the index of the collapsed scope node.
     * \param   idxNode     The index of the collapsed scope node.
     **/
    void nodeCollapsed(const QModelIndex& idxNode);

    /**
     * \brief   Call to set the index of the selected scope node.
     * \param   idxNode     The index of the selected scope node.
     */
    void nodeSelected(const QModelIndex& idxNode);
    
    /**
     * \brief   Sets the node and all child nodes tree in the expanded state.
     * \param   idxNode     The index of the expanded scope node.
     **/
    void nodeTreeExpanded(const QModelIndex& idxNode);
    
    /**
     * \brief   Sets the node and all child nodes tree in the collapsed state.
     * \param   idxNode     The index of the collapsed scope node.
     **/
    void nodeTreeCollapsed(const QModelIndex& idxNode);
    
/************************************************************************
 * Signals
 ************************************************************************/
signals:

    /**
     * \brief   Signal emitted when the root of the model is updated.
     * \param   root    The index of the root that is updated.
     **/
    void signalRootUpdated(const QModelIndex& root);

    /**
     * \brief   Signal emitted when the scopes of an instance are inserted.
     * \param   parent  The index of the parent instance item where scopes are inserted.
     **/
    void signalScopesInserted(const QModelIndex& parent);

    /**
     * \brief   Signal emitted when the scopes of an instance are updated.
     * \param   parent  The index of the parent instance item that is updated.
     **/
    void signalScopesUpdated(const QModelIndex& parent);

    /**
     * \brief   Signal emitted when the number of scopes below their default, or the number
     *          of raises that go back on their own, has changed.
     **/
    void signalSafeguardsChanged();
    
//////////////////////////////////////////////////////////////////////////
// LoggingScopesModelBase overrides
//////////////////////////////////////////////////////////////////////////
public:
/************************************************************************
 * LoggingScopesModelBase overrides
 ************************************************************************/

    /**
     * \brief   Draws or stops drawing the rows of the given node and of everything under it.
     * \param   index   The index of the node.
     * \param   shown   True to draw the rows, false to leave them out.
     **/
    void setScopeShown(const QModelIndex& index, bool shown);

    /**
     * \brief   Draws the rows of the given node and of everything under it, and of nothing
     *          else in any process.
     * \param   index   The index of the node to keep.
     **/
    void showScopeAlone(const QModelIndex& index);

    /**
     * \brief   Draws the rows of every scope of every process again.
     **/
    void showAllScopes(void);

    /**
     * \brief   Draws or stops drawing the rows of whole processes. The log window filters its
     *          rows once, however many processes change.
     * \param   targets The processes to change, true to draw their rows.
     * \return  Returns true if the tree has at least one of the processes.
     **/
    bool setTargetsShown(const QHash<ITEM_ID, bool>& targets);

    /**
     * \brief   Returns whether the rows of a process are drawn: all, some or none of them.
     *          A process the tree does not have counts as drawn.
     * \param   target  The ID of the process.
     **/
    Qt::CheckState targetShownState(ITEM_ID target) const;

    //!< The hidden entries of the tree: the name of a process and the paths of its hidden groups
    //!< and scopes. An empty path is the whole process.
    using HiddenNodes = QMap<QString, QStringList>;

    //!< The priorities of scopes and groups of scopes, by path.
    using ScopePriorities = QMap<QString, uint32_t>;

    /**
     * \brief   Returns the hidden entries of every process. A hidden group stands for all under it.
     **/
    HiddenNodes hiddenNodes(void) const;

    /**
     * \brief   Hides exactly the given entries for the whole log and shows all others. The log
     *          window filters its rows once.
     * \param   hidden  The entries to hide. An entry the tree does not have is ignored.
     **/
    void setHiddenNodes(const HiddenNodes& hidden);

    /**
     * \brief   Returns the priorities of the scopes of one process. A group in which all scopes
     *          have the same priority is one entry, the process itself has an empty path.
     * \param   target  The ID of the process.
     **/
    ScopePriorities scopePriorities(ITEM_ID target) const;

    /**
     * \brief   Returns the number of scopes of the process that have another priority than the given one.
     *          A scope without an entry of its own follows the group it is in, or is not counted.
     **/
    int countOtherPriorities(ITEM_ID target, const ScopePriorities& priorities) const;

    /**
     * \brief   Sets the priorities of the scopes of one running process at once and sends them to it.
     *          A scope without an entry of its own follows the group it is in, or keeps its priority.
     *          A raise of this process that waits to go back stays as it is set here.
     * \param   target      The ID of the process.
     * \param   priorities  The priorities by path, as `scopePriorities` returns them.
     * \return  The number of changed scopes, or -1 if the process is not connected or is stopped.
     **/
    int setScopePriorities(ITEM_ID target, const ScopePriorities& priorities);

    //!< Returns true if the process is connected and produces logs, so that its priorities can be set.
    bool canSetPriorities(ITEM_ID target) const;

    /**
     * \brief   Returns true if at least one scope of any process is hidden.
     **/
    bool hasHiddenScopes(void) const;

    /**
     * \brief   Adds the specified log priority to the log scope at the given index.
     *          The request to change the log priority is sent to the target module.
     *          If the specified node has scope priority, it will not be changed.
     * \param   index   The index of the log scope to change priority.
     * \param   prio    The new priority to set for the log scope on target.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    virtual bool setLogPriority(const QModelIndex& index, uint32_t prio) = 0;

    /**
     * \brief   Adds the specified log priority to the log scope at the given index.
     *          The request to change the log priority is sent to the target module.
     *          If the log scope already has this priority, it will not be added again.
     * \param   index   The index of the log scope to add priority.
     * \param   prio    The log priority to add to the log scope.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    virtual bool addLogPriority(const QModelIndex& index, uint32_t prio) = 0;

    /**
     * \brief   Removes the specified log priority from the log scope at the given index.
     *          The request to remove the log priority is sent to the target module.
     *          If the log scope does not have this priority, it will not be removed.
     * \param   index   The index of the log scope to remove priority.
     * \param   prio    The log priority to remove from the log scope.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    virtual bool removLogPriority(const QModelIndex& index, uint32_t prio) = 0;

    /**
     * \brief   Saves the log scope priority for the given target index.
     *          If the target index is invalid, it saves the log scope priority for all instances.
     * \param   target  The target index to save log scope priority. If invalid, saves for root index.
     * \return  True if succeeded to save log scope priority, false otherwise.
     **/
    virtual bool saveLogScopePriority(const QModelIndex& target = QModelIndex()) = 0;

    /**
     * \brief   Asks the target of the given tree entry to send the logs it produces, or to keep
     *          producing them and drop them. The scope priorities are not touched.
     * \param   node    Any entry of the target. An invalid index reaches every target.
     * \param   active  True to make the target send its logs, false to make it drop them.
     * \return  True if the request was sent.
     * \note    The controls redraw when the answer arrives, never on the call.
     **/
    virtual bool setSourceState(const QModelIndex& node, areg::LogSourceState state);

    /**
     * \brief   Asks the target of the given tree entry to read its log configuration file again,
     *          so its scope priorities go back to what the file holds.
     * \param   node    Any entry of the target. An invalid index reaches every target.
     * \return  True if the request was sent.
     **/
    virtual bool restoreConfiguration(const QModelIndex& node);

    /**
     * \brief   Returns the names of the targets that are not sending the logs they produce.
     **/
    QStringList pausedTargetNames(void) const;

    /**
     * \brief   Returns the tree entry of the target with the given ID, invalid when there is none.
     **/
    QModelIndex targetIndex(ITEM_ID target) const;

    /**
     * \brief   Records what the target of the given node knows about its priorities and
     *          repaints the row of that process. Does nothing on an archive.
     * \param   node    Any index of the process. The state is kept on the process itself.
     * \param   state   The state to record.
     **/
    void setTargetState(const QModelIndex& node, ScopeRoot::eTargetState state);

    /**
     * \brief   Puts the given scope back to the given priority after the given time, unless the
     *          raise is kept before then. Does nothing on an archive.
     * \param   node    The index the priority was raised on.
     * \param   prio    The priority to go back to.
     * \param   afterMs The time to wait, in milliseconds.
     **/
    void scheduleRevert(const QModelIndex& node, uint32_t prio, int afterMs);

    /**
     * \brief   Cancels every raise that would go back on its own.
     * \return  The number of raises that were kept.
     **/
    int keepTempRaises(void);

    //!< Returns how many raises go back on their own.
    inline int tempRaiseCount(void) const;

    /**
     * \brief   Returns the scopes that generate less than their target reported when it first
     *          named them, as "process / scope path" lines.
     * \param   names   Receives the lines, appended, at most the given number of them.
     * \param   limit   How many lines to append at most.
     * \return  The number of quieted scopes, which may be more than the number of lines.
     **/
    int quietedScopes(QStringList& names, int limit) const;
    
    /**
     * \brief   Sets the logging model object used to retrieve logging scopes data.
     * \param   model   The logging model to set. This can be `nullptr` to reset the model.
     *                  If can be either live logging model or offline logging model.
     **/
    virtual void setLoggingModel(LoggingModelBase* model);

    /**
     * \brief   Transfers the data from given model. Copies the list of root elements and builds the scope tree.
     * \param   scopeModel  The source of data to copy. On output the list of existing data may be empty.
     **/
    virtual void dataTransfer(LoggingScopesModelBase& scopeModel);
    
    /**
     * \brief   Refreshes the model, clearing all data and rebuilding the scope tree.
     **/
    virtual void refresh();

    /**
     * \brief   Builds the scopes tree for the model.
     **/
    virtual void buildScopes();

    /**
     * \brief   Sets up the model.
     **/
    virtual void setupModel();

    /**
     * \brief   Releases the model.
     **/
    virtual void releaseModel();

    /**
     * \brief   Returns true if the model follows running targets. An archive returns false,
     *          so a process that is no longer reachable is never marked gone in it.
     **/
    virtual bool isLiveSession() const;

    /**
     * \brief   Returns true if the node belongs to a live session process that has stopped.
     *          An archive always returns false.
     * \param   node    The node to check.
     **/
    bool isGoneTarget(const ScopeNodeBase* node) const;

private:
    /**
     * \brief   Passes the scopes under the node to the logging model as refused or allowed.
     * \param   node    The node whose leafs changed their shown state.
     * \param   refuse  True when the node was just hidden.
     * \param   whole   True to refuse the rows of the whole log, also those already in a live window.
     **/
    void _refuseScopesOf(ScopeNodeBase* node, bool refuse, bool whole = false);

    //!< Adds the paths of the hidden entries under the node.
    static void _collectHidden(const ScopeNodeBase& node, QStringList& paths);

    //!< Hides the entries under the node that have one of the paths.
    void _hideNodes(ScopeNodeBase& node, const QSet<QString>& paths);

    //!< Adds the priorities below the node. Returns true and the priority if all scopes have the same one.
    static bool _collectPriorities(const ScopeNode& node, ScopePriorities& priorities, uint32_t& common);

    /**
     * \brief   Compares the scopes below the node with the priorities, and sets them if asked to.
     * \param   from    The priority of the group the node is in, or nullptr.
     * \return  The number of scopes with another priority.
     **/
    static int _matchPriorities(const ScopeNode& node, const ScopePriorities& priorities, const uint32_t* from, bool apply);

protected:

//////////////////////////////////////////////////////////////////////////
// QAbstractItemModel overrides
//////////////////////////////////////////////////////////////////////////
public:
/************************************************************************
 * QAbstractItemModel overrides
 ************************************************************************/

    /**
     * \brief   Returns the index of the item in the model specified by the given row, column and parent index.
     * \param   row     The row of the item.
     * \param   column  The column of the item.
     * \param   parent  The parent index.
     * \return  The index of the item.
     **/
    QModelIndex index(int row, int column, const QModelIndex& parent) const override;

    /**
     * \brief   Returns the parent index of the given child index.
     * \param   child   The child index.
     * \return  The parent index.
     **/
    QModelIndex parent(const QModelIndex& child) const override;

    /**
     * \brief   Returns the number of rows under the given parent.
     * \param   parent  The parent index.
     * \return  The number of rows.
     **/
    int rowCount(const QModelIndex& parent) const override;

    /**
     * \brief   Returns the number of columns for the children of the given parent.
     * \param   parent  The parent index.
     * \return  The number of columns.
     **/
    int columnCount(const QModelIndex& parent) const override;

    /**
     * \brief   Returns the data stored under the given role for the item referred to by the index.
     * \param   index   The index of the item.
     * \param   role    The role for which data is requested.
     * \return  The data for the given role and section.
     **/
    QVariant data(const QModelIndex& index, int role) const override;

    /**
     * \brief   Returns the data for the given role and section in the header with the specified orientation.
     * \param   section     The section of the header.
     * \param   orientation The orientation of the header.
     * \param   role        The role for which data is requested.
     * \return  The data for the given role and section.
     **/
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

    /**
     * \brief   Returns the flags for the item at the given index.
     * \param   index   The index of the item.
     * \return  The flags of the item.
     **/
    Qt::ItemFlags flags(const QModelIndex& index) const override;

    /**
     * \brief   Takes the click on the show and hide box of the leading column.
     *          A node that is only partly shown becomes fully shown; a fully shown node hides.
     * \param   index   The index that was clicked.
     * \param   value   Ignored: the new state follows from the current one.
     * \param   role    Only the check state role is handled.
     * \return  True if the state changed.
     **/
    bool setData(const QModelIndex& index, const QVariant& value, int role = Qt::ItemDataRole::EditRole) override;
    
//////////////////////////////////////////////////////////////////////////
// Internal overrides
//////////////////////////////////////////////////////////////////////////
protected:

    /**
     * \brief   Build scopes from a single scope path
     **/
    virtual void buildScope(ScopeRoot& root, QString& scopePath, uint32_t scopePrio, uint32_t scopeId);

//////////////////////////////////////////////////////////////////////////
// Internal operations
//////////////////////////////////////////////////////////////////////////
protected:

    /**
     * \brief   Clears the model and deletes all nodes.
     **/
    void clearModel(bool notify = false);

    /**
     * \brief   Checks if the root with the given ID exists in the model.
     * \param   rootId  The ID of the root to check.
     * \return  True if the root exists, false otherwise.
     **/
    bool existsRoot(ITEM_ID rootId) const;

    /**
     * \brief   Appends the root to the model.
     * \param   root    The root to append.
     * \param   unique  If true, checks if the root is unique before appending.
     * \return  True if the root is appended, false otherwise.
     **/
    bool appendRoot(ScopeRoot* root, bool unique = true);

    /**
     * \brief   Finds the root with the given ID in the model.
     * \param   rootId  The ID of the root to find.
     * \return  The position of the root in the list, or NECommon::INVALID_INDEX if not found.
     **/
    int findRoot(ITEM_ID rootId) const;

    /**
     * \brief   Holds what the collector said about the sending state of a target and redraws it.
     * \param   target      The ID of the target.
     * \param   active      True when the target sends the logs it produces.
     * \param   byObserver  The ID of the observer that asked for it, zero when the collector did.
     **/
    void _applySourceState(ITEM_ID target, areg::LogSourceState state, ITEM_ID byObserver);

    /**
     * \brief   Collects the identifiers of every scope the log window should not draw.
     * \param   scopeIds    The set to add the identifiers to.
     * \return  The number of identifiers added.
     **/
    int collectHiddenScopes(QSet<uint32_t>& scopeIds) const;


    /**
     * \brief   Finds a root that stands for the same program in the same place and is
     *          currently marked gone. The cookie is not compared, because a restarted
     *          process is handed a new one.
     * \param   instance    The connection that has just arrived.
     * \return  The position of the root in the list, or NECommon::INVALID_INDEX if not found.
     **/
    int findGoneRoot(const areg::ConnectedInstance & instance) const;

    /**
     * \brief   Puts a gone root back in service under its new cookie. The scopes it held
     *          are dropped, because the target reports them again; the priorities that were
     *          set on them are remembered and reapplied once they arrive.
     * \param   pos         The position of the root in the list.
     * \param   instance    The connection that has just arrived.
     * \note    Emits no row change of its own. Call it inside a model reset.
     **/
    void reviveRoot(int pos, const areg::ConnectedInstance & instance);

    /**
     * \brief   Applies the priorities a revived root remembered, after its scopes arrived.
     *          The live model additionally sends them to the target.
     * \param   root        The root whose scopes have just been rebuilt.
     * \return  The number of scopes the priority was applied to.
     **/
    virtual int applyRememberedPriorities(ScopeRoot & root);

    /**
     * \brief   Sends the priorities of the scopes to a running process. Only a live model does it.
     * \param   root        The process.
     * \param   priorities  The priorities by path. A path of a group ends with the separator.
     * \return  True if the request was sent.
     **/
    virtual bool sendScopePriorities(const ScopeRoot& root, const ScopePriorities& priorities);

//////////////////////////////////////////////////////////////////////////
// Slots
//////////////////////////////////////////////////////////////////////////
protected slots:

    /**
     * \brief   Triggered, when connected to the logging service.
     */
    virtual void slotLogServiceConnected();

    /**
     * \brief   Triggered, when disconnected to the logging service.
     */
    virtual void slotLogServiceDisconnected();

    /**
     * \brief   Triggered, when one or more instances are available.
     *          This can be either instances connected to the log collector service in live mode
     *          of instances read from the log database in offline mode.
     *          In case of disconnected mode this signal is not triggered.
     * \param   instances   The list of instances available.
     * \return  Returns true if the instance was added to the root element.
     **/
    virtual bool slotInstancesAvailable(const std::vector<areg::ConnectedInstance> & instances);
    
    /**
     * \brief   Signal emitted when one or more instances are disconnected.
     *          This can be instances disconnected from the log collector service in live mode.
     *          In case of offline or disconnected modes this signal is not triggered.
     * \param   instances   The list of instances updated.
     **/
    virtual void slotInstancesUnavailable(const std::vector<ITEM_ID>& instIds);

    /**
     * \brief   Signal emitted when scopes of the specified instance are available.
     *          This can be either scopes received in the live mode
     *          or scopes read from the log database in offline mode.
     *          In case of disconnected mode this signal is not triggered.
     * \param   instIds     The list of IDs of disconnected instances.
     **/
    virtual void slotScopesAvailable(ITEM_ID instId, const std::vector<areg::ScopeEntry>& scopes);

    /**
     * \brief   Signal emitted when scopes of the specified instance are updated.
     *          This can be scopes received in the live mode.
     *          In case of offline or disconnected modes this signal is not triggered.
     * \param   instId      The ID of the instance whose scopes are updated.
     * \param   scopes      The list of updated scopes.
     **/
    virtual void slotScopesUpdated(ITEM_ID instId, const std::vector<areg::ScopeEntry>&scopes);
    
//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:
    //!< Moves the target state of every process on and repaints the rows that changed.
    //!< Puts the scope of the given process at the given path back to the given priority.
    void _revertTempRaise(ITEM_ID rootId, const QString& path);

    //!< Returns the index of the given node, or an invalid index if it is not in the tree.
    QModelIndex _indexOfNode(ScopeNodeBase* node) const;

    void _ageTargetStates(void);

    //!< Runs the target state clock while at least one process still needs it.
    void _runTargetClock(void);

    //!< Tells the view that the show and hide box of everything below the given index has changed.
    void _notifyBranchChanged(const QModelIndex& parent);

    //!< Tells the view that the show and hide box of every parent of the given index has changed.
    void _notifyParentsChanged(const QModelIndex& child);

private:
    
    /**
     * \brief   Sets up the signals for the logging model.
     *          If `doSetup` is true, connects to the signals of the logging model.
     *          If `doSetup` is false, disconnects from the signals of the logging model.
     * \param   doSetup  If true, sets up signals; if false, tears down signals.
     **/
    void _setupSignals(bool doSetup);

//////////////////////////////////////////////////////////////////////////
// Internal types
//////////////////////////////////////////////////////////////////////////
protected:

    //!< A priority raise that goes back to what it replaced on its own.
    struct sTempRaise
    {
        ITEM_ID     rootId; //!< The process the scope belongs to
        QString     path;   //!< The path of the scope inside that process
        uint32_t    prio;   //!< The priority to go back to
        QTimer*     timer;  //!< Fires when the raise goes back
    };

//////////////////////////////////////////////////////////////////////////
// Protected member variables
//////////////////////////////////////////////////////////////////////////
protected:
    QModelIndex             mRootIndex;             //!< The root index of the model
    LoggingModelBase*       mLoggingModel;          //!< The logging model associated with this scopes model
    QTimer*                 mTargetClock;           //!< Ages the target state of the processes while one of them changes on its own
    QList<sTempRaise>       mTempRaises;            //!< The raises that go back to their previous priority on their own
    
//////////////////////////////////////////////////////////////////////////
// Hidden member variables
//////////////////////////////////////////////////////////////////////////
private:
    bool                    mSignalsSetup;          // The flag, indicating whether the signals are setup or not
    QMetaObject::Connection mConSvcConnected;       // The connection to the log collector service
    QMetaObject::Connection mConSvcDisconnected;    // The connection to the log collector service disconnection
    QMetaObject::Connection mConInstAvailable;      // The connection to instances available signal
    QMetaObject::Connection mConInstUnavailable;    // The connection to instances unavailable signal
    QMetaObject::Connection mConScopesAvailable;    // The connection to scopes available signal
    QMetaObject::Connection mConScopesUnavailable;  // The connection to scopes unavailable signal
    QMetaObject::Connection mConShowAllScopes;      // The connection to the request to show every scope again
};

//////////////////////////////////////////////////////////////////////////
// LoggingScopesModelBase class inline methods
//////////////////////////////////////////////////////////////////////////

inline int LoggingScopesModelBase::tempRaiseCount(void) const
{
    return static_cast<int>(mTempRaises.size());
}

inline bool LoggingScopesModelBase::isValidIndex(const QModelIndex& index) const
{
    return ( index.isValid()
          && (index.row() >= 0)
          && (index.column() >= 0)
          && (index.column() < LoggingScopesModelBase::ColumnCount)
          && (index.model() == this) );
}

inline const QModelIndex& LoggingScopesModelBase::getRootIndex() const
{
    return mRootIndex;
}

inline LoggingModelBase* LoggingScopesModelBase::getLoggingModel() const
{
    return mLoggingModel;
}

#endif  // LUSAN_MODEL_LOG_LOGGINGSCOPESMODELBASE_HPP
