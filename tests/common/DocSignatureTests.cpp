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
 *  \file        tests/common/DocSignatureTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The signature that names the content of a document in the logs.
 *
 *                 1. The signed text of a service interface and of a state machine.
 *                 2. Every document in the list of samples has the signature the list states.
 *                 3. A change that a recorded log depends on gives another signature.
 *                 4. Any other change, and the order of the declarations, gives the same one.
 *                 5. The document keeps its signature when it is saved.
 *
 *  Usage: lusan_doc_signature_tests [file with one document path per line]
 *         With a file, prints the signature of each document and checks nothing.
 *
 ************************************************************************/

#include "lusan/data/common/DocSignature.hpp"
#include "lusan/data/si/ServiceInterfaceData.hpp"
#include "lusan/data/sm/StateMachineData.hpp"

#include <QCoreApplication>
#include <QFile>
#include <QTemporaryDir>

#include <cstdio>

namespace
{
    const QString Samples{ QStringLiteral(LUSAN_TEST_DATA_DIR "/signature/") };

    int gChecks  { 0 };
    int gFailures{ 0 };

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    QByteArray readAll(const QString& path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    //!< The signature of the document, empty if it cannot be read.
    QString signatureOf(const QString& path)
    {
        if (path.endsWith(QStringLiteral(".fsml")))
        {
            StateMachineData machine;
            return machine.readFromFile(path) ? DocSignature::of(machine) : QString();
        }

        const ServiceInterfaceData service(path);
        return service.openSucceeded() ? DocSignature::of(service) : QString();
    }

    void testText(void)
    {
        std::printf("--- signed text\n");
        const ServiceInterfaceData service(Samples + QStringLiteral("Locker.siml"));
        check(DocSignature::textOf(service) ==
              "service Locker\n"
              "attribute battery:uint32\n"
              "attribute lock_state:LockState\n"
              "broadcast low_battery()\n"
              "request beep()->\n"
              "request open(user:String,code:uint32)->open\n"
              "response open(success:bool)\n", "the text of a service interface");

        StateMachineData machine;
        check(machine.readFromFile(Samples + QStringLiteral("Door.fsml")), "the state machine is read");
        check(DocSignature::textOf(machine) ==
              "machine Door\n"
              "attribute retries:uint32\n"
              "event Moved(position:uint32)\n"
              "state /Begin:Start:\n"
              "state /Closed:Normal:\n"
              "state /Moving:Normal:\n"
              "state Moving/Accelerate:Normal:\n"
              "state Moving/Last:History:\n"
              "state Moving/MovingBegin:Start:\n"
              "timer MoveTimeout\n"
              "transition Begin:Initial::->Closed\n"
              "transition Closed:External:Trigger:open->Moving\n"
              "transition Closed:Internal:Trigger:close->\n"
              "transition Moving:External:Event:Moved->Closed\n"
              "transition Moving:External:Timer:MoveTimeout->Closed\n"
              "transition MovingBegin:Initial::->Accelerate\n"
              "trigger close()\n"
              "trigger open(user:String,speed:uint32)\n", "the text of a state machine");
    }

    void testSamples(void)
    {
        std::printf("--- list of samples\n");
        int count = 0;
        for (const QByteArray& line : readAll(Samples + QStringLiteral("signature-samples.txt")).split('\n'))
        {
            const QList<QByteArray> fields = line.trimmed().split('\t');
            if (fields.size() == 2)
            {
                ++count;
                const QString actual = signatureOf(Samples + QString::fromUtf8(fields[1]));
                check(actual == QString::fromLatin1(fields[0]), qPrintable(QString::fromUtf8(fields[1]) + QStringLiteral(" has the signature ") + actual));
            }
        }

        check(count >= 2, "the list names both kinds of documents");
    }

    struct Change
    {
        const char* what;
        const char* from;
        const char* to;
        bool        isSame;
    };

    void testChanges(const QString& sample, const QString& copy, std::initializer_list<Change> changes)
    {
        std::printf("--- changes of %s\n", qPrintable(sample));
        const QByteArray source = readAll(Samples + sample).replace("\r\n", "\n");
        const QString expected  = signatureOf(Samples + sample);
        for (const Change& change : changes)
        {
            check(source.count(change.from) == 1, "the text to change is there once");
            QFile file(copy);
            check(file.open(QIODevice::WriteOnly) && (file.write(QByteArray(source).replace(change.from, change.to)) > 0), "the changed document is written");
            file.close();
            const QString actual = signatureOf(copy);
            check((actual.size() == 8) && ((actual == expected) == change.isSame), change.what);
        }
    }

    void testSaved(const QString& dir)
    {
        std::printf("--- saved documents\n");
        ServiceInterfaceData service(Samples + QStringLiteral("Locker.siml"));
        const QString siml = dir + QStringLiteral("/saved.siml");
        check(service.writeToFile(siml) && (signatureOf(siml) == signatureOf(Samples + QStringLiteral("Locker.siml"))), "a saved service interface keeps its signature");

        StateMachineData machine;
        const QString fsml = dir + QStringLiteral("/saved.fsml");
        check(machine.readFromFile(Samples + QStringLiteral("Door.fsml")) && machine.writeToFile(fsml), "the state machine is saved");
        check(signatureOf(fsml) == signatureOf(Samples + QStringLiteral("Door.fsml")), "a saved state machine keeps its signature");
    }
}

int main(int argc, char* argv[])
{
    QCoreApplication app(argc, argv);
    if (argc > 1)
    {
        for (const QByteArray& line : readAll(QString::fromLocal8Bit(argv[1])).split('\n'))
        {
            const QByteArray path = line.trimmed();
            if (path.isEmpty() == false)
            {
                const QString signature = signatureOf(QString::fromUtf8(path));
                std::printf("SIG\t%s\t%s\n", signature.isEmpty() ? "refused" : qPrintable(signature), path.constData());
            }
        }

        return 0;
    }

    QTemporaryDir dir;
    testText();
    testSamples();
    testChanges(QStringLiteral("Locker.siml"), dir.filePath(QStringLiteral("changed.siml")),
    {
          { "another description"        , "Opens a locker with a code."       , "Something else"                      , true  }
        , { "another version"            , "Version=\"1.0.0\""                , "Version=\"2.1.0\""                 , true  }
        , { "a private interface"        , "Category=\"Public\""              , "Category=\"Private\""              , true  }
        , { "another notification"       , "Notify=\"Always\""                , "Notify=\"OnChange\""               , true  }
        , { "values kept out of the logs", "Name=\"low_battery\""             , "Name=\"low_battery\" LogValue=\"false\"", true }
        , { "another ID"                 , "ID=\"13\""                        , "ID=\"77\""                         , true  }
        , { "another value of a type"    , "Name=\"Closed\""                  , "Name=\"Shut\""                     , true  }
        , { "another service name"       , "Name=\"Locker\""                  , "Name=\"Safe\""                     , false }
        , { "another request name"       , "Name=\"beep\""                    , "Name=\"ring\""                     , false }
        , { "a request without a response", " Response=\"open\""              , ""                                  , false }
        , { "another kind of method"     , "MethodType=\"Broadcast\""         , "MethodType=\"Response\""           , false }
        , { "another parameter name"     , "Name=\"code\""                    , "Name=\"pin\""                      , false }
        , { "another parameter type"     , "Name=\"code\" DataType=\"uint32\""   , "Name=\"code\" DataType=\"uint16\""   , false }
        , { "another attribute type"     , "Name=\"battery\" DataType=\"uint32\"", "Name=\"battery\" DataType=\"uint8\"" , false }
    });
    testChanges(QStringLiteral("Door.fsml"), dir.filePath(QStringLiteral("changed.fsml")),
    {
          { "another description"        , "Opens and closes a door."         , "Something else"                      , true  }
        , { "another timeout"            , "Timeout=\"300\""                  , "Timeout=\"900\""                   , true  }
        , { "another start value"        , "Value=\"0\""                      , "Value=\"3\""                       , true  }
        , { "another action name"        , "Name=\"motor_on\""                , "Name=\"motor_start\""              , true  }
        , { "another history depth"      , "HistoryDepth=\"Shallow\""         , "HistoryDepth=\"Deep\""             , true  }
        , { "a kind that is not stated"  , "ID=\"21\" Kind=\"Initial\""       , "ID=\"21\""                         , true  }
        , { "an old start transition"    , "ID=\"21\" Kind=\"Initial\""       , "ID=\"21\" StimulusKind=\"Trigger\" Stimulus=\"\"", true }
        , { "another state name"         , "Name=\"Accelerate\""              , "Name=\"Run\""                      , false }
        , { "another target"             , "Stimulus=\"MoveTimeout\" To=\"22\"", "Stimulus=\"MoveTimeout\" To=\"25\"", false }
        , { "another stimulus"           , "Stimulus=\"close\""               , "Stimulus=\"open\""                 , false }
        , { "another timer name"         , "<Timer ID=\"5\" Name=\"MoveTimeout\"", "<Timer ID=\"5\" Name=\"Late\""  , false }
        , { "another event parameter"    , "Name=\"position\" DataType=\"uint32\"", "Name=\"position\" DataType=\"uint16\"", false }
        , { "another trigger parameter"  , "Name=\"speed\""                   , "Name=\"force\""                    , false }
    });

    // The two declarations change their places, the parameters of a method must not.
    const QByteArray first ("        <Attribute ID=\"5\" Name=\"lock_state\" DataType=\"LockState\" Notify=\"OnChange\"/>\n");
    const QByteArray second("        <Attribute ID=\"6\" Name=\"battery\" DataType=\"uint32\" Notify=\"Always\"/>\n");
    const QByteArray user  ("                <Parameter ID=\"8\" Name=\"user\" DataType=\"String\"/>\n");
    const QByteArray code  ("                <Parameter ID=\"9\" Name=\"code\" DataType=\"uint32\"/>\n");
    const QByteArray attributes = first + second, swappedAttributes = second + first;
    const QByteArray params = user + code, swappedParams = code + user;
    testChanges(QStringLiteral("Locker.siml"), dir.filePath(QStringLiteral("order.siml")),
    {
          { "another order of attributes", attributes.constData(), swappedAttributes.constData(), true  }
        , { "another order of parameters", params.constData()    , swappedParams.constData()    , false }
    });

    testSaved(dir.path());

    std::printf("Done: %d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
