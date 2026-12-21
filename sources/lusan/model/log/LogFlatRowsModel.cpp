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
 *  \file        lusan/model/log/LogFlatRowsModel.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the log rows and their child rows as one flat list.
 *
 ************************************************************************/

#include "lusan/model/log/LogFlatRowsModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"

#include <algorithm>

LogFlatRowsModel::LogFlatRowsModel(QObject* parent)
    : QAbstractProxyModel   (parent)
    , mParents      ( )
    , mCounts       ( )
    , mBefore       (1, 0)
    , mShown        (true)
    , mPending      (false)
    , mLayoutProxy  ( )
    , mLayoutSource ( )
    , mConnections  ( )
{
}

void LogFlatRowsModel::setChildRowsShown(bool show)
{
    if (mShown == show)
        return;

    beginResetModel();
    mShown = show;
    _rebuild();
    endResetModel();
}

bool LogFlatRowsModel::isChildRow(int row) const
{
    return mapToSource(index(row, 0)).parent().isValid();
}

int LogFlatRowsModel::fromSourceRow(int sourceRow) const
{
    const QAbstractItemModel* source{ sourceModel() };
    return ((source != nullptr) && (sourceRow >= 0) && (sourceRow < source->rowCount()) ? _flatOf(sourceRow) : -1);
}

int LogFlatRowsModel::toSourceRow(int row) const
{
    const QModelIndex source{ mapToSource(index(row, 0)) };
    return (source.parent().isValid() ? source.parent().row() : source.row());
}

LoggingModelBase* LogFlatRowsModel::logModel() const
{
    QAbstractItemModel* model{ sourceModel() };
    while (model != nullptr)
    {
        LoggingModelBase* logs{ qobject_cast<LoggingModelBase*>(model) };
        if (logs != nullptr)
            return logs;

        const QAbstractProxyModel* proxy{ qobject_cast<const QAbstractProxyModel*>(model) };
        model = (proxy != nullptr ? proxy->sourceModel() : nullptr);
    }

    return nullptr;
}

void LogFlatRowsModel::setSourceModel(QAbstractItemModel* source)
{
    beginResetModel();
    for (const QMetaObject::Connection& connection : mConnections)
    {
        disconnect(connection);
    }

    mConnections.clear();
    QAbstractProxyModel::setSourceModel(source);
    if (source != nullptr)
    {
        mConnections.append(connect(source, &QAbstractItemModel::rowsInserted           , this, &LogFlatRowsModel::_onRowsInserted));
        mConnections.append(connect(source, &QAbstractItemModel::rowsAboutToBeRemoved   , this, &LogFlatRowsModel::_onRowsAboutToBeRemoved));
        mConnections.append(connect(source, &QAbstractItemModel::rowsRemoved            , this, &LogFlatRowsModel::_onRowsRemoved));
        mConnections.append(connect(source, &QAbstractItemModel::dataChanged            , this, &LogFlatRowsModel::_onDataChanged));
        mConnections.append(connect(source, &QAbstractItemModel::layoutAboutToBeChanged , this, &LogFlatRowsModel::_onLayoutAboutToBeChanged));
        mConnections.append(connect(source, &QAbstractItemModel::layoutChanged          , this, &LogFlatRowsModel::_onLayoutChanged));
        mConnections.append(connect(source, &QAbstractItemModel::rowsAboutToBeMoved     , this, &LogFlatRowsModel::_onLayoutAboutToBeChanged));
        mConnections.append(connect(source, &QAbstractItemModel::rowsMoved              , this, &LogFlatRowsModel::_onLayoutChanged));
        mConnections.append(connect(source, &QAbstractItemModel::modelAboutToBeReset    , this, [this]() { beginResetModel(); }));
        mConnections.append(connect(source, &QAbstractItemModel::modelReset             , this, [this]() { _rebuild(); endResetModel(); }));
        mConnections.append(connect(source, &QAbstractItemModel::headerDataChanged      , this, &QAbstractItemModel::headerDataChanged));
        mConnections.append(connect(source, &QAbstractItemModel::columnsAboutToBeInserted, this, [this](const QModelIndex& parent, int first, int last) {
                                if (parent.isValid() == false) beginInsertColumns(QModelIndex(), first, last); }));
        mConnections.append(connect(source, &QAbstractItemModel::columnsInserted        , this, [this](const QModelIndex& parent, int, int) {
                                if (parent.isValid() == false) endInsertColumns(); }));
        mConnections.append(connect(source, &QAbstractItemModel::columnsAboutToBeRemoved, this, [this](const QModelIndex& parent, int first, int last) {
                                if (parent.isValid() == false) beginRemoveColumns(QModelIndex(), first, last); }));
        mConnections.append(connect(source, &QAbstractItemModel::columnsRemoved         , this, [this](const QModelIndex& parent, int, int) {
                                if (parent.isValid() == false) endRemoveColumns(); }));
        mConnections.append(connect(source, &QAbstractItemModel::columnsAboutToBeMoved  , this, &LogFlatRowsModel::_onLayoutAboutToBeChanged));
        mConnections.append(connect(source, &QAbstractItemModel::columnsMoved           , this, &LogFlatRowsModel::_onLayoutChanged));
    }

    _rebuild();
    endResetModel();
}

QModelIndex LogFlatRowsModel::mapToSource(const QModelIndex& proxyIndex) const
{
    const QAbstractItemModel* source{ sourceModel() };
    if ((source == nullptr) || (proxyIndex.isValid() == false) || (proxyIndex.model() != this))
        return QModelIndex();

    const int row{ proxyIndex.row() };
    // The last row with children that starts at or before the row.
    int low{ 0 };
    int high{ static_cast<int>(mParents.size()) };
    while (low < high)
    {
        const int mid{ (low + high) / 2 };
        if (mParents[mid] + mBefore[mid] <= row)
            low = mid + 1;
        else
            high = mid;
    }

    if (low == 0)
        return source->index(row, proxyIndex.column());

    const int place{ low - 1 };
    const int top{ mParents[place] + mBefore[place] };
    if (row == top)
        return source->index(mParents[place], proxyIndex.column());
    else if (row - top <= mCounts[place])
        return source->index(row - top - 1, proxyIndex.column(), source->index(mParents[place], 0));
    else
        return source->index(row - mBefore[place + 1], proxyIndex.column());
}

QModelIndex LogFlatRowsModel::mapFromSource(const QModelIndex& sourceIndex) const
{
    if ((sourceIndex.isValid() == false) || (sourceIndex.model() != sourceModel()))
        return QModelIndex();

    const QModelIndex parent{ sourceIndex.parent() };
    if (parent.isValid() == false)
        return createIndex(_flatOf(sourceIndex.row()), sourceIndex.column());

    const int place{ _placeOf(parent.row()) };
    if ((place >= static_cast<int>(mParents.size())) || (mParents[place] != parent.row()) || (sourceIndex.row() >= mCounts[place]))
        return QModelIndex();

    return createIndex(parent.row() + mBefore[place] + 1 + sourceIndex.row(), sourceIndex.column());
}

QModelIndex LogFlatRowsModel::index(int row, int column, const QModelIndex& parent) const
{
    if (parent.isValid() || (row < 0) || (column < 0) || (row >= rowCount()) || (column >= columnCount()))
        return QModelIndex();

    return createIndex(row, column);
}

QModelIndex LogFlatRowsModel::parent(const QModelIndex& /*child*/) const
{
    return QModelIndex();
}

QModelIndex LogFlatRowsModel::sibling(int row, int column, const QModelIndex& idx) const
{
    return (idx.isValid() ? index(row, column) : QModelIndex());
}

int LogFlatRowsModel::rowCount(const QModelIndex& parent) const
{
    const QAbstractItemModel* source{ sourceModel() };
    return ((source == nullptr) || parent.isValid() ? 0 : source->rowCount() + mBefore.back());
}

int LogFlatRowsModel::columnCount(const QModelIndex& parent) const
{
    const QAbstractItemModel* source{ sourceModel() };
    return ((source == nullptr) || parent.isValid() ? 0 : source->columnCount());
}

bool LogFlatRowsModel::hasChildren(const QModelIndex& parent) const
{
    return ((parent.isValid() == false) && (rowCount() > 0));
}

void LogFlatRowsModel::_rebuild()
{
    mParents.clear();
    mCounts.clear();
    mBefore.assign(1, 0);

    QAbstractItemModel* source{ sourceModel() };
    const LoggingModelBase* logs{ mShown && (source != nullptr) ? logModel() : nullptr };
    if (logs == nullptr)
        return;

    std::vector<std::pair<int, int>> found;
    for (const uint32_t rowId : logs->getChildParents())
    {
        const int row{ _sourceRowOfId(rowId) };
        const int count{ row >= 0 ? source->rowCount(source->index(row, 0)) : 0 };
        if (count > 0)
        {
            found.emplace_back(row, count);
        }
    }

    std::sort(found.begin(), found.end());
    for (const auto& entry : found)
    {
        mParents.push_back(entry.first);
        mCounts.push_back(entry.second);
    }

    _sumFrom(0);
}

int LogFlatRowsModel::_placeOf(int sourceRow) const
{
    return static_cast<int>(std::distance(mParents.begin(), std::lower_bound(mParents.begin(), mParents.end(), sourceRow)));
}

int LogFlatRowsModel::_flatOf(int sourceRow) const
{
    return sourceRow + mBefore[static_cast<size_t>(_placeOf(sourceRow))];
}

int LogFlatRowsModel::_sourceRowOfId(uint32_t rowId) const
{
    const LoggingModelBase* logs{ logModel() };
    const int row{ logs != nullptr ? logs->findChildParentRow(rowId) : -1 };
    if (row < 0)
        return -1;

    // Up through the filters from the log model to the source of this model.
    std::vector<const QAbstractProxyModel*> chain;
    const QAbstractItemModel* model{ sourceModel() };
    while ((model != nullptr) && (model != logs))
    {
        const QAbstractProxyModel* proxy{ qobject_cast<const QAbstractProxyModel*>(model) };
        if (proxy == nullptr)
            return -1;

        chain.push_back(proxy);
        model = proxy->sourceModel();
    }

    QModelIndex index{ logs->index(row, 0) };
    for (auto pos = chain.rbegin(); (pos != chain.rend()) && index.isValid(); ++pos)
    {
        index = (*pos)->mapFromSource(index);
    }

    return (index.isValid() && (index.parent().isValid() == false) ? index.row() : -1);
}

void LogFlatRowsModel::_sumFrom(int place)
{
    const size_t count{ mParents.size() };
    mBefore.resize(count + 1);
    if (place == 0)
    {
        mBefore[0] = 0;
    }

    for (size_t i = static_cast<size_t>(place); i < count; ++i)
    {
        mBefore[i + 1] = mBefore[i] + mCounts[i];
    }
}

void LogFlatRowsModel::_onRowsInserted(const QModelIndex& parent, int first, int last)
{
    QAbstractItemModel* source{ sourceModel() };
    if (parent.isValid() == false)
    {
        const int added{ last - first + 1 };
        const int place{ _placeOf(first) };
        const int start{ first + mBefore[static_cast<size_t>(place)] };

        // The rows with children among the new ones, in order. The shorter list is walked.
        std::vector<std::pair<int, int>> found;
        const LoggingModelBase* logs{ mShown ? logModel() : nullptr };
        const int parents{ logs != nullptr ? logs->getChildParentCount() : 0 };
        if (parents > added)
        {
            for (int row = first; row <= last; ++row)
            {
                const QModelIndex at{ source->index(row, 0) };
                const uint32_t rowId{ at.data(LoggingModelBase::RowIdRole).toUInt() };
                const int count{ (rowId != 0u) && (logs->findChildParentRow(rowId) >= 0) ? source->rowCount(at) : 0 };
                if (count > 0)
                {
                    found.emplace_back(row, count);
                }
            }
        }
        else if (parents > 0)
        {
            for (const uint32_t rowId : logs->getChildParents())
            {
                const int row{ _sourceRowOfId(rowId) };
                const int count{ (row >= first) && (row <= last) ? source->rowCount(source->index(row, 0)) : 0 };
                if (count > 0)
                {
                    found.emplace_back(row, count);
                }
            }

            std::sort(found.begin(), found.end());
        }

        int children{ 0 };
        for (const auto& entry : found)
        {
            children += entry.second;
        }

        beginInsertRows(QModelIndex(), start, start + added + children - 1);
        for (size_t i = static_cast<size_t>(place); i < mParents.size(); ++i)
        {
            mParents[i] += added;
        }

        for (size_t i = 0; i < found.size(); ++i)
        {
            mParents.insert(mParents.begin() + place + static_cast<int>(i), found[i].first);
            mCounts.insert(mCounts.begin() + place + static_cast<int>(i), found[i].second);
        }

        _sumFrom(place);
        endInsertRows();
        return;
    }

    if ((mShown == false) || (parent.parent().isValid()))
        return;

    const int row{ parent.row() };
    const int place{ _placeOf(row) };
    const bool known{ (place < static_cast<int>(mParents.size())) && (mParents[place] == row) };
    const int old{ known ? mCounts[place] : 0 };
    const int count{ source->rowCount(parent) };
    if ((count - old != last - first + 1) || (first > old))
    {
        // Not a change the children shown so far can follow, so the list is read again.
        beginResetModel();
        _rebuild();
        endResetModel();
        return;
    }

    const int start{ row + mBefore[static_cast<size_t>(place)] + 1 + first };
    beginInsertRows(QModelIndex(), start, start + last - first);
    if (known)
    {
        mCounts[place] = count;
    }
    else
    {
        mParents.insert(mParents.begin() + place, row);
        mCounts.insert(mCounts.begin() + place, count);
    }

    _sumFrom(place);
    endInsertRows();
}

void LogFlatRowsModel::_onRowsAboutToBeRemoved(const QModelIndex& parent, int first, int last)
{
    mPending = false;
    if (parent.isValid() == false)
    {
        const int start{ _flatOf(first) };
        const int place{ _placeOf(last) };
        const bool owns{ (place < static_cast<int>(mParents.size())) && (mParents[place] == last) };
        const int end{ _flatOf(last) + (owns ? mCounts[place] : 0) };
        beginRemoveRows(QModelIndex(), start, end);
        mPending = true;
        return;
    }

    if (parent.parent().isValid())
        return;

    const int row{ parent.row() };
    const int place{ _placeOf(row) };
    if ((place >= static_cast<int>(mParents.size())) || (mParents[place] != row) || (last >= mCounts[place]))
        return;

    const int start{ row + mBefore[static_cast<size_t>(place)] + 1 };
    beginRemoveRows(QModelIndex(), start + first, start + last);
    mPending = true;
}

void LogFlatRowsModel::_onRowsRemoved(const QModelIndex& parent, int first, int last)
{
    if (mPending == false)
        return;

    mPending = false;
    const int removed{ last - first + 1 };
    if (parent.isValid() == false)
    {
        const int place{ _placeOf(first) };
        const int gone{ _placeOf(last + 1) - place };
        mParents.erase(mParents.begin() + place, mParents.begin() + place + gone);
        mCounts.erase(mCounts.begin() + place, mCounts.begin() + place + gone);
        for (size_t i = static_cast<size_t>(place); i < mParents.size(); ++i)
        {
            mParents[i] -= removed;
        }

        _sumFrom(place);
        endRemoveRows();
        return;
    }

    const int place{ _placeOf(parent.row()) };
    mCounts[place] -= removed;
    if (mCounts[place] <= 0)
    {
        mParents.erase(mParents.begin() + place);
        mCounts.erase(mCounts.begin() + place);
    }

    _sumFrom(place);
    endRemoveRows();
}

void LogFlatRowsModel::_onDataChanged(const QModelIndex& topLeft, const QModelIndex& bottomRight, const QList<int>& roles)
{
    if ((topLeft.isValid() == false) || (bottomRight.isValid() == false))
        return;

    if (topLeft.parent().isValid() == false)
    {
        emit dataChanged(createIndex(_flatOf(topLeft.row()), topLeft.column()), createIndex(_flatOf(bottomRight.row()), bottomRight.column()), roles);
        return;
    }

    const QModelIndex first{ mapFromSource(topLeft) };
    const QModelIndex last{ mapFromSource(bottomRight) };
    if (first.isValid() && last.isValid())
    {
        emit dataChanged(first, last, roles);
    }
}

void LogFlatRowsModel::_onLayoutAboutToBeChanged()
{
    emit layoutAboutToBeChanged();
    mLayoutProxy.clear();
    mLayoutSource.clear();
    mLayoutChild.clear();
    const QModelIndexList kept{ persistentIndexList() };
    for (const QModelIndex& index : kept)
    {
        const QModelIndex source{ mapToSource(index) };
        mLayoutProxy.append(QPersistentModelIndex(index));
        mLayoutSource.append(QPersistentModelIndex(source));
        mLayoutChild.append(source.parent().isValid());
    }
}

void LogFlatRowsModel::_onLayoutChanged()
{
    _rebuild();
    QModelIndexList from;
    QModelIndexList to;
    for (qsizetype i = 0; i < mLayoutProxy.size(); ++i)
    {
        // A child row whose log row the filter hides has no parent any more and is gone with it.
        const QModelIndex source(mLayoutSource[i]);
        from.append(mLayoutProxy[i]);
        to.append(mLayoutChild[i] && (source.parent().isValid() == false) ? QModelIndex() : mapFromSource(source));
    }

    changePersistentIndexList(from, to);
    mLayoutProxy.clear();
    mLayoutSource.clear();
    mLayoutChild.clear();
    emit layoutChanged();
}
