#ifndef LUSAN_MODEL_LOG_OFFLINESCOPESMODEL_HPP
#define LUSAN_MODEL_LOG_OFFLINESCOPESMODEL_HPP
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
 *  \file        lusan/model/log/OfflineScopesModel.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Offline Log Scopes model.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/model/log/LoggingScopesModelBase.hpp"
#include <QList>
#include <QMap>

#include "areg/base/areg_global.h"
#include "areg/base/ArrayList.hpp"
#include "areg/base/HashMap.hpp"
#include "areg/base/OrderedMap.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

/************************************************************************
 * Dependencies
 ************************************************************************/
class ScopeNodeBase;
class ScopeRoot;
class OfflineLogsModel;

/**
 * \brief   Offline log scope model to visualize scopes in the scope navigation windows for offline mode.
 *          This model reads scope information from OfflineLogsModel and builds a tree structure
 *          using ScopeNodes for navigation in offline mode.
 **/
class OfflineScopesModel : public LoggingScopesModelBase
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
    using sScopeFilter      = areg::logger::LogSqliteDatabase::ScopeFilter;
    using ListScopeFilter   = areg::ArrayList<sScopeFilter>;
    using ScopeFilters      = areg::HashMap<uint32_t, uint32_t>;
    using MapScopeFilter    = areg::OrderedMap<ITEM_ID, ScopeFilters>;

    static constexpr uint32_t INIT_LOG_PRIO { static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs) };

    static constexpr uint32_t LOG_PRIO_MASK { INIT_LOG_PRIO };

//////////////////////////////////////////////////////////////////////////
// Constructor, operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Initializes the offline scope model object.
     * @param   parent  The pointer to the parent object.
     */
    OfflineScopesModel(QObject* parent = nullptr);

    virtual ~OfflineScopesModel();

    /**
     * \brief   Clears every filter: all scopes are shown again, with all their priorities, and
     *          the logs are read anew.
     * \return  True if succeeded to reset the filters.
     **/
    bool resetScopeFilters(void);

//////////////////////////////////////////////////////////////////////////
// LoggingScopesModelBase overrides
//////////////////////////////////////////////////////////////////////////
public:
/************************************************************************
 * LoggingScopesModelBase overrides
 ************************************************************************/

    /**
     * \brief   Adds the specified log priority to the log scope at the given index.
     *          The request to change the log priority is sent to the target module.
     *          If the specified node has scope priority, it will not be changed.
     * \param   index   The index of the log scope to change priority.
     * \param   prio    The new priority to set for the log scope on target.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    bool setLogPriority(const QModelIndex& index, uint32_t prio) override;

    /**
     * \brief   Adds the specified log priority to the log scope at the given index.
     *          The request to change the log priority is sent to the target module.
     *          If the log scope already has this priority, it will not be added again.
     * \param   index   The index of the log scope to add priority.
     * \param   prio    The log priority to add to the log scope.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    bool addLogPriority(const QModelIndex& index, uint32_t prio) override;

    /**
     * \brief   Removes the specified log priority from the log scope at the given index.
     *          The request to remove the log priority is sent to the target module.
     *          If the log scope does not have this priority, it will not be removed.
     * \param   index   The index of the log scope to remove priority.
     * \param   prio    The log priority to remove from the log scope.
     * \return  True if succeeded to sent the request to update log priority on target module.
     **/
    bool removLogPriority(const QModelIndex& index, uint32_t prio) override;

    /**
     * \brief   Saves the log scope priority for the given target index.
     *          If the target index is invalid, it saves the log scope priority for all instances.
     * \param   target  The target index to save log scope priority. If invalid, saves for root index.
     * \return  True if succeeded to save log scope priority, false otherwise.
     **/
    bool saveLogScopePriority(const QModelIndex& target = QModelIndex()) override;

    /**
     * \brief   Sets the logging model object used to retrieve logging scopes data.
     * \param   model   The logging model to set. This can be `nullptr` to reset the model.
     *                  If can be either live logging model or offline logging model.
     **/
    void setLoggingModel(LoggingModelBase* model) override;

//////////////////////////////////////////////////////////////////////////
// Internal overrides
//////////////////////////////////////////////////////////////////////////
protected:

    /**
     * \brief   Build scopes from a single scope path
     **/
    void buildScope(ScopeRoot& root, QString& scopePath, uint32_t scopePrio, uint32_t scopeId) override;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:

    /**
     * \brief   Builds the scope tree from offline model data.
     **/
    void _buildScopeTree();

    //!< Returns the combined allowed log priority for the given priority.
    uint32_t _logFilterPrio(uint32_t prio) const;
    
//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    MapScopeFilter  mMapScopeFilter;    //<!< The map of scope filters, where key is the instance ID and values is the pair of scope ID and message prio.
};

//////////////////////////////////////////////////////////////////////////
// OfflineScopesModel class inline methods
//////////////////////////////////////////////////////////////////////////

#endif  // LUSAN_MODEL_LOG_OFFLINESCOPESMODEL_HPP
