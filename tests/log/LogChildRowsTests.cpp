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
 *  \file        tests/log/LogChildRowsTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan tests, the rows an extension places under a log row, in the log model,
 *               the filters and the flat list a table draws.
 *
 ************************************************************************/

#include "lusan/model/log/IELogChildRows.hpp"
#include "lusan/model/log/IELogRowCondition.hpp"
#include "lusan/model/log/LogFlatRowsModel.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/ScopeLogViewerFilter.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QHash>
#include <QList>
#include <QPersistentModelIndex>
#include <QSet>
#include <QSortFilterProxyModel>

#include <cstdio>
#include <cstring>
#include <utility>
#include <vector>

namespace
{
    int gChecks = 0;
    int gFailures = 0;

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    #define CHECK(cond)  check((cond), #cond)

    using Column = LoggingModelBase::eColumn;

    areg::SharedBuffer makeEntry(areg::LogPriority prio, uint32_t scopeId, const char* message)
    {
        areg::LogEntry entry{ };
        entry.logMsgType     = areg::LogMessageType::MessageText;
        entry.logMessagePrio = prio;
        entry.logDataType    = areg::LogDataType::Remote;
        entry.logCookie      = 1u;
        entry.logModuleId    = 1u;
        entry.logThreadId    = 1u;
        entry.logScopeId     = scopeId;
        entry.logSessionId   = 0u;
        entry.logTimestamp   = 1700000000000000ull;
        entry.logReceived    = 1700000000000000ull;

        const uint32_t textLen{ static_cast<uint32_t>(std::strlen(message)) };
        std::memcpy(entry.logMessage, message, textLen);
        entry.logMessage[textLen] = '\0';
        entry.logMessageLen = textLen;
        std::memcpy(entry.logModule, "target", 7);
        entry.logModuleLen = 6u;
        std::memcpy(entry.logThread, "worker", 7);
        entry.logThreadLen = 6u;

        constexpr uint32_t entrySize{ static_cast<uint32_t>(sizeof(areg::LogEntry)) };
        areg::SharedBuffer buffer;
        buffer.reserve(entrySize, false);
        buffer.set_size_used(entrySize);
        buffer.move_to_begin();
        std::memcpy(buffer.buffer(), &entry, entrySize);
        buffer.set_size_used(areg::log_entry_size(entry));
        return buffer;
    }

    //!< A log model filled by hand. Row id N carries the text "log N".
    class TestLogModel : public LoggingModelBase
    {
    public:
        TestLogModel(void)
            : LoggingModelBase(LoggingModelBase::eLogging::LoggingOffline, nullptr)
        {
        }

        void addRow(uint32_t rowId, areg::LogPriority prio = areg::LogPriority::PrioInfo)
        {
            const QByteArray text{ QByteArray("log ") + QByteArray::number(rowId) };
            appendLogEntry(makeEntry(prio, rowId % 3u, text.constData()), rowId);
        }

        //!< Appends logs with the database ids from first on, as one block.
        void addRows(uint32_t first, uint32_t count)
        {
            std::vector<areg::SharedBuffer> logs;
            std::vector<uint32_t> ids;
            for (uint32_t id = first; id < first + count; ++id)
            {
                const QByteArray text{ QByteArray("log ") + QByteArray::number(id) };
                logs.push_back(makeEntry(areg::LogPriority::PrioInfo, id % 3u, text.constData()));
                ids.push_back(id);
            }

            appendLogBatch(std::move(logs), std::move(ids), mLoadGeneration);
        }

        void dropOldest(uint32_t count)
        {
            evictOldest(count);
        }
    };

    //!< Rows under log rows, kept by the database id of the log row.
    class TestChildRows : public IELogChildRows
    {
    public:
        QList<uint32_t> parentRows() const override
        {
            return mRows.keys();
        }

        int childRowCount(uint32_t rowId) const override
        {
            return static_cast<int>(mRows.value(rowId).size());
        }

        sChildRow childRow(uint32_t rowId, int index) const override
        {
            const QList<sChildRow> rows{ mRows.value(rowId) };
            return ((index >= 0) && (index < rows.size()) ? rows.at(index) : sChildRow{});
        }

        void add(uint32_t rowId, uint32_t id, areg::LogPriority priority = areg::LogPriority::PrioMarker)
        {
            sChildRow row;
            row.id       = id;
            row.priority = priority;
            row.time     = 1700000000000000ll;
            row.type     = QStringLiteral("type %1").arg(id);
            row.text     = QStringLiteral("child %1").arg(id);
            row.accessibleText = (id % 2u) == 0u ? QStringLiteral("spoken child %1").arg(id) : QString();
            mRows[rowId].append(row);
        }

        void removeOne(uint32_t rowId)
        {
            if (mRows.contains(rowId) == false)
                return;

            mRows[rowId].removeLast();
            if (mRows[rowId].isEmpty())
                mRows.remove(rowId);
        }

        QHash<uint32_t, QList<sChildRow>>    mRows;
    };

    //!< Refuses the rows with the database ids it holds.
    class RefuseRows : public IELogRowCondition
    {
    public:
        bool acceptsLogRow(const areg::LogEntry& /*entry*/, uint32_t rowId) const override
        {
            return (mRefused.contains(rowId) == false);
        }

        QString conditionLabel() const override
        {
            return QStringLiteral("refuse");
        }

        QSet<uint32_t>  mRefused;
    };

    //!< Counts how often the flat list asks the filter about a log row.
    class CountingFilter : public LogViewerFilter
    {
    public:
        explicit CountingFilter(LoggingModelBase* model)
            : LogViewerFilter(model)
        {
        }

        QVariant data(const QModelIndex& index, int role) const override
        {
            mAsked += (role == LoggingModelBase::RowIdRole) ? 1 : 0;
            return LogViewerFilter::data(index, role);
        }

        QModelIndex mapFromSource(const QModelIndex& index) const override
        {
            ++mAsked;
            return LogViewerFilter::mapFromSource(index);
        }

        mutable qint64  mAsked  { 0 };
    };

    //!< The key of a row of the flat list: the database id of the log row and the id of the child row, 0 for the log row.
    using RowKey = std::pair<uint32_t, uint32_t>;

    RowKey keyOf(const QAbstractItemModel& model, int row)
    {
        const QModelIndex index{ model.index(row, 0) };
        return RowKey{ index.data(LoggingModelBase::RowIdRole).toUInt(), index.data(LoggingModelBase::ChildIdRole).toUInt() };
    }

    //!< The flat list a table must draw, read from the tree of the filter.
    std::vector<RowKey> expectedRows(const QAbstractItemModel& filter, bool shown)
    {
        std::vector<RowKey> result;
        const int count{ filter.rowCount() };
        for (int row = 0; row < count; ++row)
        {
            const QModelIndex parent{ filter.index(row, 0) };
            const uint32_t rowId{ parent.data(LoggingModelBase::RowIdRole).toUInt() };
            result.emplace_back(rowId, 0u);
            const int children{ shown ? filter.rowCount(parent) : 0 };
            for (int child = 0; child < children; ++child)
            {
                result.emplace_back(rowId, filter.index(child, 0, parent).data(LoggingModelBase::ChildIdRole).toUInt());
            }
        }

        return result;
    }

    /**
     * \brief   A copy of the flat list kept only through the signals of the model, so a signal
     *          that is missing or names the wrong rows leaves it different from the model.
     **/
    class SignalCopy
    {
    public:
        explicit SignalCopy(QAbstractItemModel& model)
            : mModel(model)
        {
            read();
            QObject::connect(&model, &QAbstractItemModel::rowsInserted, [this](const QModelIndex& parent, int first, int last) {
                    if (parent.isValid()) { mBroken = true; return; }
                    for (int row = first; row <= last; ++row)
                        mRows.insert(mRows.begin() + row, keyOf(mModel, row));
                });
            QObject::connect(&model, &QAbstractItemModel::rowsAboutToBeRemoved, [this](const QModelIndex& parent, int first, int last) {
                    // A filter passes a removal on after the log model changed, so the rows cannot be read here.
                    if (parent.isValid() || (last >= static_cast<int>(mRows.size()))) { mBroken = true; return; }
                    mRows.erase(mRows.begin() + first, mRows.begin() + last + 1);
                });
            QObject::connect(&model, &QAbstractItemModel::modelReset, [this]() { read(); });
            QObject::connect(&model, &QAbstractItemModel::layoutChanged, [this]() { read(); });
        }

        void read()
        {
            mRows.clear();
            for (int row = 0; row < mModel.rowCount(); ++row)
            {
                mRows.push_back(keyOf(mModel, row));
            }
        }

        bool matches() const
        {
            if (mBroken || (static_cast<int>(mRows.size()) != mModel.rowCount()))
                return false;

            for (int row = 0; row < mModel.rowCount(); ++row)
            {
                if (keyOf(mModel, row) != mRows[static_cast<size_t>(row)])
                    return false;
            }

            return true;
        }

        QAbstractItemModel&     mModel;
        std::vector<RowKey>     mRows;
        bool                    mBroken{ false };
    };

    //!< True if the flat list is the tree of the filter, both ways, and the signals followed it.
    bool flatIsTree(const LogFlatRowsModel& flat, const QAbstractItemModel& filter, const SignalCopy& copy)
    {
        const std::vector<RowKey> expected{ expectedRows(filter, flat.childRowsShown()) };
        if (static_cast<int>(expected.size()) != flat.rowCount())
        {
            std::printf("  the list has %d rows, the tree %d\n", flat.rowCount(), static_cast<int>(expected.size()));
            return false;
        }

        for (int row = 0; row < flat.rowCount(); ++row)
        {
            const QModelIndex index{ flat.index(row, 0) };
            const RowKey key{ keyOf(flat, row) };
            if (key != expected[static_cast<size_t>(row)])
            {
                std::printf("  row %d is %u/%u, the tree has %u/%u\n", row, key.first, key.second, expected[static_cast<size_t>(row)].first, expected[static_cast<size_t>(row)].second);
                return false;
            }

            const QModelIndex source{ flat.mapToSource(index) };
            if ((source.isValid() == false) || (flat.mapFromSource(source) != index) || (flat.isChildRow(row) != (key.second != 0u)))
            {
                std::printf("  row %d does not map back to itself\n", row);
                return false;
            }
        }

        if (copy.matches() == false)
        {
            std::printf("  the signals of the list did not follow the change\n");
            return false;
        }

        return true;
    }

    int rowOfId(const QAbstractItemModel& model, uint32_t rowId, uint32_t childId = 0u)
    {
        for (int row = 0; row < model.rowCount(); ++row)
        {
            if (keyOf(model, row) == RowKey{ rowId, childId })
                return row;
        }

        return -1;
    }
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QApplication app(argc, argv);

    std::printf("[model] a log model with no child rows is a flat table\n");
    {
        TestLogModel model;
        for (uint32_t id = 1u; id <= 10u; ++id)
            model.addRow(id);

        CHECK(model.rowCount() == 10);
        CHECK(model.hasChildren(model.index(2, 0)) == false);
        CHECK(model.rowCount(model.index(2, 0)) == 0);
        CHECK(model.index(0, 0, model.index(2, 0)).isValid() == false);
        CHECK(model.parent(model.index(2, 0)).isValid() == false);
        CHECK(model.index(2, 0).data(LoggingModelBase::ChildIdRole).isValid() == false);
        CHECK(model.getChildParents().isEmpty());
    }

    std::printf("[model] the rows an extension places under a log row\n");
    {
        TestLogModel model;
        for (uint32_t id = 1u; id <= 10u; ++id)
            model.addRow(id);

        TestChildRows rows;
        rows.add(3u, 31u, areg::LogPriority::PrioMarkerInfo);
        rows.add(3u, 32u, areg::LogPriority::PrioMarkerError);
        rows.add(7u, 71u);
        model.addChildRows(rows);

        const QModelIndex three{ model.index(2, 0) };
        CHECK(model.rowCount(three) == 2);
        CHECK(model.hasChildren(three));
        CHECK(model.rowCount(model.index(3, 0)) == 0);
        CHECK(model.findChildParentRow(7u) == 6);
        CHECK(model.findChildParentRow(4u) == -1);

        const QModelIndex child{ model.index(1, 0, three) };
        CHECK(child.isValid());
        CHECK(LoggingModelBase::isChildRow(child));
        CHECK(LoggingModelBase::isChildRow(three) == false);
        CHECK(model.parent(child) == three);
        CHECK(child.data(LoggingModelBase::RowIdRole).toUInt() == 3u);
        CHECK(child.data(LoggingModelBase::ChildIdRole).toUInt() == 32u);
        CHECK(model.rowCount(child) == 0);
        CHECK((model.flags(child) & Qt::ItemFlag::ItemNeverHasChildren) != 0);
        CHECK(model.sibling(0, 0, child).data(LoggingModelBase::ChildIdRole).toUInt() == 31u);

        // The priority column shows the type, the message column the text, the others nothing.
        const int prio{ model.findColumn(Column::LogColumnPriority) };
        const int text{ model.findColumn(Column::LogColumnMessage) };
        const int time{ model.findColumn(Column::LogColumnTimestamp) };
        const int module{ model.findColumn(Column::LogColumnSource) };
        CHECK(model.index(1, prio, three).data().toString() == rows.childRow(3u, 1).type);
        CHECK(model.index(1, text, three).data().toString() == rows.childRow(3u, 1).text);
        CHECK(model.index(1, time, three).data().toString().isEmpty() == false);
        CHECK((module < 0) || model.index(1, module, three).data().toString().isEmpty());
        CHECK(child.data(Qt::ItemDataRole::UserRole).isValid() == false);

        // A screen reader says the given text for the type and the message, and the shown text elsewhere.
        const QString spoken{ rows.childRow(3u, 1).accessibleText };
        CHECK(spoken.isEmpty() == false);
        CHECK(model.index(1, prio, three).data(Qt::ItemDataRole::AccessibleTextRole).toString() == spoken);
        CHECK(model.index(1, text, three).data(Qt::ItemDataRole::AccessibleTextRole).toString() == spoken);
        CHECK(model.index(1, time, three).data(Qt::ItemDataRole::AccessibleTextRole).isValid() == false);
        CHECK(model.index(0, prio, three).data(Qt::ItemDataRole::AccessibleTextRole).isValid() == false);
        CHECK(three.data(Qt::ItemDataRole::AccessibleTextRole).isValid() == false);

        // The rail of the log row shows the most severe marker among its child rows.
        CHECK(three.data(LoggingModelBase::MarkerRole).toInt() == static_cast<int>(areg::LogPriority::PrioMarkerError));
        CHECK(model.index(6, 0).data(LoggingModelBase::MarkerRole).toInt() == static_cast<int>(areg::LogPriority::PrioMarker));
        CHECK(model.index(4, 0).data(LoggingModelBase::MarkerRole).isValid() == false);
        const int rail{ model.findColumn(Column::LogColumnRail) };
        if (rail >= 0)
        {
            const QString tip{ model.index(2, rail).data(Qt::ItemDataRole::ToolTipRole).toString() };
            CHECK(tip.contains(rows.childRow(3u, 0).text) && tip.contains(rows.childRow(3u, 1).text));
        }

        // A change of the extension reaches the model through a refresh.
        int inserted{ 0 };
        int removed{ 0 };
        QObject::connect(&model, &QAbstractItemModel::rowsInserted, [&inserted](const QModelIndex& parent, int first, int last) { if (parent.isValid()) inserted += last - first + 1; });
        QObject::connect(&model, &QAbstractItemModel::rowsRemoved , [&removed ](const QModelIndex& parent, int first, int last) { if (parent.isValid()) removed  += last - first + 1; });
        rows.add(5u, 51u);
        model.refreshChildRows(5u);
        CHECK(inserted == 1);
        CHECK(model.rowCount(model.index(4, 0)) == 1);
        rows.removeOne(3u);
        model.refreshChildRows();
        CHECK(removed == 1);
        CHECK(model.rowCount(three) == 1);

        // Rows dropped at the front leave the child rows with their log rows.
        model.dropOldest(4u);
        CHECK(model.rowCount() == 6);
        CHECK(model.findChildParentRow(5u) == 0);
        CHECK(model.findChildParentRow(7u) == 2);
        CHECK(model.rowCount(model.index(2, 0)) == 1);
        CHECK(model.parent(model.index(0, 0, model.index(2, 0))) == model.index(2, 0));

        // A row the extension knew before it was loaded gets its child rows when it comes.
        rows.add(12u, 121u);
        model.refreshChildRows(12u);
        model.addRow(11u);
        model.addRow(12u);
        CHECK(model.rowCount(model.index(model.rowCount() - 1, 0)) == 1);

        model.removeChildRows(rows);
        CHECK(model.getChildParents().isEmpty());
        CHECK(model.rowCount(model.index(2, 0)) == 0);
    }

    std::printf("[filter] a child row is shown exactly when its log row is\n");
    {
        TestLogModel model;
        for (uint32_t id = 1u; id <= 10u; ++id)
            model.addRow(id, (id % 2u) == 0u ? areg::LogPriority::PrioError : areg::LogPriority::PrioInfo);

        TestChildRows rows;
        rows.add(3u, 31u);
        rows.add(4u, 41u);
        rows.add(4u, 42u);
        model.addChildRows(rows);

        LogViewerFilter filter(&model);
        RefuseRows refuse;
        refuse.mRefused.insert(3u);
        filter.addRowCondition(refuse);
        CHECK(filter.rowCount() == 9);
        const QModelIndex four{ filter.index(2, 0) };
        CHECK(four.data(LoggingModelBase::RowIdRole).toUInt() == 4u);
        CHECK(filter.rowCount(four) == 2);

        // The priority of a child row does not decide anything: the log row of priority Error is kept.
        filter.setViewPriority(static_cast<uint16_t>(areg::LogPriority::PrioError));
        CHECK(filter.rowCount() == 5);
        CHECK(filter.rowCount(filter.index(1, 0)) == 2);
        filter.setViewPriority(0u);

        ScopeLogViewerFilter scope(0u, &model);
        CHECK(scope.rowCount(scope.index(2, 0)) == 1);
        CHECK(scope.index(0, 0, scope.index(2, 0)).data(ScopeLogViewerFilter::RoleCallDepth).isValid() == false);
        CHECK(scope.toggleFold(scope.index(0, 0, scope.index(2, 0))) == false);
    }

    std::printf("[flat] the table list follows every change of the tree\n");
    {
        TestLogModel model;
        for (uint32_t id = 1u; id <= 20u; ++id)
            model.addRow(id);

        TestChildRows rows;
        rows.add(2u, 21u);
        rows.add(5u, 51u);
        rows.add(5u, 52u);
        rows.add(20u, 201u);
        model.addChildRows(rows);

        LogViewerFilter filter(&model);
        RefuseRows refuse;
        filter.addRowCondition(refuse);
        LogFlatRowsModel flat;
        flat.setSourceModel(&filter);
        SignalCopy copy(flat);

        CHECK(flat.rowCount() == 24);
        CHECK(flat.childRowTotal() == 4);
        CHECK(flatIsTree(flat, filter, copy));
        CHECK(flat.logModel() == &model);
        CHECK(flat.fromSourceRow(4) == 5);
        CHECK(flat.toSourceRow(6) == 4);
        CHECK(flat.toSourceRow(7) == 4);
        CHECK(flat.isChildRow(6) && flat.isChildRow(7) && (flat.isChildRow(8) == false));

        const QPersistentModelIndex twelve{ flat.index(rowOfId(flat, 12u), 0) };

        std::printf("  child rows added and removed\n");
        rows.add(9u, 91u);
        model.refreshChildRows(9u);
        CHECK(flatIsTree(flat, filter, copy));
        rows.add(5u, 53u);
        model.refreshChildRows(5u);
        CHECK(flatIsTree(flat, filter, copy));
        rows.removeOne(2u);
        model.refreshChildRows(2u);
        CHECK(flatIsTree(flat, filter, copy));
        CHECK(twelve.isValid() && (keyOf(flat, twelve.row()) == RowKey(12u, 0u)));

        std::printf("  log rows refused and taken back\n");
        const QPersistentModelIndex first{ flat.index(0, 1) };
        const QPersistentModelIndex gone{ flat.index(rowOfId(flat, 5u, 51u), 1) };
        const QPersistentModelIndex kept{ flat.index(rowOfId(flat, 20u, 201u), 1) };
        CHECK(first.isValid() && gone.isValid() && kept.isValid());
        refuse.mRefused = { 5u, 6u, 9u };
        filter.refreshRowConditions();
        CHECK(rowOfId(flat, 5u, 51u) < 0);
        CHECK(flatIsTree(flat, filter, copy));

        // A kept index of a child row goes with its log row, and takes no other place.
        CHECK(gone.isValid() == false);
        CHECK(first.isValid() && (first.row() == 0) && (first.column() == 1) && (keyOf(flat, first.row()) == RowKey(1u, 0u)));
        CHECK(kept.isValid() && (kept.column() == 1) && (keyOf(flat, kept.row()) == RowKey(20u, 201u)));
        refuse.mRefused = { 1u, 20u };
        filter.refreshRowConditions();
        CHECK(rowOfId(flat, 5u, 53u) > 0);
        CHECK(flatIsTree(flat, filter, copy));
        refuse.mRefused.clear();
        filter.refreshRowConditions();
        CHECK(flatIsTree(flat, filter, copy));

        std::printf("  log rows added at the end and dropped at the front\n");
        rows.add(22u, 221u);
        model.refreshChildRows(22u);
        model.addRow(21u);
        model.addRow(22u);
        CHECK(rowOfId(flat, 22u, 221u) == flat.rowCount() - 1);
        CHECK(flatIsTree(flat, filter, copy));
        model.dropOldest(5u);
        CHECK(rowOfId(flat, 5u, 51u) < 0);
        CHECK(flatIsTree(flat, filter, copy));
        CHECK(twelve.isValid() && (keyOf(flat, twelve.row()) == RowKey(12u, 0u)));

        std::printf("  child rows hidden and shown\n");
        flat.setChildRowsShown(false);
        CHECK(flat.rowCount() == filter.rowCount());
        CHECK(flat.childRowTotal() == 0);
        CHECK(flatIsTree(flat, filter, copy));
        rows.add(10u, 101u);
        model.refreshChildRows(10u);
        CHECK(flatIsTree(flat, filter, copy));
        flat.setChildRowsShown(true);
        CHECK(rowOfId(flat, 10u, 101u) > 0);
        CHECK(flatIsTree(flat, filter, copy));

        std::printf("  the extension removed\n");
        model.removeChildRows(rows);
        CHECK(flat.rowCount() == filter.rowCount());
        CHECK(flatIsTree(flat, filter, copy));
    }

    std::printf("[flat] a filter that adds and removes rows one run at a time\n");
    {
        TestLogModel model;
        for (uint32_t id = 1u; id <= 30u; ++id)
            model.addRow(id);

        TestChildRows rows;
        rows.add(4u, 41u);
        rows.add(7u, 71u);
        rows.add(7u, 72u);
        rows.add(16u, 161u);
        rows.add(29u, 291u);
        model.addChildRows(rows);

        QSortFilterProxyModel filter;
        filter.setSourceModel(&model);
        filter.setFilterKeyColumn(model.findColumn(Column::LogColumnMessage));
        LogFlatRowsModel flat;
        flat.setSourceModel(&filter);
        SignalCopy copy(flat);
        CHECK(flatIsTree(flat, filter, copy));

        const char* patterns[]{ "^(log [0-9]*[02468]|child .*)$", "^(log .*|child .*)$", "^(log [0-9]*[13579]|child .*)$", "^(log 1.*|child .*)$", "^(log .*|child .*)$" };
        for (const char* pattern : patterns)
        {
            filter.setFilterRegularExpression(QString::fromLatin1(pattern));
            CHECK(flatIsTree(flat, filter, copy));
        }

        CHECK(rowOfId(flat, 7u, 72u) == rowOfId(flat, 7u) + 2);
    }

    std::printf("[flat] the source of the list changes under it\n");
    {
        TestLogModel first;
        TestLogModel second;
        for (uint32_t id = 1u; id <= 5u; ++id)
        {
            first.addRow(id);
            second.addRow(id + 100u);
        }

        TestChildRows rows;
        rows.add(2u, 21u);
        rows.add(103u, 1031u);
        first.addChildRows(rows);
        second.addChildRows(rows);

        ScopeLogViewerFilter filter(0u, &first);
        LogFlatRowsModel flat;
        flat.setSourceModel(&filter);
        SignalCopy copy(flat);
        CHECK(flatIsTree(flat, filter, copy));
        CHECK(rowOfId(flat, 2u, 21u) == 2);

        filter.setSourceModel(&second);
        CHECK(flat.logModel() == &second);
        CHECK(rowOfId(flat, 103u, 1031u) == 3);
        CHECK(flatIsTree(flat, filter, copy));
    }

    std::printf("[flat] a long list maps every row both ways\n");
    {
        constexpr uint32_t Rows{ 100000u };
        TestLogModel model;
        for (uint32_t id = 1u; id <= Rows; ++id)
            model.addRow(id);

        TestChildRows rows;
        for (uint32_t id = 50u; id <= Rows; id += 100u)
            rows.add(id, id * 10u);

        model.addChildRows(rows);
        LogViewerFilter filter(&model);
        LogFlatRowsModel flat;
        flat.setSourceModel(&filter);

        CHECK(flat.rowCount() == static_cast<int>(Rows + (Rows / 100u)));
        int wrong{ 0 };
        for (int row = 0; row < flat.rowCount(); ++row)
        {
            const QModelIndex source{ flat.mapToSource(flat.index(row, 0)) };
            if (flat.mapFromSource(source).row() != row)
                ++wrong;
        }

        CHECK(wrong == 0);
    }

    std::printf("[flat] logs that arrive in blocks bring their child rows, in blocks smaller and larger than the number of log rows with them\n");
    {
        constexpr uint32_t Rows{ 100000u };
        constexpr uint32_t Parents{ Rows / 100u };
        TestLogModel model;
        TestChildRows rows;
        for (uint32_t id = 37u; id <= Rows; id += 100u)
            rows.add(id, id * 10u);

        model.addChildRows(rows);
        CountingFilter filter(&model);
        LogFlatRowsModel flat;
        flat.setSourceModel(&filter);

        // A second list over the same logs, for the check of its signals: reading rows is not counted.
        LogViewerFilter checked(&model);
        LogFlatRowsModel list;
        list.setSourceModel(&checked);
        SignalCopy copy(list);
        uint32_t next{ 1u };
        for ( ; next <= Rows / 2u; next += 50u)
            model.addRows(next, 50u);

        // The shorter list is walked: here the 50 new rows, not the 1000 rows with child rows.
        // A row costs at most two questions, its place and its parent.
        CHECK(filter.mAsked <= 2 * static_cast<qint64>(Rows / 2u));
        CHECK(flatIsTree(list, checked, copy));
        CHECK(flat.childRowTotal() == static_cast<int>(Parents / 2u));

        filter.mAsked = 0;
        for ( ; next <= Rows; next += 5000u)
            model.addRows(next, 5000u);

        // Here the rows with child rows, once per block, not the 5000 new rows.
        CHECK(filter.mAsked <= 2 * static_cast<qint64>(Parents) * (Rows / 10000u));
        CHECK(flat.childRowTotal() == static_cast<int>(Parents));
        CHECK(flat.rowCount() == static_cast<int>(Rows + Parents));
        CHECK(flatIsTree(list, checked, copy));
    }

    std::printf("\n%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
