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
 *  \file        tests/log/ScopePriorityTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Tests of reading and setting all scope priorities of a running process.
 *
 *  Usage: lusan_scope_priority_tests
 *
 ************************************************************************/

#include "lusan/model/log/LiveLogsModel.hpp"
#include "lusan/model/log/LiveScopesModel.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>

#include <cstdio>
#include <string>
#include <vector>

namespace
{
    int gChecks = 0;
    int gFailures = 0;

    void check(bool condition, const char* what, int line)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] line %d: %s\n", line, what);
        }
    }

    #define CHECK(cond)  check((cond), #cond, __LINE__)

    using Priorities = LoggingScopesModelBase::ScopePriorities;

    constexpr uint32_t bits(areg::LogPriority prio)
    {
        return static_cast<uint32_t>(prio);
    }

    constexpr uint32_t  Off     { bits(areg::LogPriority::PrioNotset) };
    constexpr uint32_t  Lines   { bits(areg::LogPriority::PrioScope) };
    constexpr uint32_t  Error   { bits(areg::LogPriority::PrioFatal) | bits(areg::LogPriority::PrioError) };
    constexpr uint32_t  Info    { Error | bits(areg::LogPriority::PrioWarning) | bits(areg::LogPriority::PrioInfo) };
    constexpr uint32_t  All     { bits(areg::LogPriority::PrioScopeLogs) };

    //!< The model of the live scopes that keeps the requests instead of sending them.
    class TestScopes : public LiveScopesModel
    {
    public:
        struct sRequest
        {
            ITEM_ID     target;
            Priorities  priorities;
        };

        QList<sRequest> requests;

    protected:
        bool sendScopePriorities(const ScopeRoot& root, const ScopePriorities& priorities) override
        {
            requests.append(sRequest{ root.getRootId(), priorities });
            return true;
        }
    };

    struct Scope
    {
        const char* name;
        uint32_t    prio;
    };

    //!< Reports a process and its scopes, as the log collector does.
    void connectProcess(LiveLogsModel& logs, ITEM_ID cookie, const char* name, const std::vector<Scope>& scopes)
    {
        areg::ConnectedInstance instance;
        instance.ciSource    = areg::MessageSource::SourceClient;
        instance.ciBitness   = areg::InstanceBitness::Bitness64;
        instance.ciCookie    = cookie;
        instance.ciTimestamp = 1;
        instance.ciInstance  = name;
        instance.ciLocation  = std::string(name) + std::to_string(cookie);
        emit logs.signalInstanceAvailable(std::vector<areg::ConnectedInstance>{ instance });

        std::vector<areg::ScopeEntry> entries;
        for (const Scope& scope : scopes)
        {
            areg::ScopeEntry entry;
            entry.scopeName = scope.name;
            entry.scopePrio = scope.prio;
            entry.scopeId   = static_cast<uint32_t>(entries.size()) + 1u;
            entries.push_back(entry);
        }

        emit logs.signalScopesAvailable(cookie, entries);
        QApplication::processEvents();
    }

    struct Session
    {
        Session(void)
        {
            scopes.setLoggingModel(&logs);
            scopes.setupModel();
        }

        ~Session(void)
        {
            scopes.setLoggingModel(nullptr);
        }

        LiveLogsModel   logs;
        TestScopes      scopes;
    };
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QApplication app(argc, argv);

    std::printf("[read] scopes of one priority are one entry, others are named one by one\n");
    {
        Session session;
        connectProcess(session.logs, 1u, "app", { { "net_tcp.send", Info }, { "net_tcp.recv", Info }, { "net_udp.send", Info }, { "main", Info } });
        CHECK(session.scopes.scopePriorities(1u) == (Priorities{ { QString(), Info } }));

        connectProcess(session.logs, 2u, "app", { { "net_tcp.send", Info }, { "net_tcp.recv", Info }, { "net_udp.send", All }, { "main", Off } });
        CHECK(session.scopes.scopePriorities(2u) == (Priorities{ { "net_tcp_", Info }, { "net_udp_", All }, { "main", Off } }));
        CHECK(session.scopes.scopePriorities(3u).isEmpty());
    }

    std::printf("[set] each scope takes the nearest entry, the others stay\n");
    {
        Session session;
        connectProcess(session.logs, 1u, "app", { { "net_tcp.send", All }, { "net_tcp.recv", All }, { "net_udp.send", All }, { "main", All } });
        const Priorities wanted{ { "net_", Error }, { "net_tcp.recv", Info | Lines } };
        CHECK(session.scopes.countOtherPriorities(1u, wanted) == 3);
        CHECK(session.scopes.requests.isEmpty());
        CHECK(session.scopes.setScopePriorities(1u, wanted) == 3);
        const Priorities now{ { "main", All }, { "net_tcp.recv", Info | Lines }, { "net_tcp.send", Error }, { "net_udp_", Error } };
        CHECK(session.scopes.scopePriorities(1u) == now);
        CHECK((session.scopes.requests.size() == 1) && (session.scopes.requests.first().target == 1u) && (session.scopes.requests.first().priorities == now));
        CHECK((session.scopes.countOtherPriorities(1u, wanted) == 0) && (session.scopes.setScopePriorities(1u, wanted) == 0) && (session.scopes.requests.size() == 1));

        // One single priority takes the scope lines away.
        const Priorities single{ { QString(), bits(areg::LogPriority::PrioError) } };
        CHECK((session.scopes.setScopePriorities(1u, single) == 4) && (session.scopes.scopePriorities(1u) == single));
        const Priorities off{ { QString(), Off } };
        CHECK((session.scopes.setScopePriorities(1u, off) == 4) && (session.scopes.scopePriorities(1u) == off));
        CHECK((session.scopes.setScopePriorities(1u, Priorities{ { "gone_", All }, { "net_tcp.gone", All } }) == 0) && (session.scopes.scopePriorities(1u) == off));
    }

    std::printf("[names] a request names the scopes in a group and those in its groups\n");
    {
        using Names = QList<QPair<QString, uint32_t>>;
        CHECK(LiveScopesModel::requestNames(Priorities{ { QString(), Info } }) == (Names{ { "*", Info } }));
        CHECK(LiveScopesModel::requestNames(Priorities{ { "net_tcp_", Info }, { "net_tcp.send_", All } }) == (Names{ { "net_tcp.send_", All }, { "net_tcp_*", Info }, { "net_tcp.*", Info } }));
    }

    std::printf("[group] a priority set on a group reaches the scopes directly in it\n");
    {
        Session session;
        connectProcess(session.logs, 1u, "app", { { "net_tcp.send", Error }, { "net_tcp_ssl.open", Error }, { "main.run", Error } });
        const QModelIndex process{ session.scopes.targetIndex(1u) };
        QModelIndex net;
        for (int row = 0; row < session.scopes.rowCount(process); ++row)
        {
            const QModelIndex child{ session.scopes.index(row, process.column(), process) };
            net = (child.data().toString().startsWith(QStringLiteral("net")) ? child : net);
        }

        CHECK(net.isValid());
        const auto names{ [&session]() { return LiveScopesModel::requestNames(session.scopes.requests.last().priorities); } };
        CHECK(session.scopes.setLogPriority(net, Info) && (session.scopes.requests.size() == 1));
        CHECK(names().contains(QPair<QString, uint32_t>("net_*", Info)) && names().contains(QPair<QString, uint32_t>("net.*", Info)));

        const QModelIndex tcp{ session.scopes.index(0, net.column(), net) };
        CHECK(session.scopes.addLogPriority(tcp, Lines) && (session.scopes.requests.size() == 2));
        const Priorities raised{ session.scopes.scopePriorities(1u) };
        CHECK(raised == (Priorities{ { "main_", Error }, { "net_", Info | Lines } }));

        // Each scope below the group is named by the request.
        for (const char* name : { "net_tcp.send", "net_tcp_ssl.open" })
        {
            bool isNamed{ false };
            for (const QPair<QString, uint32_t>& entry : names())
            {
                const bool isGroup{ entry.first.endsWith(QChar('*')) };
                isNamed = isNamed || (isGroup ? QString(name).startsWith(entry.first.chopped(1)) : (entry.first == name));
            }

            CHECK(isNamed);
        }
    }

    std::printf("[raise] a raise that waits to go back does not undo what is set later\n");
    {
        Session session;
        connectProcess(session.logs, 1u, "app", { { "main", Error } });
        connectProcess(session.logs, 2u, "app", { { "main", Error } });
        session.scopes.scheduleRevert(session.scopes.targetIndex(1u), Error, 3600000);
        session.scopes.scheduleRevert(session.scopes.targetIndex(2u), Error, 3600000);
        CHECK(session.scopes.tempRaiseCount() == 2);
        CHECK((session.scopes.setScopePriorities(1u, Priorities{ { QString(), All } }) == 1) && (session.scopes.tempRaiseCount() == 1));
        CHECK(session.scopes.scopePriorities(2u) == (Priorities{ { QString(), Error } }));
    }

    std::printf("[stopped] a stopped or closed process is left alone\n");
    {
        Session session;
        connectProcess(session.logs, 1u, "app", { { "main", Error } });
        CHECK(session.scopes.canSetPriorities(1u) && (session.scopes.canSetPriorities(9u) == false));
        ScopeRoot* root{ session.logs.getRootList().front() };
        root->setSourceState(areg::LogSourceState::Stopped, 0u);
        CHECK((session.scopes.canSetPriorities(1u) == false) && (session.scopes.setScopePriorities(1u, Priorities{ { QString(), All } }) == -1));
        root->setSourceState(areg::LogSourceState::Paused, 0u);
        CHECK(session.scopes.canSetPriorities(1u));
        root->setConnected(false);
        CHECK((session.scopes.setScopePriorities(1u, Priorities{ { QString(), All } }) == -1) && session.scopes.requests.isEmpty());
    }

    std::printf("Checks: %d, Failures: %d\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
