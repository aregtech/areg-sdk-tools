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
#include "lusan/model/log/LoggingModelBase.hpp"

#include "lusan/data/log/ScopeNodes.hpp"
#include "lusan/model/log/IELogColumn.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/common/NELogPalette.hpp"
#include "lusan/common/NETimeUnits.hpp"
#include "lusan/ext/LusanExtensions.hpp"
#include "lusan/model/log/LogIconFactory.hpp"
#include "lusan/model/log/ScopeLogViewerFilter.hpp"
#include "areg/base/DateTime.hpp"

#include <QAbstractProxyModel>
#include <QBrush>
#include <QColor>
#include <QDateTime>
#include <QIcon>
#include <QSize>

#include <algorithm>
#include <cstring>
#include <iterator>
#include <unordered_map>
#include <utility>

const QStringList& LoggingModelBase::getHeaderList()
{
    static QStringList _headers
    {
          tr("Priority")
        , tr("Time")
        , tr("Received")
        , tr("Duration")
        , tr("Source")
        , tr("Source ID")
        , tr("Thread")
        , tr("Thread ID")
        , tr("Scope ID")
        , tr("Message")
        , QString()
    };

    return _headers;
}

const QList<int>& LoggingModelBase::getHeaderWidths()
{
    // One entry per column, in the order of eColumn.
    static QList<int>  _widths{ 70, 110, 110, 80, 150, 80, 130, 90, 80, 420, LoggingModelBase::RailWidth };
    return _widths;
}

namespace
{
    //! The columns of an extension, in the order they were added. The id of a column is
    //! LogColumnExtensionFirst plus its place in this list.
    std::vector<IELogColumn*>& _extensionColumns()
    {
        static std::vector<IELogColumn*> _columns;
        return _columns;
    }

    //! The order a column is placed in. An extension column follows the column it is placed
    //! after, and two of them following the same column keep the order they were added in.
    int64_t _orderOf(LoggingModelBase::eColumn column)
    {
        constexpr int64_t step{ 1024 };
        const IELogColumn* added{ LoggingModelBase::getExtensionColumn(column) };
        if (added == nullptr)
            return static_cast<int64_t>(column) * step;

        const LoggingModelBase::eColumn after{ added->placedAfter() };
        const int64_t base{ (after == LoggingModelBase::eColumn::LogColumnRail) || LoggingModelBase::isExtensionColumn(after)
                          ? -step : static_cast<int64_t>(after) * step };
        return base + 1 + (static_cast<int64_t>(column) - static_cast<int64_t>(LoggingModelBase::eColumn::LogColumnExtensionFirst));
    }
}

QList<LoggingModelBase::eColumn> LoggingModelBase::getDefaultColumns()
{
    static const QList<LoggingModelBase::eColumn>   _columnIds
    {
          eColumn::LogColumnRail
        , eColumn::LogColumnSourceId
        , eColumn::LogColumnPriority
        , eColumn::LogColumnThreadId
        , eColumn::LogColumnTimestamp
        , eColumn::LogColumnMessage
    };

    QList<LoggingModelBase::eColumn> result{ _columnIds };
    const std::vector<IELogColumn*>& added{ _extensionColumns() };
    for (int i = 0; i < static_cast<int>(added.size()); ++i)
    {
        if (added[i]->isShownByDefault())
        {
            const eColumn column{ static_cast<eColumn>(static_cast<int>(eColumn::LogColumnExtensionFirst) + i) };
            result.insert(LoggingModelBase::placeOfColumn(result, column), column);
        }
    }

    return result;
}

QList<LoggingModelBase::eColumn> LoggingModelBase::allColumns()
{
    const int added{ static_cast<int>(_extensionColumns().size()) };
    QList<LoggingModelBase::eColumn> result;
    result.reserve(static_cast<int>(eColumn::LogColumnCount) + added);
    for (int i = 0; i < static_cast<int>(eColumn::LogColumnCount); ++i)
    {
        result.append(static_cast<eColumn>(i));
    }

    for (int i = 0; i < added; ++i)
    {
        result.append(static_cast<eColumn>(static_cast<int>(eColumn::LogColumnExtensionFirst) + i));
    }

    return result;
}

QString LoggingModelBase::getColumnTitle(LoggingModelBase::eColumn column)
{
    const IELogColumn* added{ getExtensionColumn(column) };
    if (added != nullptr)
        return added->columnTitle();

    const int index{ static_cast<int>(column) };
    const QStringList& names{ getHeaderList() };
    return ((index >= 0) && (index < static_cast<int>(names.size()))) ? names.at(index) : QString();
}

QString LoggingModelBase::getColumnName(LoggingModelBase::eColumn column)
{
    const IELogColumn* added{ getExtensionColumn(column) };
    return (added != nullptr) ? added->columnName() : getColumnTitle(column);
}

int LoggingModelBase::getColumnWidth(LoggingModelBase::eColumn column)
{
    const IELogColumn* added{ getExtensionColumn(column) };
    if (added != nullptr)
        return added->columnWidth();

    const int index{ static_cast<int>(column) };
    const QList<int>& widths{ getHeaderWidths() };
    return ((index >= 0) && (index < static_cast<int>(widths.size()))) ? widths.at(index) : 0;
}

LoggingModelBase::eColumn LoggingModelBase::addExtensionColumn(IELogColumn& column)
{
    const QString key{ column.columnKey() };
    if (key.isEmpty() || (getColumnByKey(key) != eColumn::LogColumnInvalid))
        return eColumn::LogColumnInvalid;

    std::vector<IELogColumn*>& added{ _extensionColumns() };
    added.push_back(&column);
    return static_cast<eColumn>(static_cast<int>(eColumn::LogColumnExtensionFirst) + static_cast<int>(added.size()) - 1);
}

int LoggingModelBase::extensionColumnCount()
{
    return static_cast<int>(_extensionColumns().size());
}

void LoggingModelBase::clearExtensionColumns()
{
    _extensionColumns().clear();
}

IELogColumn* LoggingModelBase::getExtensionColumn(LoggingModelBase::eColumn column)
{
    const int index{ static_cast<int>(column) - static_cast<int>(eColumn::LogColumnExtensionFirst) };
    const std::vector<IELogColumn*>& added{ _extensionColumns() };
    return ((index >= 0) && (index < static_cast<int>(added.size()))) ? added[index] : nullptr;
}

QModelIndex LoggingModelBase::toLogModelIndex(const QModelIndex& index)
{
    QModelIndex result{ index };
    while (result.isValid() && (qobject_cast<const LoggingModelBase*>(result.model()) == nullptr))
    {
        const QAbstractProxyModel* proxy{ qobject_cast<const QAbstractProxyModel*>(result.model()) };
        result = (proxy != nullptr) ? proxy->mapToSource(result) : QModelIndex();
    }

    return result;
}

namespace
{
    //! The stored name of every column. A saved setting is keyed by these, so they are fixed
    //! and never translated.
    const struct { LoggingModelBase::eColumn column; const char* key; } _columnKeys[]
    {
          { LoggingModelBase::eColumn::LogColumnPriority    , "priority"  }
        , { LoggingModelBase::eColumn::LogColumnTimestamp   , "timestamp" }
        , { LoggingModelBase::eColumn::LogColumnTimeReceived, "received"  }
        , { LoggingModelBase::eColumn::LogColumnTimeDuration, "duration"  }
        , { LoggingModelBase::eColumn::LogColumnSource      , "source"    }
        , { LoggingModelBase::eColumn::LogColumnSourceId    , "sourceId"  }
        , { LoggingModelBase::eColumn::LogColumnThread      , "thread"    }
        , { LoggingModelBase::eColumn::LogColumnThreadId    , "threadId"  }
        , { LoggingModelBase::eColumn::LogColumnScopeId     , "scopeId"   }
        , { LoggingModelBase::eColumn::LogColumnMessage     , "message"   }
        , { LoggingModelBase::eColumn::LogColumnRail        , "rail"      }
    };
}

QString LoggingModelBase::getColumnKey(LoggingModelBase::eColumn column)
{
    for (const auto& entry : _columnKeys)
    {
        if (entry.column == column)
            return QString::fromLatin1(entry.key);
    }

    const IELogColumn* added{ getExtensionColumn(column) };
    return (added != nullptr) ? added->columnKey() : QString();
}

LoggingModelBase::eColumn LoggingModelBase::getColumnByKey(const QString& key)
{
    for (const auto& entry : _columnKeys)
    {
        if (key == QLatin1String(entry.key))
            return entry.column;
    }

    const std::vector<IELogColumn*>& added{ _extensionColumns() };
    for (int i = 0; i < static_cast<int>(added.size()); ++i)
    {
        if (added[i]->columnKey() == key)
            return static_cast<eColumn>(static_cast<int>(eColumn::LogColumnExtensionFirst) + i);
    }

    return LoggingModelBase::eColumn::LogColumnInvalid;
}

bool LoggingModelBase::isPinnedColumn(LoggingModelBase::eColumn column)
{
    return (column == LoggingModelBase::eColumn::LogColumnRail)
        || (column == LoggingModelBase::eColumn::LogColumnMessage);
}

QList<LoggingModelBase::eColumn> LoggingModelBase::shapeColumns(const QList<LoggingModelBase::eColumn>& columns)
{
    QList<LoggingModelBase::eColumn> result;
    result.reserve(columns.size() + 2);
    result.append(LoggingModelBase::eColumn::LogColumnRail);

    for (LoggingModelBase::eColumn column : columns)
    {
        const int index{ static_cast<int>(column) };
        const bool known{ (index >= 0) && (index < static_cast<int>(LoggingModelBase::eColumn::LogColumnCount)) };
        if ((known == false) && (LoggingModelBase::getExtensionColumn(column) == nullptr))
            continue;
        else if (LoggingModelBase::isPinnedColumn(column) || result.contains(column))
            continue;

        result.append(column);
    }

    result.append(LoggingModelBase::eColumn::LogColumnMessage);
    return (result.size() > 2 ? result : LoggingModelBase::getDefaultColumns());
}

QList<LoggingModelBase::eColumn> LoggingModelBase::withNewColumns(const QList<LoggingModelBase::eColumn>& shown, const QStringList& named)
{
    QList<LoggingModelBase::eColumn> result{ shown };
    for (const LoggingModelBase::eColumn column : getDefaultColumns())
    {
        if ((result.contains(column) == false) && (named.contains(getColumnKey(column)) == false))
        {
            result.insert(placeOfColumn(result, column), column);
        }
    }

    return result;
}

int LoggingModelBase::placeOfColumn(const QList<LoggingModelBase::eColumn>& active, LoggingModelBase::eColumn column)
{
    // The rail opens the table and the message closes it, whatever the reader dragged.
    if (column == LoggingModelBase::eColumn::LogColumnRail)
        return 0;

    int place{ active.contains(LoggingModelBase::eColumn::LogColumnRail) ? 1 : 0 };
    for (int i = 0; i < active.size(); ++i)
    {
        const LoggingModelBase::eColumn shown{ active.at(i) };
        if (LoggingModelBase::isPinnedColumn(shown))
            continue;
        else if (_orderOf(shown) < _orderOf(column))
            place = i + 1;
    }

    const int last{ static_cast<int>(active.indexOf(LoggingModelBase::eColumn::LogColumnMessage)) };
    return ((last >= 0) && (place > last)) ? last : place;
}

const QString & LoggingModelBase::getFileExtension()
{
    static QString _fileExtension = QStringLiteral("sqlog");
    return _fileExtension;
}

LoggingModelBase::LoggingModelBase(LoggingModelBase::eLogging logsType, QObject* parent)
    : TableModelBase (parent)
    , mDatabase     ( )
    , mStatement    (mDatabase.database())
    , mLoggingType  (logsType)
    , mActiveColumns(getDefaultColumns())
    , mRootList     ( )
    , mLogs         ( )
    , mRowIds       ( )
    , mInstances    ( )
    , mSelectedScope( )
    , mSelectedLog  ( )
    , mScopes       ( )
    , mLogChunk     (-1)
    , mLogCount     (0)
    , mTotalLogCount(0)
    , mWindowStart  (0)
    , mLoadGeneration(0)
    , mReadThread   (static_cast<areg::ThreadConsumer &>(self()), "_LogReadingThread_")
    , mQuitThread   (false)
    , mScopeFilter  (nullptr)
    , mRefused      ( )
    , mMarkers      ( )
    , mChildRows    ( )
    , mChildCounts  ( )
    , mParentRows   ( )
    , mParentRowsValid(false)
{
    // The rows of log rows with children are found again after the rows moved. Rows added at
    // the end move nothing, so only they are looked at.
    connect(this, &QAbstractItemModel::rowsInserted, this, [this](const QModelIndex& parent, int first, int last) {
                if (parent.isValid() || mChildCounts.isEmpty() || (mParentRowsValid == false))
                    return;

                if (last + 1 != static_cast<int>(mLogCount))
                {
                    mParentRowsValid = false;
                    return;
                }

                for (int row = first; row <= last; ++row)
                {
                    const uint32_t rowId{ getRowId(row) };
                    if (mChildCounts.contains(rowId))
                    {
                        mParentRows.insert(rowId, row);
                    }
                }
            });
    connect(this, &QAbstractItemModel::rowsRemoved  , this, [this](const QModelIndex& parent, int, int) { if (parent.isValid() == false) mParentRowsValid = false; });
    connect(this, &QAbstractItemModel::modelReset   , this, [this]() {
                // Nothing has seen the new rows yet, so the counts are read again without a signal.
                mParentRowsValid = false;
                mChildCounts.clear();
                for (const IELogChildRows* rows : mChildRows)
                {
                    for (const uint32_t parent : rows->parentRows())
                    {
                        const int count{ parent != 0u ? rows->childRowCount(parent) : 0 };
                        if (count > 0)
                        {
                            mChildCounts[parent] += count;
                        }
                    }
                }
            });
    connect(this, &QAbstractItemModel::layoutChanged, this, [this]() { mParentRowsValid = false; });
}

LoggingModelBase::~LoggingModelBase()
{
    // The reading thread works on the database and the statement of this object, stop it first.
    _quitThread();
    _cleanNodes();
}

QVariant LoggingModelBase::headerData(int section, Qt::Orientation orientation, int role) const
{
    if ((orientation == Qt::Orientation::Vertical) || (section < 0) || (section >= static_cast<int>(mActiveColumns.size())))
        return QVariant();
    
    switch (static_cast<Qt::ItemDataRole>(role))
    {
    case Qt::ItemDataRole::DisplayRole:
        return QVariant(getHeaderName(section));
        
    case Qt::ItemDataRole::UserRole:
        return QVariant(static_cast<int>(mActiveColumns.at(section)));
    
    case Qt::ItemDataRole::SizeHintRole:
    {
        const int width{ getColumnWidth(mActiveColumns.at(section)) };
        return (width > 0 ? QVariant(QSize(width, 28)) : QVariant());
    }

    case Qt::ItemDataRole::ToolTipRole:
    {
        const eColumn col{ mActiveColumns.at(section) };
        return (isExtensionColumn(col) ? QVariant(getColumnName(col)) : QVariant());
    }
    
    default:
        return QVariant();
    }
}

int LoggingModelBase::rowCount(const QModelIndex& parent) const
{
    // Only the entries the model actually holds are addressable. Reporting the number of
    // rows the database has would hand out indexes that data() cannot answer.
    if (parent.isValid() == false)
        return static_cast<int>(mLogCount);

    if (mChildCounts.isEmpty() || isChildRow(parent) || (parent.column() != 0) || (parent.row() >= static_cast<int>(mLogCount)))
        return 0;

    return mChildCounts.value(getRowId(parent.row()), 0);
}

QModelIndex LoggingModelBase::index(int row, int column, const QModelIndex& parent) const
{
    if ((row < 0) || (column < 0) || (column >= static_cast<int>(mActiveColumns.size())))
        return QModelIndex();

    if (parent.isValid() == false)
        return (row < static_cast<int>(mLogCount) ? createIndex(row, column) : QModelIndex());

    if (isChildRow(parent) || (parent.column() != 0) || (parent.row() >= static_cast<int>(mLogCount)))
        return QModelIndex();

    const uint32_t rowId{ getRowId(parent.row()) };
    return (row < mChildCounts.value(rowId, 0) ? createIndex(row, column, static_cast<quintptr>(rowId)) : QModelIndex());
}

QModelIndex LoggingModelBase::parent(const QModelIndex& child) const
{
    if (isChildRow(child) == false)
        return QModelIndex();

    const int row{ _parentRowOf(static_cast<uint32_t>(child.internalId())) };
    return (row >= 0 ? createIndex(row, 0) : QModelIndex());
}

QModelIndex LoggingModelBase::sibling(int row, int column, const QModelIndex& index) const
{
    if (isChildRow(index) == false)
        return LoggingModelBase::index(row, column);

    return LoggingModelBase::index(row, column, parent(index));
}

bool LoggingModelBase::hasChildren(const QModelIndex& parent) const
{
    return (rowCount(parent) > 0);
}

Qt::ItemFlags LoggingModelBase::flags(const QModelIndex& index) const
{
    if (index.isValid() == false)
        return Qt::ItemFlag::NoItemFlags;

    const Qt::ItemFlags result{ Qt::ItemFlag::ItemIsEnabled | Qt::ItemFlag::ItemIsSelectable };
    return (isChildRow(index) ? result | Qt::ItemFlag::ItemNeverHasChildren : result);
}

int LoggingModelBase::columnCount(const QModelIndex& parent) const
{
    return static_cast<int>(mActiveColumns.size());
}

bool LoggingModelBase::insertRows(int row, int count, const QModelIndex& parent)
{
    Q_UNUSED(row)
    Q_UNUSED(count)
    Q_UNUSED(parent)
    return false;
}

bool LoggingModelBase::insertColumns(int column, int count, const QModelIndex& parent)
{
    Q_UNUSED(column)
    Q_UNUSED(count)
    Q_UNUSED(parent)
    return false;
}

bool LoggingModelBase::removeRows(int row, int count, const QModelIndex& parent)
{
    Q_UNUSED(row)
    Q_UNUSED(count)
    Q_UNUSED(parent)
    return false;
}

bool LoggingModelBase::removeColumns(int column, int count, const QModelIndex& parent)
{
    Q_UNUSED(column)
    Q_UNUSED(count)
    Q_UNUSED(parent)
    return false;
}

QVariant LoggingModelBase::data(const QModelIndex& index, int role) const
{
    if ((index.isValid() == false) || mLogs.empty())
        return QVariant();
    else if (isChildRow(index))
        return _childData(index, role);

    int row = index.row();
    int col = index.column();

    if ((row < 0) || (row >= static_cast<int>(mLogCount)))
        return QVariant();

    if ((col < 0) || (col >= static_cast<int>(mActiveColumns.size())))
        return QVariant();
    
    const areg::SharedBuffer & logData {mLogs[row]};
    Q_ASSERT(logData.is_valid());
    const areg::LogEntry* logMessage = reinterpret_cast<const areg::LogEntry*>(logData.buffer());
    if (logMessage == nullptr)
        return QVariant();
    
    if (role == LoggingModelBase::AnalyzedRole)
        return QVariant((mScopeFilter != nullptr) && mScopeFilter->filterExactMatch(index));
    else if (role == LoggingModelBase::DayChangeRole)
        return QVariant(isDayChange(row));
    else if (role == LoggingModelBase::RowIdRole)
        return QVariant(getRowId(row));
    else if (role == LoggingModelBase::MarkerRole)
    {
        const std::vector<LogMarker>* markers{ getMarkers(getRowId(row)) };
        if (markers != nullptr)
            return QVariant(static_cast<int>(getMarkerLevel(*markers)));

        const int level{ mChildCounts.isEmpty() ? -1 : _childMarkerLevel(getRowId(row)) };
        return (level >= 0 ? QVariant(level) : QVariant());
    }
    else if (role == LoggingModelBase::ChildIdRole)
        return QVariant();

    eColumn column = mActiveColumns.at(col);
    if (isExtensionColumn(column) && (role != Qt::ItemDataRole::UserRole))
    {
        const IELogColumn* added{ getExtensionColumn(column) };
        const QVariant value{ added != nullptr ? added->cellData(*this, row, getRowId(row), role) : QVariant() };
        if (value.isValid() || (role == Qt::ItemDataRole::DisplayRole) || (role == Qt::ItemDataRole::ToolTipRole) || (role == Qt::ItemDataRole::DecorationRole))
            return value;
    }

    switch (static_cast<Qt::ItemDataRole>(role))
    {
    case Qt::DisplayRole:
        if ((column == eColumn::LogColumnTimestamp) || (column == eColumn::LogColumnTimeReceived))
            return getTimeDisplay(row, logMessage, column);

        return getDisplayData(logMessage, column);
        
    case Qt::BackgroundRole:
        return getBackgroundData(logMessage, column);
        
    case Qt::ForegroundRole:
        return getForegroundData(logMessage, column);
        
    case Qt::DecorationRole:
        return getDecorationData(logMessage, column);

        
    case Qt::ToolTipRole:
        if ((column == eColumn::LogColumnRail) && (mMarkers.isEmpty() == false))
        {
            const QString markers{ getMarkersText(getRowId(row)) };
            if (markers.isEmpty() == false)
                return getTooltipData(logMessage, column) + QStringLiteral("\n\n") + markers;
        }
        else if ((column == eColumn::LogColumnRail) && (mChildCounts.isEmpty() == false))
        {
            const QString children{ _childRowsText(getRowId(row)) };
            if (children.isEmpty() == false)
                return getTooltipData(logMessage, column) + QStringLiteral("\n\n") + children;
        }

        return getTooltipData(logMessage, column);

    case Qt::TextAlignmentRole:
        return getAlignmentData(column);
        
    case Qt::UserRole:
        return QVariant::fromValue(logMessage);
        
    default:
        return QVariant();
    }
}

void LoggingModelBase::readMarkers()
{
    mMarkers.clear();
    if (LusanExtensions::showsLogMarkers())
        return;

    std::vector<LogMarker> markers;
    mDatabase.read_markers(markers);
    for (LogMarker& marker : markers)
    {
        if (areg::logger::LogSqliteDatabase::is_marker_level(marker.level))
        {
            mMarkers[marker.masterId].push_back(std::move(marker));
        }
    }
}

int LoggingModelBase::findRowOfId(uint32_t rowId) const
{
    if (rowId == 0u)
        return -1;

    const auto pos{ std::find(mRowIds.begin(), mRowIds.end(), rowId) };
    return (pos != mRowIds.end() ? static_cast<int>(std::distance(mRowIds.begin(), pos)) : -1);
}

const std::vector<LoggingModelBase::LogMarker>* LoggingModelBase::getMarkers(uint32_t rowId) const
{
    const auto pos{ mMarkers.constFind(rowId) };
    return (pos != mMarkers.constEnd() ? &pos.value() : nullptr);
}

QString LoggingModelBase::getMarkersText(uint32_t rowId) const
{
    const std::vector<LogMarker>* markers{ getMarkers(rowId) };
    if (markers == nullptr)
        return QString();

    const QString separator{ QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") };
    QStringList blocks;
    for (const LogMarker& marker : *markers)
    {
        QStringList head{ QString(QChar(0x2691)) + QChar(' ') + getMarkerName(marker.level) };
        if (marker.author.is_empty() == false)
        {
            head.append(QString::fromUtf8(marker.author.as_string()));
        }

        head.append(QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(marker.timeSet / 1000)).toString(QStringLiteral("yyyy-MM-dd HH:mm")));
        if (marker.editor.is_empty() == false)
        {
            head.append(tr("edited by %1").arg(QString::fromUtf8(marker.editor.as_string())));
        }

        QString block{ head.join(separator) };
        if (marker.note.is_empty() == false)
        {
            block += QChar('\n') + QString::fromUtf8(marker.note.as_string());
        }

        blocks.append(block);
    }

    return blocks.join(QStringLiteral("\n\n"));
}

QString LoggingModelBase::getMarkerName(areg::LogPriority level)
{
    switch (level)
    {
    case areg::LogPriority::PrioMarkerError:
        return tr("Error");
    case areg::LogPriority::PrioMarkerWarning:
        return tr("Warning");
    case areg::LogPriority::PrioMarkerInfo:
        return tr("Info");
    default:
        return tr("Bookmark");
    }
}

areg::LogPriority LoggingModelBase::getMarkerLevel(const std::vector<LogMarker>& markers)
{
    constexpr areg::LogPriority order[]{ areg::LogPriority::PrioMarkerError, areg::LogPriority::PrioMarkerWarning, areg::LogPriority::PrioMarkerInfo };
    for (const areg::LogPriority level : order)
    {
        if (std::any_of(markers.begin(), markers.end(), [level](const LogMarker& marker) { return marker.level == level; }))
            return level;
    }

    return areg::LogPriority::PrioMarker;
}

void LoggingModelBase::addChildRows(IELogChildRows& rows)
{
    if (mChildRows.contains(&rows))
        return;

    mChildRows.append(&rows);
    refreshChildRows();
}

void LoggingModelBase::removeChildRows(IELogChildRows& rows)
{
    if (mChildRows.removeOne(&rows))
    {
        refreshChildRows();
    }
}

void LoggingModelBase::refreshChildRows(uint32_t rowId)
{
    if (rowId != 0u)
    {
        int count{ 0 };
        for (const IELogChildRows* rows : mChildRows)
        {
            count += rows->childRowCount(rowId);
        }

        _setChildCount(rowId, count);
        return;
    }

    QHash<uint32_t, int> counts;
    for (const IELogChildRows* rows : mChildRows)
    {
        for (const uint32_t parent : rows->parentRows())
        {
            const int count{ rows->childRowCount(parent) };
            if ((parent != 0u) && (count > 0))
            {
                counts[parent] += count;
            }
        }
    }

    const QList<uint32_t> before{ mChildCounts.keys() };
    for (const uint32_t parent : before)
    {
        if (counts.contains(parent) == false)
        {
            _setChildCount(parent, 0);
        }
    }

    for (auto pos = counts.constBegin(); pos != counts.constEnd(); ++pos)
    {
        _setChildCount(pos.key(), pos.value());
    }
}

QList<uint32_t> LoggingModelBase::getChildParents() const
{
    return mChildCounts.keys();
}

int LoggingModelBase::findChildParentRow(uint32_t rowId) const
{
    return _parentRowOf(rowId);
}

int LoggingModelBase::_parentRowOf(uint32_t rowId) const
{
    if (mChildCounts.contains(rowId) == false)
        return -1;

    if (mParentRowsValid == false)
    {
        mParentRows.clear();
        const int total{ static_cast<int>(mChildCounts.size()) };
        const int count{ static_cast<int>(std::min<size_t>(mRowIds.size(), mLogCount)) };
        for (int row = 0; (row < count) && (mParentRows.size() < total); ++row)
        {
            const uint32_t id{ mRowIds[static_cast<size_t>(row)] };
            if ((id != 0u) && mChildCounts.contains(id))
            {
                mParentRows.insert(id, row);
            }
        }

        mParentRowsValid = true;
    }

    return mParentRows.value(rowId, -1);
}

void LoggingModelBase::_setChildCount(uint32_t rowId, int count)
{
    const int old{ mChildCounts.value(rowId, 0) };
    const int row{ old > 0 ? _parentRowOf(rowId) : findRowOfId(rowId) };
    if (row < 0)
    {
        // The row is not loaded, so no view knows about it.
        if (count > 0)
            mChildCounts.insert(rowId, count);
        else
            mChildCounts.remove(rowId);
        return;
    }

    const QModelIndex parent{ index(row, 0) };
    if (count < old)
    {
        beginRemoveRows(parent, count, old - 1);
        if (count > 0)
            mChildCounts.insert(rowId, count);
        else
            mChildCounts.remove(rowId);
        if ((count == 0) && mParentRowsValid)
            mParentRows.remove(rowId);
        endRemoveRows();
    }
    else if (count > old)
    {
        beginInsertRows(parent, old, count - 1);
        mChildCounts.insert(rowId, count);
        if (mParentRowsValid)
            mParentRows.insert(rowId, row);
        endInsertRows();
    }

    const int last{ static_cast<int>(mActiveColumns.size()) - 1 };
    const int kept{ std::min(old, count) };
    if ((kept > 0) && (last >= 0))
    {
        emit dataChanged(index(0, 0, parent), index(kept - 1, last, parent));
    }

    if (last >= 0)
    {
        emit dataChanged(parent, index(row, last));
    }
}

QVariant LoggingModelBase::_childData(const QModelIndex& index, int role) const
{
    const uint32_t rowId{ static_cast<uint32_t>(index.internalId()) };
    const int col{ index.column() };
    if ((col < 0) || (col >= static_cast<int>(mActiveColumns.size())))
        return QVariant();

    if (role == LoggingModelBase::RowIdRole)
        return QVariant(rowId);
    else if ((role == LoggingModelBase::AnalyzedRole) || (role == LoggingModelBase::DayChangeRole))
        return QVariant(false);
    else if ((role == LoggingModelBase::MarkerRole) || (role == Qt::ItemDataRole::UserRole))
        return QVariant();

    const eColumn column{ mActiveColumns.at(col) };
    if (role == Qt::ItemDataRole::TextAlignmentRole)
        return getAlignmentData(column);

    int place{ index.row() };
    const IELogChildRows* owner{ nullptr };
    for (const IELogChildRows* rows : mChildRows)
    {
        const int count{ rows->childRowCount(rowId) };
        if (place < count)
        {
            owner = rows;
            break;
        }

        place -= count;
    }

    if (owner == nullptr)
        return QVariant();

    if (role == LoggingModelBase::CopyTextRole)
    {
        const QString text{ owner->childRowCopyText(rowId, place) };
        return (text.isEmpty() ? QVariant() : QVariant(text));
    }

    const IELogChildRows::sChildRow child{ owner->childRow(rowId, place) };
    switch (role)
    {
    case LoggingModelBase::ChildIdRole:
        return QVariant(child.id);

    case LoggingModelBase::SearchTextRole:
        return QVariant(child.text);

    case Qt::ItemDataRole::DisplayRole:
        if (column == eColumn::LogColumnPriority)
            return child.type;
        else if (column == eColumn::LogColumnMessage)
            return child.text;
        else if ((column == eColumn::LogColumnTimestamp) && (child.time != 0))
            return QDateTime::fromMSecsSinceEpoch(static_cast<qint64>(child.time / 1000)).toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"));
        return QVariant();

    case Qt::ItemDataRole::ToolTipRole:
        return (child.toolTip.isEmpty() ? QVariant() : QVariant(child.toolTip));

    case Qt::ItemDataRole::AccessibleTextRole:
        if (child.accessibleText.isEmpty() || ((column != eColumn::LogColumnPriority) && (column != eColumn::LogColumnMessage)))
            return QVariant();
        return child.accessibleText;

    case Qt::ItemDataRole::DecorationRole:
        return ((column == eColumn::LogColumnPriority) && (child.icon.isNull() == false) ? QVariant(child.icon) : QVariant());

    case Qt::ItemDataRole::ForegroundRole:
        return ((column == eColumn::LogColumnPriority) && child.color.isValid() ? QVariant(QBrush(child.color)) : QVariant());

    case Qt::ItemDataRole::BackgroundRole:
        return (child.background.isValid() ? QVariant(QBrush(child.background)) : QVariant());

    default:
        return QVariant();
    }
}

int LoggingModelBase::_childMarkerLevel(uint32_t rowId) const
{
    const int count{ mChildCounts.value(rowId, 0) };
    if (count == 0)
        return -1;

    constexpr areg::LogPriority order[]{ areg::LogPriority::PrioMarker, areg::LogPriority::PrioMarkerInfo, areg::LogPriority::PrioMarkerWarning, areg::LogPriority::PrioMarkerError };
    int rank{ -1 };
    for (const IELogChildRows* rows : mChildRows)
    {
        const int own{ rows->childRowCount(rowId) };
        for (int i = 0; i < own; ++i)
        {
            const areg::LogPriority priority{ rows->childRow(rowId, i).priority };
            const auto pos{ std::find(std::begin(order), std::end(order), priority) };
            if (pos != std::end(order))
            {
                rank = std::max(rank, static_cast<int>(std::distance(std::begin(order), pos)));
            }
        }
    }

    return (rank >= 0 ? static_cast<int>(order[rank]) : -1);
}

QString LoggingModelBase::_childRowsText(uint32_t rowId) const
{
    if (mChildCounts.contains(rowId) == false)
        return QString();

    const QString separator{ QStringLiteral(" ") + QChar(0x00B7) + QStringLiteral(" ") };
    QStringList lines;
    for (const IELogChildRows* rows : mChildRows)
    {
        const int own{ rows->childRowCount(rowId) };
        for (int i = 0; i < own; ++i)
        {
            const IELogChildRows::sChildRow child{ rows->childRow(rowId, i) };
            lines.append(child.toolTip.isEmpty() ? (child.text.isEmpty() ? child.type : child.type + separator + child.text) : child.toolTip);
        }
    }

    return lines.join(QStringLiteral("\n"));
}

QString LoggingModelBase::getCellData(const areg::LogEntry* logMessage, eColumn column) const
{
    return (logMessage != nullptr) ? getDisplayData(logMessage, column) : QString();
}

QString LoggingModelBase::getScopeName(ITEM_ID target, uint32_t scopeId) const
{
    const auto entry{ mScopes.find(target) };
    if (entry == mScopes.end())
        return QString();

    for (const areg::ScopeEntry& scope : entry->second)
    {
        if (scope.scopeId == scopeId)
            return QString(scope.scopeName.as_string());
    }

    return QString();
}

QString LoggingModelBase::getHeaderName(int colIndex) const
{
    if ((colIndex >= 0) && (colIndex < mActiveColumns.size()))
    {
        return getColumnTitle(mActiveColumns.at(colIndex));
    }
    else
    {
        return QString();
    }
}

void LoggingModelBase::addColumn(LoggingModelBase::eColumn col, int pos /*= -1*/)
{
    if (mActiveColumns.contains(col) == false)
    {
        pos = (pos >= 0) && (pos < static_cast<int>(mActiveColumns.size()))
                ? pos
                : LoggingModelBase::placeOfColumn(mActiveColumns, col);
        beginInsertColumns(QModelIndex(), pos, pos);
        mActiveColumns.insert(pos, col);
        endInsertColumns();
    }
}

void LoggingModelBase::removeColumn(LoggingModelBase::eColumn col)
{
    if (LoggingModelBase::isPinnedColumn(col))
        return;

    int found = findColumn(col);
    if (found >= 0)
    {
        Q_ASSERT(found < static_cast<int>(mActiveColumns.size()));
        beginRemoveColumns(QModelIndex(), found, found);
        mActiveColumns.remove(found, 1);
        endRemoveColumns();
    }
}

void LoggingModelBase::setActiveColumns(const QList<LoggingModelBase::eColumn>& columns)
{
    const QList<LoggingModelBase::eColumn> cols{ columns.empty() ? getDefaultColumns()
                                                                 : LoggingModelBase::shapeColumns(columns) };

    beginResetModel();
    mActiveColumns = cols;
    endResetModel();
}

void LoggingModelBase::refresh()
{
    beginResetModel();
    endResetModel();
}

void LoggingModelBase::setupModel()
{
}

void LoggingModelBase::releaseModel()
{
}

void LoggingModelBase::openDatabase(const QString& dbPath, bool readOnly)
{
    std::string path(areg::File::normalize_path(dbPath.toStdString().c_str()));
    if (path.empty())
        return;

    if ((mDatabase.database_path() != path) || (mDatabase.is_operable() == false))
    {
        // Another database is another session, and a refused span names a target of the old one.
        if (mDatabase.database_path() != path)
        {
            clearRefusedScopes();
        }

        _quitThread();
        _disconnectDatabase();
        mDatabase.connect(path, readOnly ? areg::DatabaseRole::Viewer : areg::DatabaseRole::Recorder);
        if (mDatabase.is_operable())
        {
            emit signalLogFileOpened();
        }
    }
}

void LoggingModelBase::slideWindow(uint32_t newStartRow)
{
    if (mDatabase.is_operable() == false)
        return;

    if (mTotalLogCount == 0)
    {
        mTotalLogCount = countDatabaseLogs();
    }

    // Clamp so window doesn't go past end of dataset
    const int32_t  windowSize{ _windowSize() };
    const uint32_t size{ static_cast<uint32_t>(windowSize) };
    if (newStartRow + size > mTotalLogCount)
        newStartRow = (mTotalLogCount > size) ? mTotalLogCount - size : 0u;

    if ((newStartRow == mWindowStart) && (mLogs.empty() == false))
        return;

    _quitThread();
    const uint32_t distance{ newStartRow > mWindowStart ? newStartRow - mWindowStart : mWindowStart - newStartRow };
    const bool keyset{ (mLogs.empty() == false) && (mLogs.size() <= size) && (distance < static_cast<uint32_t>(mLogs.size())) };
    if ((keyset == false) || (getRowId(0) == 0u) || (getRowId(static_cast<int>(mLogs.size()) - 1) == 0u))
    {
        _readWindowAt(newStartRow, windowSize);
    }
    else if (newStartRow > mWindowStart)
    {
        _moveWindowForward(distance);
    }
    else
    {
        _moveWindowBack(distance);
    }
}

void LoggingModelBase::_readWindowAt(uint32_t startRow, int32_t windowSize)
{
    beginResetModel();
    ++ mLoadGeneration;
    mLogs.clear();
    mRowIds.clear();
    mWindowStart = startRow;
    if (setupWindowStatementAt(startRow, windowSize))
    {
        areg::logger::LogSqliteDatabase::LogPosition last{};
        areg::logger::LogSqliteDatabase::fill_log_window(mLogs, mStatement, windowSize, last, mRowIds);
    }

    mLogCount = static_cast<uint32_t>(mLogs.size());
    endResetModel();
}

void LoggingModelBase::_moveWindowForward(uint32_t count)
{
    ListLogs logs;
    ListRowIds ids;
    areg::logger::LogSqliteDatabase::LogPosition last{ _rowPlace(static_cast<int>(mLogs.size()) - 1) };
    if (setupWindowStatement(last, static_cast<int32_t>(count), false))
    {
        areg::logger::LogSqliteDatabase::fill_log_window(logs, mStatement, static_cast<int32_t>(count), last, ids);
    }

    const int read{ static_cast<int>(logs.size()) };
    if (read == 0)
        return;

    beginRemoveRows(QModelIndex(), 0, read - 1);
    mLogs.erase(mLogs.begin(), mLogs.begin() + read);
    mRowIds.erase(mRowIds.begin(), mRowIds.begin() + read);
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endRemoveRows();

    const int first{ static_cast<int>(mLogs.size()) };
    beginInsertRows(QModelIndex(), first, first + read - 1);
    mLogs.insert(mLogs.end(), std::make_move_iterator(logs.begin()), std::make_move_iterator(logs.end()));
    mRowIds.insert(mRowIds.end(), ids.begin(), ids.end());
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endInsertRows();

    mWindowStart += static_cast<uint32_t>(read);
}

void LoggingModelBase::_moveWindowBack(uint32_t count)
{
    ListLogs logs;
    ListRowIds ids;
    areg::logger::LogSqliteDatabase::LogPosition first{ _rowPlace(0) };
    if (setupWindowStatement(first, static_cast<int32_t>(count), true))
    {
        areg::logger::LogSqliteDatabase::fill_log_window(logs, mStatement, static_cast<int32_t>(count), first, ids);
    }

    const int read{ static_cast<int>(logs.size()) };
    if (read == 0)
        return;

    // The rows come newest first.
    std::reverse(logs.begin(), logs.end());
    std::reverse(ids.begin(), ids.end());

    const int last{ static_cast<int>(mLogs.size()) - 1 };
    beginRemoveRows(QModelIndex(), last - read + 1, last);
    mLogs.erase(mLogs.end() - read, mLogs.end());
    mRowIds.erase(mRowIds.end() - read, mRowIds.end());
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endRemoveRows();

    beginInsertRows(QModelIndex(), 0, read - 1);
    mLogs.insert(mLogs.begin(), std::make_move_iterator(logs.begin()), std::make_move_iterator(logs.end()));
    mRowIds.insert(mRowIds.begin(), ids.begin(), ids.end());
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endInsertRows();

    mWindowStart -= std::min<uint32_t>(mWindowStart, static_cast<uint32_t>(read));
}

QString LoggingModelBase::getDatabasePath() const
{
    return QString::fromStdString(mDatabase.database_path().data());
}

void LoggingModelBase::closeDatabase()
{
    _closeDatabase();
}

bool LoggingModelBase::isOperable() const
{
    return mDatabase.is_operable();
}

void LoggingModelBase::getLogInstanceNames(std::vector<areg::String>& names)
{
    const std::vector< areg::ConnectedInstance> & instances{getLogInstances()};
    names.clear();
    for (const auto& instance : instances)
    {
        names.push_back(instance.ciInstance);
    }
}

void LoggingModelBase::getLogInstanceIds(std::vector<ITEM_ID>& ids)
{
    const std::vector< areg::ConnectedInstance> & instances{getLogInstances()};
    ids.clear();
    for (const auto& instance : instances)
    {
        ids.push_back(instance.ciCookie);
    }
}

void LoggingModelBase::getLogInstances(std::vector<areg::String>&names, std::vector<std::any>& ids)
{
    std::vector<std::pair<ITEM_ID, const char*>> sources;
    std::unordered_map<ITEM_ID, size_t> known;
    const auto add = [&sources, &known](ITEM_ID id, const char* name) {
            if (known.emplace(id, sources.size()).second)
            {
                sources.emplace_back(id, name);
            }
        };

    for (const auto& instance : getLogInstances())
    {
        add(instance.ciCookie, instance.ciInstance.c_str());
    }

    // Consecutive rows mostly come from one process, only a change is looked up.
    const areg::LogEntry* last{ nullptr };
    for (const areg::SharedBuffer& log : mLogs)
    {
        const areg::LogEntry* entry{ reinterpret_cast<const areg::LogEntry*>(log.buffer()) };
        if ((last == nullptr) || (last->logCookie != entry->logCookie))
        {
            add(entry->logCookie, entry->logModule);
            last = entry;
        }
    }

    std::sort(sources.begin(), sources.end(), [](const auto& left, const auto& right) { return left.first < right.first; });

    names.clear();
    ids.clear();
    names.reserve(sources.size());
    ids.reserve(sources.size());
    for (const auto& source : sources)
    {
        names.emplace_back(source.second);
        ids.push_back(std::make_any<ITEM_ID>(source.first));
    }
}
    
void LoggingModelBase::getLogThreadNames(std::vector<areg::String>& names)
{
    mDatabase.log_thread_names(names);
}

void LoggingModelBase::getLogThreads(std::vector<ITEM_ID>& ids)
{
    mDatabase.log_threads(ids);
}

void LoggingModelBase::getLogThreadValues(std::vector<areg::String>& names, std::vector<std::any>& ids, bool sortByName)
{
    // Threads of two processes can share an ID, so an ID can carry more than one name.
    std::vector<std::pair<ITEM_ID, const char*>> threads;
    std::unordered_map<ITEM_ID, std::vector<const char*>> known;
    const areg::LogEntry* last{ nullptr };
    for (const areg::SharedBuffer& log : mLogs)
    {
        const areg::LogEntry* entry{ reinterpret_cast<const areg::LogEntry*>(log.buffer()) };
        if ((last != nullptr) && (last->logThreadId == entry->logThreadId) && (std::strcmp(last->logThread, entry->logThread) == 0))
            continue;

        last = entry;
        std::vector<const char*>& shared{ known[entry->logThreadId] };
        const bool found{ std::any_of(shared.cbegin(), shared.cend(), [entry](const char* name) { return std::strcmp(name, entry->logThread) == 0; }) };
        if (found == false)
        {
            shared.push_back(entry->logThread);
            threads.emplace_back(entry->logThreadId, entry->logThread);
        }
    }

    std::sort(threads.begin(), threads.end(), [sortByName](const auto& left, const auto& right) {
            const int order{ std::strcmp(left.second, right.second) };
            const bool sameFirst{ sortByName ? order == 0 : left.first == right.first };
            return (sameFirst != sortByName ? order < 0 : left.first < right.first);
        });

    names.clear();
    ids.clear();
    names.reserve(threads.size());
    ids.reserve(threads.size());
    for (const auto& thread : threads)
    {
        names.emplace_back(thread.second);
        ids.push_back(std::make_any<ITEM_ID>(thread.first));
    }
}

void LoggingModelBase::getPriorityNames(std::vector<areg::String>& names)
{
    mDatabase.log_priority_names(names);
}

void LoggingModelBase::getPriorityValues(std::vector<areg::String>& names, std::vector<std::any>& values)
{
    mDatabase.log_priority_names(names);
    for (const auto & name : names)
    {
        areg::LogPriority prio = name.is_empty() ? areg::LogPriority::PrioAny : areg::string_to_priority(name);
        values.push_back(std::make_any<uint16_t>(static_cast<uint16_t>(prio)));
    }
}

const std::vector< areg::ConnectedInstance> & LoggingModelBase::getLogInstances()
{
    if (isOfflineLogging() && mInstances.empty())
    {
        mDatabase.log_instance_infos(mInstances);
    }

    return mInstances;
}

std::vector<LoggingModelBase::sConnection> LoggingModelBase::readConnections()
{
    std::vector<sConnection> result;
    if (mDatabase.is_operable() == false)
        return result;

    // The last entry of a process tells whether it is still connected.
    areg::logger::SqliteStatement stmt(mDatabase.database(), "SELECT cookie_id, time_connected, time_disconnected FROM instances ORDER BY time_connected, rowid;");
    while (stmt.is_valid() && (stmt.next() == areg::logger::SqliteStatement::QueryResult::HasMore))
    {
        const sConnection entry{ static_cast<ITEM_ID>(stmt.as_int64(0)), stmt.as_int64(1), stmt.is_null(2) ? 0 : stmt.as_int64(2) };
        const auto known{ std::find_if(result.begin(), result.end(), [&entry](const sConnection& other) { return (other.cookie == entry.cookie); }) };
        if (known == result.end())
            result.push_back(entry);
        else
            known->disconnected = entry.disconnected;
    }

    return result;
}

const std::vector<areg::ScopeEntry> & LoggingModelBase::getLogInstScopes(ITEM_ID instId)
{
    static std::vector<areg::ScopeEntry> _dummy;
    if (isOfflineLogging() && mScopes.empty())
    {
        mDatabase.log_inst_scopes(mScopes[instId], instId);
    }
    
    return (mScopes.find(instId) != mScopes.end() ? mScopes.at(instId) : _dummy); 
}

const std::vector<areg::SharedBuffer>& LoggingModelBase::getLogMessages()
{
    if (isOfflineLogging() && (mLogCount == 0))
    {
        mDatabase.log_messages(mLogs);
    }

    return mLogs;
}

void LoggingModelBase::getLogInstMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId /*= areg::COOKIE_ANY*/)
{
    mDatabase.log_inst_messages(messages, instId);
}

void LoggingModelBase::getLogScopeMessages(std::vector<areg::SharedBuffer>& messages, uint32_t scopeId /*= 0*/)
{
    mDatabase.log_scope_messages(messages, scopeId);
}

void LoggingModelBase::getLogMessages(std::vector<areg::SharedBuffer>& messages, ITEM_ID instId, uint32_t scopeId)
{
    mDatabase.log_messages(messages, instId, scopeId);
}

int LoggingModelBase::findInstanceEntry(ITEM_ID instId)
{
    int result{ areg::INVALID_INDEX };
    const std::vector<areg::ConnectedInstance> & instances = getLogInstances();
    for (int i = 0; i < static_cast<int>(instances.size()); ++ i)
    {
        if (instances[i].ciCookie == instId)
        {
            result = i;
            break;
        }
    }

    return result;
}

const areg::ConnectedInstance& LoggingModelBase::getInstanceEntry(ITEM_ID instId)
{
    static const areg::ConnectedInstance _instInvalid;
    int pos = findInstanceEntry(instId);
    const std::vector<areg::ConnectedInstance>& instances = getLogInstances();
    return (pos != areg::INVALID_INDEX ? instances[pos] : _instInvalid);
}

bool LoggingModelBase::addInstanceEntry(const areg::ConnectedInstance& instance, bool unique)
{
    bool result{ false };
    int pos = findInstanceEntry(instance.ciCookie);
    if ((pos == areg::INVALID_INDEX) || (unique == false))
    {
        mInstances.push_back(instance);
        result = true;
    }
    else
    {
        mInstances[pos] = instance;
    }

    return result;
}

int LoggingModelBase::removeInstanceEntry(ITEM_ID instId)
{
    int result{ areg::INVALID_INDEX };
    for (int i = 0; i < static_cast<int>(mInstances.size()); ++i)
    {
        if (mInstances[i].ciCookie == instId)
        {
            result = i;
            mInstances.erase(mInstances.begin() + i);
            break;
        }
    }

    return result;
}

int LoggingModelBase::addInstances(const std::vector<areg::ConnectedInstance>& instances, bool unique)
{
    int result{ 0 };
    for (const auto& instance : instances)
    {
        result += addInstanceEntry(instance, unique) ? 1 : 0;
    }

    return result;
}

int LoggingModelBase::removeInstances(const std::vector<areg::ConnectedInstance>& instances)
{
    int result{ 0 };
    for (const auto& instance : instances)
    {
        result += removeInstanceEntry(instance.ciCookie) != areg::INVALID_INDEX ? 1 : 0;
    }

    return result;
}

void LoggingModelBase::dataTransfer(LoggingModelBase& logModel)
{
    // Both models may have a reading thread on their database, stop them before the data moves.
    _quitThread();
    logModel._quitThread();

    mActiveColumns.clear();
    mActiveColumns = std::move(logModel.mActiveColumns);
    logModel.mActiveColumns.clear();

    cleanLogs();
    mLogs = std::move(logModel.mLogs);
    mRowIds = std::move(logModel.mRowIds);
    mLogChunk       = logModel.mLogChunk;
    mLogCount       = logModel.mLogCount;
    mTotalLogCount  = logModel.mTotalLogCount;
    mWindowStart    = logModel.mWindowStart;
    logModel.cleanLogs();

    mInstances.clear();
    mInstances = std::move(logModel.mInstances);
    logModel.mInstances.clear();

    mScopes.clear();
    mScopes = std::move(logModel.mScopes);
    logModel.mScopes.clear();

    _cleanNodes();
    mRootList = std::move(logModel.mRootList);

    mSelectedScope = std::move(logModel.mSelectedScope);
    logModel.mSelectedScope = QModelIndex();

    mSelectedLog = std::move(logModel.mSelectedLog);
    logModel.mSelectedLog = QModelIndex();

    _disconnectDatabase();
    if (logModel.mDatabase.is_operable())
    {
        mDatabase.connect(logModel.mDatabase.database_path(), areg::DatabaseRole::Viewer);
    }

    logModel._disconnectDatabase();
}

void LoggingModelBase::readLogsAsynchronous(int maxEntries)
{
    _quitThread();
    beginResetModel();
    cleanLogs();
    endResetModel();
    mLogChunk = maxEntries;

    uint32_t count = countDatabaseLogs();
    if (count == 0)
        return;

    mTotalLogCount = count;
    mLogs.reserve(count);
    mRowIds.reserve(count);
    mReadThread.start(areg::DO_NOT_WAIT);
}

void LoggingModelBase::setScopesRefused(ITEM_ID target, const QSet<uint32_t>& scopeIds, bool refuse, TIME64 since)
{
    if (scopeIds.isEmpty())
        return;

    bool changed{ false };
    MapScopeSpans& scopes = mRefused[target];
    for (uint32_t scopeId : scopeIds)
    {
        ListSpans& spans = scopes[scopeId];
        const bool open{ spans.isEmpty() == false && spans.last().to == 0 };
        if (refuse && (open == false))
        {
            spans.append(sRefusedSpan{ since, 0 });
            changed = true;
        }
        else if ((refuse == false) && open)
        {
            // A span that covers the whole session leaves nothing behind when it is lifted.
            if (spans.last().from == 0)
                spans.removeLast();
            else
                spans.last().to = since;

            changed = true;
        }
    }

    if (changed)
    {
        emit signalRefusedScopesChanged();
    }
}

bool LoggingModelBase::isEntryRefused(const areg::LogEntry* entry) const
{
    if ((entry == nullptr) || mRefused.isEmpty())
        return false;

    const auto target = mRefused.constFind(entry->logCookie);
    if (target == mRefused.constEnd())
        return false;

    const auto scope = target.value().constFind(entry->logScopeId);
    if (scope == target.value().constEnd())
        return false;

    for (const sRefusedSpan& span : scope.value())
    {
        if ((entry->logTimestamp >= span.from) && ((span.to == 0) || (entry->logTimestamp < span.to)))
            return true;
    }

    return false;
}

bool LoggingModelBase::hasRefusedScopes(void) const
{
    for (auto target = mRefused.constBegin(); target != mRefused.constEnd(); ++target)
    {
        for (auto scope = target.value().constBegin(); scope != target.value().constEnd(); ++scope)
        {
            if (scope.value().isEmpty() == false)
                return true;
        }
    }

    return false;
}

QHash<ITEM_ID, QSet<uint32_t>> LoggingModelBase::refusedScopes(void) const
{
    QHash<ITEM_ID, QSet<uint32_t>> result;
    for (auto process = mRefused.cbegin(); process != mRefused.cend(); ++process)
    {
        for (auto scope = process.value().cbegin(); scope != process.value().cend(); ++scope)
        {
            if ((scope.value().isEmpty() == false) && (scope.value().last().to == 0))
            {
                result[process.key()].insert(scope.key());
            }
        }
    }

    return result;
}

void LoggingModelBase::clearRefusedScopes(void)
{
    if (mRefused.isEmpty())
        return;

    mRefused.clear();
    emit signalRefusedScopesChanged();
}

void LoggingModelBase::requestShowAllScopes(void)
{
    emit signalShowAllScopesRequested();
}

bool LoggingModelBase::readsFilteredLogs() const
{
    return false;
}

uint32_t LoggingModelBase::countDatabaseLogs()
{
    return (readsFilteredLogs() ? mDatabase.count_filter_logs(areg::TARGET_ALL) : mDatabase.count_log_entries(areg::TARGET_ALL));
}

bool LoggingModelBase::setupWindowStatement(const areg::logger::LogSqliteDatabase::LogPosition& place, int32_t limit, bool backward)
{
    if (readsFilteredLogs())
    {
        return (backward ? mDatabase.setup_statement_read_filter_window_back(mStatement, areg::TARGET_ALL, place, limit)
                         : mDatabase.setup_statement_read_filter_window(mStatement, areg::TARGET_ALL, place, limit));
    }

    return (backward ? mDatabase.setup_statement_read_window_back(mStatement, place, limit)
                     : mDatabase.setup_statement_read_window(mStatement, place, limit));
}

bool LoggingModelBase::setupWindowStatementAt(uint32_t offset, int32_t limit)
{
    return (readsFilteredLogs() ? mDatabase.setup_statement_read_filter_window_at(mStatement, areg::TARGET_ALL, offset, limit)
                                : mDatabase.setup_statement_read_window_at(mStatement, offset, limit));
}

bool LoggingModelBase::applyFilters(uint32_t instId, const areg::ArrayList<areg::logger::LogSqliteDatabase::ScopeFilter>& filter)
{
    // The reading thread uses the filter tables, it is stopped before they change.
    _quitThread();
    return mDatabase.setup_filter_logs(instId, filter);
}

bool LoggingModelBase::resetFilters(uint32_t instId)
{
    _quitThread();
    return mDatabase.reset(instId);
}

bool LoggingModelBase::disableFilters(uint32_t instId)
{
    _quitThread();
    return mDatabase.disable_filter_mask(instId);
}

QString LoggingModelBase::getDisplayData(const areg::LogEntry* logMessage, eColumn column) const
{
    Q_ASSERT(logMessage != nullptr);

    switch (column)
    {
    case eColumn::LogColumnPriority:
        // A scope row names the event, not the category: the reader already knows it is
        // a scope, what they need is which end of it.
        if (logMessage->logMessagePrio == areg::LogPriority::PrioScope)
        {
            if (logMessage->logMsgType == areg::LogMessageType::ScopeEnter)
                return tr("Enter");
            else if (logMessage->logMsgType == areg::LogMessageType::ScopeExit)
                return tr("Exit");
        }

        return QString::fromStdString(areg::priority_to_string(logMessage->logMessagePrio).data());

    case eColumn::LogColumnTimestamp:
        return NETimeUnits::fullTimestamp(logMessage->logTimestamp);

    case eColumn::LogColumnTimeReceived:
        return NETimeUnits::fullTimestamp(logMessage->logReceived);

    case eColumn::LogColumnTimeDuration:
        return logMessage->logDuration != 0 ? NETimeUnits::duration(logMessage->logDuration) : QString();
        
    case eColumn::LogColumnSource:
        return QString(logMessage->logModule) + " (" + QString::number(logMessage->logCookie) + ")";

    case eColumn::LogColumnSourceId:
        return QString::number(logMessage->logCookie);

    case eColumn::LogColumnThread:
        return QString(logMessage->logThread);

    case eColumn::LogColumnThreadId:
        return QString::number(logMessage->logThreadId);

    case eColumn::LogColumnScopeId:
        return QString::number(logMessage->logScopeId);

    case eColumn::LogColumnMessage:
        {
            // logMessageLen is the length before the message was cut, so it can exceed
            // what the entry holds. When it does, say how much is missing.
            constexpr uint32_t maxLen{ areg::LOG_MSG_SIZE - 1u };
            QString text{ QString::fromUtf8(logMessage->logMessage) };
            if (logMessage->logMessageLen > maxLen)
            {
                text += QString("  [+%1 B]").arg(logMessage->logMessageLen - maxLen);
            }

            return text;
        }

    default:
        return QString();
    }
}

QString LoggingModelBase::getTimeDisplay(int row, const areg::LogEntry* logMessage, eColumn column) const
{
    Q_ASSERT(logMessage != nullptr);
    const bool received{ column == eColumn::LogColumnTimeReceived };
    const uint64_t value{ received ? logMessage->logReceived : logMessage->logTimestamp };
    if (value == 0)
        return QString();

    uint64_t base    { value };
    uint64_t previous{ value };
    bool     withDate{ true };
    if (row > 0)
    {
        const areg::LogEntry* first{ getLogData(0) };
        const areg::LogEntry* above{ getLogData(row - 1) };
        if (first != nullptr)
        {
            base = received ? first->logReceived : first->logTimestamp;
        }

        if (above != nullptr)
        {
            previous = received ? above->logReceived : above->logTimestamp;
            withDate = (previous != 0) && (NETimeUnits::dayOf(previous) != NETimeUnits::dayOf(value));
        }
    }

    return NETimeUnits::timestamp(value, base, previous, withDate);
}

bool LoggingModelBase::isDayChange(int row) const
{
    if (row <= 0)
        return false;

    const areg::LogEntry* entry{ getLogData(row) };
    const areg::LogEntry* above{ getLogData(row - 1) };
    if ((entry == nullptr) || (above == nullptr) || (entry->logTimestamp == 0) || (above->logTimestamp == 0))
        return false;

    return NETimeUnits::dayOf(above->logTimestamp) != NETimeUnits::dayOf(entry->logTimestamp);
}

QString LoggingModelBase::getTooltipData(const areg::LogEntry* logMessage, eColumn column) const
{
    Q_ASSERT(logMessage != nullptr);
    if ((column == eColumn::LogColumnTimestamp) || (column == eColumn::LogColumnTimeReceived))
    {
        // The cell may be written in any shape, the tool tip always says the whole clock
        // reading, so the day and the microseconds are one hover away.
        const uint64_t value{ column == eColumn::LogColumnTimeReceived ? logMessage->logReceived : logMessage->logTimestamp };
        return NETimeUnits::fullTimestamp(value);
    }

    if (column == eColumn::LogColumnRail)
    {
        // The rail carries no text, so the hover says what its colour stands for.
        return getDisplayData(logMessage, eColumn::LogColumnPriority);
    }

    if (column != eColumn::LogColumnMessage)
        return QString();

    const QString message{ QString::fromUtf8(logMessage->logMessage, static_cast<int>(areg::log_message_size(*logMessage))) };
    if (areg::is_log_message_cut(*logMessage) == false)
        return message;

    // The row shows what arrived; the tooltip says what was sent.
    return message + QString("\n\n") +
           tr("Cut after %1 of %2 characters.").arg(areg::log_message_size(*logMessage)).arg(logMessage->logMessageLen);
}

QBrush LoggingModelBase::getBackgroundData(const areg::LogEntry* logMessage, eColumn column) const
{
    Q_UNUSED(column)
    Q_ASSERT(logMessage != nullptr);
    // The row stays neutral, so that only Fatal pulls the eye.
    return QBrush(NELogPalette::rowBackground(NELogPalette::roleOf(*logMessage)));
}

QColor LoggingModelBase::getForegroundData(const areg::LogEntry* logMessage, eColumn column) const
{
    Q_UNUSED(column)
    Q_ASSERT(logMessage != nullptr);
    return NELogPalette::textColor(NELogPalette::roleOf(*logMessage));
}

QIcon LoggingModelBase::getDecorationData(const areg::LogEntry* logMessage, eColumn column) const
{
    Q_ASSERT(logMessage != nullptr);
    if (column != eColumn::LogColumnPriority)
        return QIcon();

    // The priority cell carries its name and its colour, nothing else. A scope row is
    // already marked in the gutter beside the rail, and a second mark here would only
    // push the word it repeats out of line with every other row.
    return QIcon();
}

int LoggingModelBase::getAlignmentData(eColumn column) const
{
    switch (column)
    {
    // Digits read by place value, so they line up at their right end.
    case eColumn::LogColumnSourceId:
    case eColumn::LogColumnThreadId:
    case eColumn::LogColumnScopeId:
    case eColumn::LogColumnTimeDuration:
        return static_cast<int>(Qt::AlignRight | Qt::AlignVCenter);

    // The rail carries a mark of its own, drawn in the middle of the cell.
    case eColumn::LogColumnRail:
        return static_cast<int>(Qt::AlignCenter);

    case eColumn::LogColumnTimestamp:
    case eColumn::LogColumnTimeReceived:
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);

    default:
        return static_cast<int>(Qt::AlignLeft | Qt::AlignVCenter);
    }
}

inline void LoggingModelBase::_cleanNodes()
{
    for (ScopeRoot* root : mRootList)
    {
        Q_ASSERT(root != nullptr);
        delete root;
    }
    
    mRootList.clear();
}

void LoggingModelBase::appendLogBatch(std::vector<areg::SharedBuffer>&& logs, std::vector<uint32_t>&& rowIds, uint32_t generation)
{
    if ((generation != mLoadGeneration) || logs.empty())
        return;

    Q_ASSERT(rowIds.size() == logs.size());
    rowIds.resize(logs.size(), 0u);
    const int first{ static_cast<int>(mLogs.size()) };
    const int last { first + static_cast<int>(logs.size()) - 1 };

    beginInsertRows(QModelIndex(), first, last);
    mLogs.insert(mLogs.end(), std::make_move_iterator(logs.begin()), std::make_move_iterator(logs.end()));
    mRowIds.insert(mRowIds.end(), rowIds.begin(), rowIds.end());
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endInsertRows();
}

void LoggingModelBase::appendLogEntry(const areg::SharedBuffer& log, uint32_t rowId)
{
    const int row{ static_cast<int>(mLogs.size()) };
    beginInsertRows(QModelIndex(), row, row);
    mLogs.push_back(log);
    mRowIds.push_back(rowId);
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endInsertRows();
}

void LoggingModelBase::evictOldest(uint32_t count)
{
    count = std::min<uint32_t>(count, static_cast<uint32_t>(mLogs.size()));
    if (count == 0)
        return;

    const QModelIndex selected{ getSelectedLog() };
    const int selectedRow{ selected.isValid() ? selected.row()    : -1 };
    const int selectedCol{ selected.isValid() ? selected.column() :  0 };

    beginRemoveRows(QModelIndex(), 0, static_cast<int>(count) - 1);
    mLogs.erase(mLogs.begin(), mLogs.begin() + count);
    mRowIds.erase(mRowIds.begin(), mRowIds.begin() + count);
    mLogCount = static_cast<uint32_t>(mLogs.size());
    endRemoveRows();

    if (selectedRow >= 0)
    {
        // The remembered entry moved up by the number of dropped rows, or is gone with them.
        const int row{ selectedRow - static_cast<int>(count) };
        setSelectedLog(row >= 0 ? index(row, selectedCol) : QModelIndex());
    }
}

LoggingModelBase::sWindowRead LoggingModelBase::readRowsNextTo(bool before, uint32_t count, uint32_t capacity, uint32_t floorId)
{
    sWindowRead result{};
    if ((mDatabase.is_operable() == false) || mLogs.empty() || (count == 0u))
        return result;

    _quitThread();
    ListLogs logs;
    ListRowIds ids;
    areg::logger::LogSqliteDatabase::LogPosition place{ _rowPlace(before ? 0 : static_cast<int>(mLogs.size()) - 1) };
    if (setupWindowStatement(place, static_cast<int32_t>(count), before))
    {
        result.read = areg::logger::LogSqliteDatabase::fill_log_window(logs, mStatement, static_cast<int32_t>(count), place, ids);
    }

    // Rows of equal time may already be loaded when the loaded rows are not in the order of the file.
    const auto bounds{ std::minmax_element(mRowIds.begin(), mRowIds.end()) };
    const uint32_t lowest{ *bounds.first };
    const uint32_t highest{ *bounds.second };
    ListRowIds loaded;
    std::size_t kept{ 0u };
    for (std::size_t i = 0u; i < logs.size(); ++i)
    {
        const uint32_t id{ ids[i] };
        if ((id != 0u) && (id <= floorId))
        {
            ++ result.floored;
            continue;
        }

        if ((id >= lowest) && (id <= highest))
        {
            if (loaded.empty())
            {
                loaded = mRowIds;
                std::sort(loaded.begin(), loaded.end());
            }

            if (std::binary_search(loaded.begin(), loaded.end(), id))
                continue;
        }

        if (kept != i)
        {
            logs[kept] = std::move(logs[i]);
            ids[kept]  = id;
        }

        ++ kept;
    }

    logs.resize(kept);
    ids.resize(kept);
    if (before)
    {
        // The rows before the place come newest first.
        std::reverse(logs.begin(), logs.end());
        std::reverse(ids.begin(), ids.end());
    }

    const QModelIndex selected{ getSelectedLog() };
    int selectedRow{ selected.isValid() ? selected.row() : -1 };
    const int selectedCol{ selected.isValid() ? selected.column() : 0 };

    result.added = static_cast<int>(kept);
    if (result.added > 0)
    {
        const int first{ before ? 0 : static_cast<int>(mLogs.size()) };
        beginInsertRows(QModelIndex(), first, first + result.added - 1);
        mLogs.insert(before ? mLogs.begin() : mLogs.end(), std::make_move_iterator(logs.begin()), std::make_move_iterator(logs.end()));
        mRowIds.insert(before ? mRowIds.begin() : mRowIds.end(), ids.begin(), ids.end());
        mLogCount = static_cast<uint32_t>(mLogs.size());
        endInsertRows();
        if (before && (selectedRow >= 0))
        {
            selectedRow += result.added;
        }
    }

    const int size{ static_cast<int>(mLogs.size()) };
    result.cut = size > static_cast<int>(capacity) ? size - static_cast<int>(capacity) : 0;
    if (result.cut > 0)
    {
        const int first{ before ? size - result.cut : 0 };
        beginRemoveRows(QModelIndex(), first, first + result.cut - 1);
        mLogs.erase(mLogs.begin() + first, mLogs.begin() + first + result.cut);
        mRowIds.erase(mRowIds.begin() + first, mRowIds.begin() + first + result.cut);
        mLogCount = static_cast<uint32_t>(mLogs.size());
        endRemoveRows();
        if (selectedRow >= 0)
        {
            selectedRow = before ? (selectedRow < first ? selectedRow : -1) : selectedRow - result.cut;
        }
    }

    if (selected.isValid())
    {
        setSelectedLog(selectedRow >= 0 ? index(selectedRow, selectedCol) : QModelIndex());
    }

    return result;
}

LoggingModelBase::sWindowRead LoggingModelBase::readRowsFrom(const areg::logger::LogSqliteDatabase::LogPosition& place, bool backward, uint32_t count, uint32_t floorId)
{
    sWindowRead result{};
    if (mDatabase.is_operable() == false)
        return result;

    _quitThread();
    ListLogs logs;
    ListRowIds ids;
    areg::logger::LogSqliteDatabase::LogPosition last{ place };
    if ((count != 0u) && setupWindowStatement(place, static_cast<int32_t>(count), backward))
    {
        result.read = areg::logger::LogSqliteDatabase::fill_log_window(logs, mStatement, static_cast<int32_t>(count), last, ids);
    }

    std::size_t kept{ 0u };
    for (std::size_t i = 0u; i < logs.size(); ++i)
    {
        if ((ids[i] != 0u) && (ids[i] <= floorId))
        {
            ++ result.floored;
            continue;
        }

        if (kept != i)
        {
            logs[kept] = std::move(logs[i]);
            ids[kept]  = ids[i];
        }

        ++ kept;
    }

    logs.resize(kept);
    ids.resize(kept);
    if (backward)
    {
        std::reverse(logs.begin(), logs.end());
        std::reverse(ids.begin(), ids.end());
    }

    beginResetModel();
    ++ mLoadGeneration;
    mLogs   = std::move(logs);
    mRowIds = std::move(ids);
    mLogCount = static_cast<uint32_t>(mLogs.size());
    setSelectedLog(QModelIndex());
    endResetModel();

    result.added = static_cast<int>(kept);
    return result;
}

void LoggingModelBase::on_run()
{
    // Runs in the reading thread. It reads windows from the database only, the entries are handed
    // over to the thread that owns the model, which is the single writer of the row list.
    const uint32_t generation{ mLoadGeneration };
    const int32_t  chunk{ _windowSize() };
    int32_t        readCount{ 0 };
    areg::logger::LogSqliteDatabase::LogPosition place{};

    do
    {
        if (mQuitThread.try_lock() == false)
            break;

        mQuitThread.unlock();

        if (setupWindowStatement(place, chunk, false) == false)
            break;

        std::vector<areg::SharedBuffer> batch;
        std::vector<uint32_t> ids;
        batch.reserve(static_cast<size_t>(chunk));
        ids.reserve(static_cast<size_t>(chunk));
        readCount = areg::logger::LogSqliteDatabase::fill_log_window(batch, mStatement, chunk, place, ids);
        if (readCount <= 0)
            break;

        QMetaObject::invokeMethod(this
                                 , [this, generation, batch = std::move(batch), ids = std::move(ids)]() mutable
                                   {
                                       appendLogBatch(std::move(batch), std::move(ids), generation);
                                   }
                                 , Qt::ConnectionType::QueuedConnection);

    } while (readCount == chunk);
}

