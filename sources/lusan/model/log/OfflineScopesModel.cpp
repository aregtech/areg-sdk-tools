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
 *  \file        lusan/model/log/OfflineScopesModel.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Offline Log Scopes model.
 *
 ************************************************************************/

 /************************************************************************
  * Includes
  ************************************************************************/

#include "lusan/model/log/OfflineScopesModel.hpp"
#include "lusan/model/log/LogIconFactory.hpp"
#include "lusan/model/log/OfflineLogsModel.hpp"

#include "lusan/data/log/ScopeNodes.hpp"
#include "areg/base/CommonDefs.hpp"
#include "aregextend/db/LogSqliteDatabase.hpp"
#include "aregextend/db/SqliteStatement.hpp"

#include <QIcon>

OfflineScopesModel::OfflineScopesModel(QObject* parent)
    : LoggingScopesModelBase(parent)
    , mMapScopeFilter       ( )
{
    mRootIndex = createIndex(0, 0, nullptr);
}

OfflineScopesModel::~OfflineScopesModel()
{
}

bool OfflineScopesModel::resetScopeFilters(void)
{
    if ((mLoggingModel == nullptr) || (mLoggingModel->isOperable() == false))
        return false;

    showAllScopes();
    for (ScopeRoot* root : mLoggingModel->getRootList())
    {
        root->setPriority(INIT_LOG_PRIO);
        root->refreshPrioritiesRecursive();
    }

    for (auto inst = mMapScopeFilter.first_position(); mMapScopeFilter.is_valid_position(inst); inst = mMapScopeFilter.next_position(inst))
    {
        ScopeFilters& filterPrio = mMapScopeFilter.value_at(inst);
        for (auto scope = filterPrio.first_position(); filterPrio.is_valid_position(scope); scope = filterPrio.next_position(scope))
            filterPrio.value_at(scope) = INIT_LOG_PRIO;
    }

    if (mLoggingModel->resetFilters(areg::TARGET_ALL) == false)
        return false;

    mLoggingModel->readLogsAsynchronous(-1);
    return true;
}

bool OfflineScopesModel::setLogPriority(const QModelIndex& index, uint32_t prio)
{
    bool result{ false };
    bool hasUpdates{ false };
    ScopeNodeBase* node = index.isValid() ? static_cast<ScopeNodeBase*>(index.internalPointer()) : nullptr;
    ScopeNodeBase* root = node != nullptr ? node->getTreeRoot() : nullptr;
    if ((root == nullptr) || (mLoggingModel == nullptr) || (mLoggingModel->isOperable() == false))
        return false;

    ITEM_ID instId{ static_cast<ScopeRoot*>(root)->getRootId() };
    node->setPriority(prio == 0u ? static_cast<uint32_t>(areg::LogPriority::PrioNotset) : prio);
    root->refreshPrioritiesRecursive();
    if ((node == root) && (prio == static_cast<uint32_t>(areg::LogPriority::PrioNotset)))
    {
        // Remove log priority
        auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
        ASSERT(mMapScopeFilter.is_valid_position(pos));
        ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
        for (auto pos = filterPrio.first_position(); filterPrio.is_valid_position(pos); pos = filterPrio.next_position(pos))
            filterPrio.value_at(pos) = 0u;

        result = mLoggingModel->disableFilters(instId);
    }
    else if ((node == root) && (prio == static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs)))
    {
        // Reset log priority
        auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
        ASSERT(mMapScopeFilter.is_valid_position(pos));
        ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
        for (auto pos = filterPrio.first_position(); filterPrio.is_valid_position(pos); pos = filterPrio.next_position(pos))
            filterPrio.value_at(pos) = static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs);

        result = mLoggingModel->resetFilters(instId);
    }
    else
    {
        auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
        ASSERT(mMapScopeFilter.is_valid_position(pos));
        ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
        ListScopeFilter filter;
        std::vector<ScopeNodeBase*> leafs;
        if (node->isLeaf())
            leafs.push_back(node);
        else if (node->extractNodeLeafs(leafs) == 0u)
            return false;

        uint32_t scopePrio = _logFilterPrio(prio);
        for (const auto& leaf : leafs)
        {
            uint32_t scopeId = static_cast<ScopeLeaf*>(leaf)->getScopeId();
            if (scopeId == areg::LOG_SCOPE_ID_NONE)
                continue;

            hasUpdates = true;
            filterPrio[scopeId] = scopePrio;
            filter.add({ scopeId, scopePrio });
        }

        result = hasUpdates ? mLoggingModel->applyFilters(instId, filter) : true;
    }

    if (result && ((node == root) || hasUpdates))
    {
        mLoggingModel->readLogsAsynchronous(-1);
    }

    return result;
}

bool OfflineScopesModel::addLogPriority(const QModelIndex& index, uint32_t prio)
{
    ScopeNodeBase* node = index.isValid() ? static_cast<ScopeNodeBase*>(index.internalPointer()) : nullptr;
    ScopeNodeBase* root = node != nullptr ? node->getTreeRoot() : nullptr;
    if ((root == nullptr) || (mLoggingModel == nullptr) || (mLoggingModel->isOperable() == false))
        return false;
    
    ITEM_ID instId{ static_cast<ScopeRoot*>(root)->getRootId() };
    auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
    ASSERT(mMapScopeFilter.is_valid_position(pos));
    ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
    ListScopeFilter filter;
    std::vector<ScopeNodeBase*> leafs;
    if (node->isLeaf())
        leafs.push_back(node);
    else if (node->extractNodeLeafs(leafs) == 0u)
        return false;

    node->addPriority(prio);
    root->refreshPrioritiesRecursive();
    bool hasUpdates{ false };
    for (const auto& leaf : leafs)
    {
        uint32_t scopeId = static_cast<ScopeLeaf*>(leaf)->getScopeId();
        if (scopeId == areg::LOG_SCOPE_ID_NONE)
            continue;

        uint32_t scopePrio = filterPrio.contains(scopeId) ? filterPrio[scopeId] | prio : static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs);
        hasUpdates = true;
        filterPrio[scopeId] = scopePrio;
        filter.add({ scopeId, scopePrio });
    }

    if (hasUpdates == false)
        return true;

    if (mLoggingModel->applyFilters(instId, filter) == false)
        return false;

    mLoggingModel->readLogsAsynchronous(-1);

    return true;
}

bool OfflineScopesModel::removLogPriority(const QModelIndex& index, uint32_t prio)
{
    ScopeNodeBase* node = index.isValid() ? static_cast<ScopeNodeBase*>(index.internalPointer()) : nullptr;
    ScopeNodeBase* root = node != nullptr ? node->getTreeRoot() : nullptr;
    if ((root == nullptr) || (mLoggingModel == nullptr) || (mLoggingModel->isOperable() == false))
        return false;
    
    ITEM_ID instId{ static_cast<ScopeRoot*>(root)->getRootId() };
    auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
    ASSERT(mMapScopeFilter.is_valid_position(pos));
    ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
    ListScopeFilter filter;
    std::vector<ScopeNodeBase*> leafs;
    if (node->isLeaf())
        leafs.push_back(node);
    else if (node->extractNodeLeafs(leafs) == 0u)
        return false;
    
    uint32_t prioRemove = ~prio;
    node->removePriority(prio);
    root->refreshPrioritiesRecursive();
    bool hasUpdates{ false };
    for (const auto& leaf : leafs)
    {
        uint32_t scopeId = static_cast<ScopeLeaf*>(leaf)->getScopeId();
        if (scopeId == areg::LOG_SCOPE_ID_NONE)
            continue;

        uint32_t scopePrio = filterPrio.contains(scopeId) ? filterPrio[scopeId] & prioRemove : static_cast<uint32_t>(areg::LogPriority::PrioScopeLogs) & prioRemove;
        hasUpdates = true;
        filterPrio[scopeId] = scopePrio;
        filter.add({ scopeId, scopePrio });
    }

    if (hasUpdates == false)
        return true;

    if (mLoggingModel->applyFilters(instId, filter) == false)
        return false;

    mLoggingModel->readLogsAsynchronous(-1);

    return true;
}

bool OfflineScopesModel::saveLogScopePriority(const QModelIndex& target)
{
    return false;
}

void OfflineScopesModel::setLoggingModel(LoggingModelBase* model)
{
    LoggingScopesModelBase::setLoggingModel(model);
    if ((model != nullptr) && model->isOperable())
    {
        if (model->rootCount() == 0)
        {
            const std::vector<areg::ConnectedInstance>& instances = model->getLogInstances();
            slotInstancesAvailable(instances);
            for (const auto& inst : instances)
            {
                const std::vector<areg::ScopeEntry>& scopes = model->getLogInstScopes(inst.ciCookie);
                slotScopesAvailable(inst.ciCookie, scopes);
            }
        }
        else
        {
            beginResetModel();
            endResetModel();
        }
    }
    else
    {
        beginResetModel();
        endResetModel();
    }
}

void OfflineScopesModel::buildScope(ScopeRoot& root, QString& scopePath, uint32_t scopePrio, uint32_t scopeId)
{
    scopePrio = INIT_LOG_PRIO; // change scope prio
    ITEM_ID instId{ root.getRootId() };
    auto pos = mMapScopeFilter.add_if_unique(instId, ScopeFilters{}, false).first;
    ASSERT(mMapScopeFilter.is_valid_position(pos));
    ScopeFilters& filterPrio = mMapScopeFilter.value_at(pos);
    filterPrio[scopeId] = scopePrio;

    LoggingScopesModelBase::buildScope(root, scopePath, scopePrio, scopeId);
}

//////////////////////////////////////////////////////////////////////////
// Private helper methods
//////////////////////////////////////////////////////////////////////////

void OfflineScopesModel::_buildScopeTree()
{
    if (mLoggingModel == nullptr)
        return;

    beginResetModel();
    const std::vector<areg::ConnectedInstance>& instances = mLoggingModel->getLogInstances();
    slotInstancesAvailable(instances);

    for (const auto& inst : instances)
    {
        const std::vector<areg::ScopeEntry> & scopes = mLoggingModel->getLogInstScopes(inst.ciCookie);
        slotScopesAvailable(inst.ciCookie, scopes);
    }

    endResetModel();
}

uint32_t OfflineScopesModel::_logFilterPrio(uint32_t prio) const
{
    std::function funcPrio = [](areg::LogPriority prio) -> uint32_t {
            uint32_t result = 0u;
            switch (prio)
            {
            case areg::LogPriority::PrioDebug:
                result |= static_cast<uint32_t>(areg::LogPriority::PrioDebug); // fall through
            case areg::LogPriority::PrioInfo:
                result |= static_cast<uint32_t>(areg::LogPriority::PrioInfo); // fall through
            case areg::LogPriority::PrioWarning:
                result |= static_cast<uint32_t>(areg::LogPriority::PrioWarning); // fall through
            case areg::LogPriority::PrioError:
                result |= static_cast<uint32_t>(areg::LogPriority::PrioError); // fall through
            case areg::LogPriority::PrioFatal:
                result |= static_cast<uint32_t>(areg::LogPriority::PrioFatal); // fall through
                break;

            default:
                break;
            }

            return result;
    };

    uint32_t result{ (prio & static_cast<uint32_t>(areg::LogPriority::PrioScope)) != 0 ? static_cast<uint32_t>(areg::LogPriority::PrioScope) : 0u };
    if ((prio & static_cast<uint32_t>(areg::LogPriority::PrioDebug)) != 0)
    {
        result |= funcPrio(areg::LogPriority::PrioDebug);
    }
    else if ((prio & static_cast<uint32_t>(areg::LogPriority::PrioInfo)) != 0)
    {
        result |= funcPrio(areg::LogPriority::PrioInfo);
    }
    else if ((prio & static_cast<uint32_t>(areg::LogPriority::PrioWarning)) != 0)
    {
        result |= funcPrio(areg::LogPriority::PrioWarning);
    }
    else if ((prio & static_cast<uint32_t>(areg::LogPriority::PrioError)) != 0)
    {
        result |= funcPrio(areg::LogPriority::PrioError);
    }
    else if ((prio & static_cast<uint32_t>(areg::LogPriority::PrioFatal)) != 0)
    {
        result |= funcPrio(areg::LogPriority::PrioFatal);
    }

    return result;
}
