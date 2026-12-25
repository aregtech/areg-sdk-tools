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
 *  \file        tests/log/LogFilterTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Checks the values the column filters offer, that a picked value stays picked,
 *               and that a filter change on a large log tests each row at most once.
 *
 *  Usage: lusan_log_filter_tests
 *
 ************************************************************************/

#include "tests/common/UiTestEnv.hpp"

#include "areg/component/ServiceDefs.hpp"
#include "areg/logging/LoggingDefs.hpp"

#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"
#include "lusan/model/log/ScopeLogViewerFilter.hpp"
#include "lusan/view/log/LogFilterWidgets.hpp"
#include "lusan/view/log/LogHeaderItem.hpp"
#include "lusan/view/log/LogTableHeader.hpp"

#include <QApplication>
#include <QListWidget>
#include <QStringList>
#include <QTableView>

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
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

    using eColumn = LoggingModelBase::eColumn;

    //!< Builds one log entry in the layout the archive reader produces.
    areg::SharedBuffer makeEntry( ITEM_ID cookie, const char* module, ITEM_ID threadId, const char* thread
                                , uint32_t scopeId, areg::LogPriority prio, TIME64 timestamp, const std::string& message)
    {
        areg::LogEntry entry{ };
        entry.logMsgType     = areg::LogMessageType::MessageText;
        entry.logMessagePrio = prio;
        entry.logDataType    = areg::LogDataType::Remote;
        entry.logCookie      = cookie;
        entry.logModuleId    = cookie;
        entry.logThreadId    = threadId;
        entry.logScopeId     = scopeId;
        entry.logTimestamp   = timestamp;
        entry.logReceived    = timestamp;
        entry.logModuleLen   = static_cast<uint32_t>(std::strlen(module));
        entry.logThreadLen   = static_cast<uint32_t>(std::strlen(thread));
        entry.logMessageLen  = static_cast<uint32_t>(message.size());
        std::memcpy(entry.logModule , module         , entry.logModuleLen  + 1u);
        std::memcpy(entry.logThread , thread         , entry.logThreadLen  + 1u);
        std::memcpy(entry.logMessage, message.c_str(), entry.logMessageLen + 1u);

        const uint32_t entrySize{ areg::log_entry_size(entry) };
        areg::SharedBuffer buffer;
        buffer.reserve(static_cast<uint32_t>(sizeof(areg::LogEntry)), false);
        buffer.set_size_used(static_cast<uint32_t>(sizeof(areg::LogEntry)));
        buffer.move_to_begin();
        std::memcpy(buffer.buffer(), &entry, entrySize);
        buffer.set_size_used(entrySize);
        return buffer;
    }

    areg::ConnectedInstance makeInstance(ITEM_ID cookie, const char* name)
    {
        areg::ConnectedInstance result;
        result.ciCookie   = cookie;
        result.ciInstance = name;
        return result;
    }

    //!< A live log model filled by hand instead of by a collector.
    class TestLiveModel : public LiveLogsModel
    {
    public:
        void addEntries(std::vector<areg::SharedBuffer>&& entries)
        {
            std::vector<uint32_t> ids(entries.size(), 0u);
            appendLogBatch(std::move(entries), std::move(ids), mLoadGeneration);
        }

        void dropEveryRow(void)
        {
            evictOldest(static_cast<uint32_t>(rowCount()));
        }

        //!< Reports processes as gone, the way the collector does when they exit.
        void disconnectInstances(const std::vector<areg::ConnectedInstance>& instances)
        {
            QMetaObject::invokeMethod( this, "slotLogInstancesDisconnect", Qt::ConnectionType::DirectConnection
                                     , Q_ARG(std::vector<areg::ConnectedInstance>, instances));
        }
    };

    //!< Counts the log rows a filter tests.
    template<class Filter>
    class CountingFilter : public Filter
    {
    public:
        using Filter::Filter;

        bool filterAcceptsRow(int row, const QModelIndex& parent) const override
        {
            mTested += parent.isValid() ? 0 : 1;
            return Filter::filterAcceptsRow(row, parent);
        }

        mutable int     mTested { 0 };
    };

    //!< A table with the filter header of the log window over a log model.
    struct Window
    {
        explicit Window(LoggingModelBase& model)
            : filter(&model)
            , table ( )
            , header(new LogTableHeader(&table, &model))
        {
            table.setHorizontalHeader(header);
            table.setModel(&filter);
            QObject::connect(header, &LogTableHeader::signalComboFilterChanged, &filter
                            , [this](eColumn column, const QList<NELusanCommon::FilterData>& items) {
                                filter.setComboFilter(column, items);
                            });
        }

        ~Window(void)
        {
            table.setModel(nullptr);
        }

        template<class Panel>
        QListWidget* open(eColumn column)
        {
            header->showFilterPanel(column);
            QApplication::processEvents();
            Panel* panel{ header->findChild<Panel*>() };
            return (panel != nullptr ? panel->template findChild<QListWidget*>() : nullptr);
        }

        template<class Panel>
        void close(void)
        {
            Panel* panel{ header->findChild<Panel*>() };
            if (panel != nullptr)
            {
                panel->hide();
            }

            QApplication::processEvents();
        }

        CountingFilter<LogViewerFilter> filter;
        QTableView      table;
        LogTableHeader* header;
    };

    QStringList labelsOf(const QListWidget* list)
    {
        QStringList result;
        for (int i = 0; (list != nullptr) && (i < list->count()); ++i)
        {
            result.append(list->item(i)->text());
        }

        return result;
    }

    QStringList pickedOf(const QListWidget* list)
    {
        QStringList result;
        for (int i = 0; (list != nullptr) && (i < list->count()); ++i)
        {
            if (list->item(i)->checkState() == Qt::CheckState::Checked)
            {
                result.append(list->item(i)->text());
            }
        }

        return result;
    }

    void pick(QListWidget* list, const QString& label)
    {
        for (int i = 0; (list != nullptr) && (i < list->count()); ++i)
        {
            if (list->item(i)->text() == label)
            {
                list->item(i)->setCheckState(Qt::CheckState::Checked);
            }
        }
    }

    //!< Two processes, 256 and 257, with three rows each.
    void fillTwoProcesses(TestLiveModel& model)
    {
        model.addInstances({ makeInstance(256u, "server"), makeInstance(257u, "client") }, true);
        std::vector<areg::SharedBuffer> logs;
        for (uint32_t i = 0u; i < 6u; ++i)
        {
            const bool server{ (i % 2u) == 0u };
            logs.push_back(makeEntry( server ? 256u : 257u, server ? "server" : "client"
                                    , server ? 900u : 100u, server ? "alpha" : "zulu"
                                    , 1u, areg::LogPriority::PrioInfo, 1000u + i, "row " + std::to_string(i)));
        }

        model.addEntries(std::move(logs));
    }
}

#define CHECK(cond)  check((cond), #cond)

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QApplication app(argc, argv);
    qRegisterMetaType<std::vector<areg::ConnectedInstance>>("std::vector<areg::ConnectedInstance>");

    std::printf("[source id] a picked value is still picked when the panel opens again\n");
    {
        TestLiveModel model;
        fillTwoProcesses(model);
        Window window(model);

        QListWidget* list{ window.open<LogSourceIdComboFilter>(eColumn::LogColumnSourceId) };
        CHECK(labelsOf(list) == QStringList({ "256", "257" }));
        pick(list, "256");
        CHECK(window.filter.rowCount() == 3);
        window.close<LogSourceIdComboFilter>();
        CHECK(window.filter.rowCount() == 3);

        list = window.open<LogSourceIdComboFilter>(eColumn::LogColumnSourceId);
        CHECK(pickedOf(list) == QStringList({ "256" }));
        CHECK(window.filter.rowCount() == 3);
        window.close<LogSourceIdComboFilter>();
    }

    std::printf("[source id] a process that exited keeps its rows, its value and the filter on it\n");
    {
        TestLiveModel model;
        fillTwoProcesses(model);
        Window window(model);

        pick(window.open<LogSourceIdComboFilter>(eColumn::LogColumnSourceId), "256");
        window.close<LogSourceIdComboFilter>();
        model.disconnectInstances({ makeInstance(256u, "server") });
        CHECK(window.filter.rowCount() == 3);

        QListWidget* list{ window.open<LogSourceIdComboFilter>(eColumn::LogColumnSourceId) };
        CHECK(pickedOf(list) == QStringList({ "256" }));
        CHECK(window.filter.rowCount() == 3);
        window.close<LogSourceIdComboFilter>();

        // The value is offered as well to a reader who did not pick it before.
        list = window.open<LogSourceComboFilter>(eColumn::LogColumnSource);
        CHECK(labelsOf(list).contains("server (256)"));
        CHECK(labelsOf(list).contains("client (257)"));
        window.close<LogSourceComboFilter>();
    }

    std::printf("[source id] a pick stays when the log holds no row of it any more\n");
    {
        TestLiveModel model;
        fillTwoProcesses(model);
        Window window(model);

        pick(window.open<LogThreadIdComboFilter>(eColumn::LogColumnThreadId), "900");
        window.close<LogThreadIdComboFilter>();
        model.dropEveryRow();

        QListWidget* list{ window.open<LogThreadIdComboFilter>(eColumn::LogColumnThreadId) };
        CHECK(pickedOf(list) == QStringList({ "900" }));
        CHECK(window.filter.hasColumnFilters());
        window.close<LogThreadIdComboFilter>();
    }

    std::printf("[thread] a thread is listed with its own name and filters its own rows\n");
    {
        TestLiveModel model;
        fillTwoProcesses(model);
        Window window(model);

        // The order of the names is the reverse of the order of the ids here.
        QListWidget* list{ window.open<LogThreadComboFilter>(eColumn::LogColumnThread) };
        CHECK(labelsOf(list) == QStringList({ "alpha (900)", "zulu (100)" }));
        pick(list, "alpha (900)");
        CHECK(window.filter.rowCount() == 3);

        bool onlyAlpha{ window.filter.rowCount() > 0 };
        for (int row = 0; row < window.filter.rowCount(); ++row)
        {
            const areg::LogEntry* entry{ model.getLogData(window.filter.mapToSource(window.filter.index(row, 0)).row()) };
            onlyAlpha = onlyAlpha && (entry != nullptr) && (std::strcmp(entry->logThread, "alpha") == 0);
        }

        CHECK(onlyAlpha);
        window.close<LogThreadComboFilter>();

        // Two threads of the same name are two values.
        std::vector<areg::SharedBuffer> more;
        more.push_back(makeEntry(257u, "client", 101u, "zulu", 1u, areg::LogPriority::PrioInfo, 2000u, "more"));
        model.addEntries(std::move(more));
        list = window.open<LogThreadComboFilter>(eColumn::LogColumnThread);
        CHECK(labelsOf(list) == QStringList({ "alpha (900)", "zulu (100)", "zulu (101)" }));
        window.close<LogThreadComboFilter>();

        list = window.open<LogThreadIdComboFilter>(eColumn::LogColumnThreadId);
        CHECK(labelsOf(list) == QStringList({ "100", "101", "900" }));
        window.close<LogThreadIdComboFilter>();
    }

    std::printf("[name] a filter by name finds each run of a process\n");
    {
        TestLiveModel model;
        fillTwoProcesses(model);
        std::vector<areg::SharedBuffer> more;
        more.push_back(makeEntry(300u, "server", 901u, "alpha", 1u, areg::LogPriority::PrioInfo, 2000u, "second run"));
        more.push_back(makeEntry(300u, "server", 902u, "beta" , 1u, areg::LogPriority::PrioInfo, 2001u, "second run"));
        model.addEntries(std::move(more));
        Window window(model);
        CountingFilter<LogViewerFilter>& filter{ window.filter };
        const auto named = [](const char* process, const char* thread) {
                return NELusanCommon::FilterList{ NELusanCommon::FilterData{ "name", std::make_any<NELusanCommon::sLogOwner>(NELusanCommon::sLogOwner{ process, thread }), true } };
            };

        filter.setComboFilter(eColumn::LogColumnSource, named("server", ""));
        CHECK(filter.rowCount() == 5);
        filter.setComboFilter(eColumn::LogColumnThread, named("server", "alpha"));
        CHECK(filter.rowCount() == 4);
        filter.setComboFilter(eColumn::LogColumnSource, { });
        filter.setComboFilter(eColumn::LogColumnThread, named("", "zulu"));
        CHECK(filter.rowCount() == 3);
        filter.setComboFilter(eColumn::LogColumnThread, named("server", "zulu"));
        CHECK(filter.rowCount() == 0);
        filter.setComboFilter(eColumn::LogColumnThread, { });

        LogViewerFilter::sIsolation only;
        only.kind  = LogViewerFilter::eIsolation::IsolationThread;
        only.owner = NELusanCommon::sLogOwner{ "server", "beta" };
        filter.setIsolation(only);
        CHECK(filter.rowCount() == 1);
        only.kind  = LogViewerFilter::eIsolation::IsolationProcess;
        only.owner = NELusanCommon::sLogOwner{ "client", "" };
        filter.setIsolation(only);
        CHECK(filter.rowCount() == 3);
        filter.clearIsolation();

        // Several changes ask the rows once, when the last holder is gone.
        filter.mTested = 0;
        {
            const LogViewerFilter::Hold outer(filter);
            {
                const LogViewerFilter::Hold inner(filter);
                filter.setComboFilter(eColumn::LogColumnSource, named("server", ""));
            }

            filter.setComboFilter(eColumn::LogColumnThread, named("", "alpha"));
            CHECK(filter.mTested == 0);
        }

        CHECK((filter.rowCount() == 4) && (filter.mTested == model.rowCount()));
        filter.mTested = 0;
        {
            const LogViewerFilter::Hold unused(filter);
        }

        CHECK((filter.rowCount() == 4) && (filter.mTested == 0));
    }

    std::printf("[large] a filter change on a large log tests each row at most once\n");
    {
        constexpr int rows{ 60000 };
        constexpr areg::LogPriority prios[]{ areg::LogPriority::PrioDebug, areg::LogPriority::PrioInfo, areg::LogPriority::PrioWarning, areg::LogPriority::PrioError };

        TestLiveModel model;
        std::vector<areg::SharedBuffer> logs;
        logs.reserve(static_cast<size_t>(rows));
        for (int i = 0; i < rows; ++i)
        {
            const uint32_t at{ static_cast<uint32_t>(i) };
            logs.push_back(makeEntry( 256u + (at % 4u), "target", 10u + (at % 9u), "worker", 1u + (at % 50u), prios[at % 4u]
                                    , 1000000u + at, "message " + std::to_string(i)));
        }

        model.addEntries(std::move(logs));
        Window window(model);
        CountingFilter<LogViewerFilter>& filter{ window.filter };
        CHECK(filter.rowCount() == rows);

        const auto measure = [](const char* what, auto& shown, int expected, const std::function<void()>& change) {
                shown.mTested = 0;
                change();
                const int kept{ shown.rowCount() };
                check(kept == expected, what);
                std::printf("  %-22s kept %7d, tested %7d\n", what, kept, shown.mTested);
                CHECK(shown.mTested <= rows);
            };

        int errors{ 0 };
        int scopeOneOfFirst{ 0 };
        for (int i = 0; i < rows; ++i)
        {
            errors          += (i % 4) == 3 ? 1 : 0;
            scopeOneOfFirst += (((i % 4) == 0) && ((i % 50) == 0)) ? 1 : 0;
        }

        const NELusanCommon::FilterList onlyErrors{ NELusanCommon::FilterData{ "Error", std::make_any<uint16_t>(static_cast<uint16_t>(areg::LogPriority::PrioError)), true } };
        measure("priority on"   , filter, errors, [&]() { filter.setComboFilter(eColumn::LogColumnPriority, onlyErrors); });
        measure("priority off"  , filter, rows  , [&]() { filter.setComboFilter(eColumn::LogColumnPriority, { }); });
        measure("message on"    , filter, rows  , [&]() { filter.setTextFilter(eColumn::LogColumnMessage, "MESSAGE", false, false, false); });
        measure("message off"   , filter, rows  , [&]() { filter.setTextFilter(eColumn::LogColumnMessage, QString(), false, false, false); });
        measure("scope hidden"  , filter, rows - scopeOneOfFirst, [&]() { model.setScopesRefused(256u, QSet<uint32_t>{ 1u }, true, 0); });
        measure("scope shown"   , filter, rows  , [&]() { model.setScopesRefused(256u, QSet<uint32_t>{ 1u }, false, 0); });

        QSet<uint32_t> everyOther;
        for (uint32_t scope = 1u; scope <= 50u; scope += 2u)
        {
            everyOther.insert(scope);
        }

        // Cookie 256 only writes in the odd scopes, so hiding them hides the process.
        measure("process hidden", filter, rows - ((rows + 3) / 4), [&]() { model.setScopesRefused(256u, everyOther, true, 0); });
        measure("process shown" , filter, rows  , [&]() { model.setScopesRefused(256u, everyOther, false, 0); });

        CountingFilter<ScopeLogViewerFilter> output;
        output.setScopeFilter(&model, 1u, 0u, 10u, 256u);
        output.filterData(ScopeLogViewerFilter::eDataFilter::NoFilter);
        CHECK(output.rowCount() == rows);
        measure("only problems" , output, rows / 2, [&]() { output.setInterestingOnly(true, 0u); });
        measure("every row"     , output, rows    , [&]() { output.setInterestingOnly(false, 0u); });
        output.setSourceModel(nullptr);
    }

    std::printf("Checks: %d, Failures: %d\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
