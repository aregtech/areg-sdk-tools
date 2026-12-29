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
 *  \file        tests/sm/SMLargeDocumentTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The work the frequent interactions cause on a document with hundreds of states
 *               across four levels, compared with a document of ten states: the signals an edit
 *               sends, the canvas items it builds again and the scenes a level switch builds.
 *               Counted, never timed, so the result is the same on any machine.
 *
 *  Usage: lusan_sm_large_document [output dir]
 *
 ************************************************************************/

#include "lusan/data/sm/SMLayoutData.hpp"
#include "lusan/data/sm/SMMethodKind.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/SMTransition.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/common/DocModelNotifier.hpp"
#include "lusan/model/sm/SMLayoutCommands.hpp"
#include "lusan/model/sm/SMSelectionModel.hpp"
#include "lusan/model/sm/SMStateCommands.hpp"
#include "lusan/model/sm/SMValidator.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMScene.hpp"
#include "lusan/view/sm/SMSceneManager.hpp"
#include "lusan/view/sm/SMStateItem.hpp"

#include "tests/common/TestFolder.hpp"
#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QDir>
#include <QHash>
#include <QUndoStack>

#include <cstdio>
#include <functional>
#include <memory>

namespace
{
    //!< The large document: a wide root level and nested levels below it.
    constexpr int ROOT_STATES       { 200 };
    constexpr int COMPOSITE_COUNT   { 4   };
    constexpr int NESTED_STATES     { 50  };
    constexpr int DEEP_STATES       { 50  };
    //!< The small document the large one is compared against.
    constexpr int SMALL_STATES      { 10  };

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

    //!< Fills a level with `count` states in a grid, each with a transition to its successor,
    //!< and gives every state a Node layout entry so nothing is auto-placed while measuring.
    void fillLevel(StateMachineData& data, SMStateData& level, const QString& prefix, int count)
    {
        QList<SMStateEntry*> created;
        created.reserve(count);
        for (int i = 0; i < count; ++i)
        {
            const SMStateEntry::eStateKind kind = (i == 0) ? SMStateEntry::eStateKind::Start
                                                           : SMStateEntry::eStateKind::Normal;
            SMStateEntry* state = level.createState(prefix + QString::number(i), kind);
            if (state == nullptr)
            {
                continue;
            }

            created.append(state);
            SMLayoutNode& node = data.getLayout().addNode(state->getId());
            node.x      = 40.0 + (i % 20) * 220.0;
            node.y      = 40.0 + (i / 20) * 140.0;
            node.width  = 180.0;
            node.height = 80.0;
        }

        for (int i = 0; i + 1 < created.size(); ++i)
        {
            created.at(i)->getTransitions().createTransition(SMTransitionEntry::eStimulusKind::Trigger,
                                                             QStringLiteral("Step"),
                                                             created.at(i + 1)->getId());
        }
    }

    //!< Builds the whole synthetic document: registries, a wide root level, four composites
    //!< with nested levels, and one level nested two deep.
    std::unique_ptr<StateMachineData> buildLargeDocument()
    {
        std::unique_ptr<StateMachineData> doc = StateMachineData::createNewDocument(QStringLiteral("LargeMachine"));
        if (doc == nullptr)
        {
            return doc;
        }

        doc->getStates().removeAll();
        doc->getMethods().createMethod(QStringLiteral("Step"), NEMethod::SmTrigger);

        fillLevel(*doc, doc->getStates(), QStringLiteral("Root"), ROOT_STATES);

        const QList<SMStateEntry*> rootStates = doc->getStates().getElements();
        for (int c = 0; c < COMPOSITE_COUNT; ++c)
        {
            const int index = 1 + c * 7;
            if (index >= rootStates.size())
            {
                break;
            }

            SMStateEntry* composite = rootStates.at(index);
            SMStateData* nested = composite->getOrCreateNestedStates();
            if (nested == nullptr)
            {
                continue;
            }

            fillLevel(*doc, *nested, QStringLiteral("L2_") + QString::number(c) + QLatin1Char('_'), NESTED_STATES);

            if (c == 0)
            {
                SMStateEntry* deepOwner = nested->getElements().value(1, nullptr);
                SMStateData* deep = (deepOwner != nullptr) ? deepOwner->getOrCreateNestedStates() : nullptr;
                if (deep != nullptr)
                {
                    fillLevel(*doc, *deep, QStringLiteral("L3_"), DEEP_STATES);
                }
            }
        }

        return doc;
    }

    //!< The comparison document: the same construction, one small level.
    std::unique_ptr<StateMachineData> buildSmallDocument()
    {
        std::unique_ptr<StateMachineData> doc = StateMachineData::createNewDocument(QStringLiteral("SmallMachine"));
        if (doc != nullptr)
        {
            doc->getStates().removeAll();
            doc->getMethods().createMethod(QStringLiteral("Step"), NEMethod::SmTrigger);
            fillLevel(*doc, doc->getStates(), QStringLiteral("Root"), SMALL_STATES);

            // One composite, as in the large document.
            SMStateEntry* composite = doc->getStates().getElements().value(1, nullptr);
            SMStateData* nested = (composite != nullptr) ? composite->getOrCreateNestedStates() : nullptr;
            if (nested != nullptr)
            {
                fillLevel(*doc, *nested, QStringLiteral("L2_"), SMALL_STATES);
            }
        }

        return doc;
    }

    //!< The signals each edit sent.
    struct sWork
    {
        int move    { 0 };
        int undo    { 0 };
        int redo    { 0 };
        int rename  { 0 };
    };

    //!< Moves a state, takes the move back, puts it again and renames the state. Counts the
    //!< signals of the document each step sends.
    sWork edit(StateMachineModel& model)
    {
        sWork work;
        StateMachineData& data{ model.getData() };
        const SMStateEntry* state{ data.getStates().getElements().value(5, nullptr) };
        const SMLayoutNode* node{ state != nullptr ? data.getLayout().findNode(state->getId()) : nullptr };
        check(node != nullptr, "the document has a state to edit");
        if (node == nullptr)
            return work;

        const uint32_t id{ state->getId() };
        const SMLayoutNode before{ *node };
        DocModelNotifier& notifier{ model.getNotifier() };
        QObject scope;
        int sent{ 0 };
        const auto count = [&sent]() { ++sent; };
        QObject::connect(&notifier, &DocModelNotifier::elementAdded    , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::elementRemoved  , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::elementChanged  , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::listReordered   , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::layoutChanged   , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::nameChanged     , &scope, count);
        QObject::connect(&notifier, &DocModelNotifier::documentReloaded, &scope, count);

        const auto step = [&sent](const std::function<void()>& action) {
                sent = 0;
                action();
                QApplication::processEvents();
                return sent;
            };

        const auto nodeX = [&data, id]() { return data.getLayout().findNode(id)->x; };
        work.move = step([&]() {
                model.getUndoStack().push(new SMMoveNodeCommand(data, notifier, id, SMMoveNodeCommand::takeNextGesture()
                                                               , before.x + 320.0, before.y + 180.0, before.width, before.height
                                                               , QStringLiteral("Move state")));
            });
        check(nodeX() == before.x + 320.0, "the state moved");
        work.undo = step([&]() { model.getUndoStack().undo(); });
        check(nodeX() == before.x, "undo puts the state back");
        work.redo = step([&]() { model.getUndoStack().redo(); });
        check(nodeX() == before.x + 320.0, "redo moves the state again");
        work.rename = step([&]() {
                model.getUndoStack().push(new SMRenameStateCommand(data, notifier, id, QStringLiteral("RenamedState"), QStringLiteral("Rename state")));
            });
        check(state->getName() == QStringLiteral("RenamedState"), "the state is renamed");
        return work;
    }

    void compare(const char* what, int large, int small)
    {
        std::printf("  %-10s %3d signals on the large document, %3d on the small one\n", what, large, small);
        check((large > 0) && (large == small), what);
    }

    //!< The canvas items of the states of a level.
    QHash<uint32_t, const SMStateItem*> stateItems(const SMScene& scene, const SMStateData& level)
    {
        QHash<uint32_t, const SMStateItem*> result;
        for (const SMStateEntry* state : level.getElements())
        {
            result.insert(state->getId(), scene.stateItem(state->getId()));
        }

        return result;
    }

    int countStates(const SMStateData& level)
    {
        int total = 0;
        for (const SMStateEntry* state : level.getElements())
        {
            if (state == nullptr)
            {
                continue;
            }

            ++total;
            if (state->hasNestedStates())
            {
                total += countStates(*state->getNestedStates());
            }
        }

        return total;
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QApplication app(argc, argv);

    const QString outDir{ (argc >= 2) ? QString::fromLocal8Bit(argv[1]) : LusanTest::testFolder() };
    QDir().mkpath(outDir);
    const QString largePath{ outDir + QStringLiteral("/large.fsml") };
    const QString smallPath{ outDir + QStringLiteral("/small.fsml") };

    std::printf("[document] hundreds of states are saved, read and validated\n");
    StateMachineModel large;
    StateMachineModel small;
    {
        const std::unique_ptr<StateMachineData> largeDoc{ buildLargeDocument() };
        const std::unique_ptr<StateMachineData> smallDoc{ buildSmallDocument() };
        check((largeDoc != nullptr) && (smallDoc != nullptr), "both documents are built");
        if ((largeDoc == nullptr) || (smallDoc == nullptr))
            return 1;

        const int states{ countStates(largeDoc->getStates()) };
        check(states == ROOT_STATES + COMPOSITE_COUNT * NESTED_STATES + DEEP_STATES, "the large document has every state");
        check(largeDoc->writeToFile(largePath) && smallDoc->writeToFile(smallPath), "both documents are saved");
        check(large.loadFromFile(largePath) && small.loadFromFile(smallPath), "both documents are read");
        // Reading adds the start state a level lacks, so the second round trip is the one compared.
        const int read{ countStates(large.getData().getStates()) };
        check(read >= states, "every state is read back");
        const QString againPath{ outDir + QStringLiteral("/again.fsml") };
        StateMachineModel again;
        check(large.getData().writeToFile(againPath) && again.loadFromFile(againPath), "the read document is saved and read again");
        check(countStates(again.getData().getStates()) == read, "the second round trip keeps every state");
        check(SMValidator::validate(again.getData()).size() == SMValidator::validate(large.getData()).size(), "the second round trip keeps the findings");
    }

    std::printf("[edits] an edit sends as many signals in a large document as in a small one\n");
    {
        const sWork largeWork{ edit(large) };
        const sWork smallWork{ edit(small) };
        compare("move"  , largeWork.move  , smallWork.move);
        compare("undo"  , largeWork.undo  , smallWork.undo);
        compare("redo"  , largeWork.redo  , smallWork.redo);
        compare("rename", largeWork.rename, smallWork.rename);
        while (large.getUndoStack().canUndo())
        {
            large.getUndoStack().undo();
        }
    }

    std::printf("[canvas] an edit and a level switch build nothing again\n");
    {
        SMDesign design(large);
        design.resize(1600, 1000);
        design.show();
        QApplication::processEvents();

        SMSceneManager& manager{ design.getSceneManager() };
        const SMStateData& level{ large.getData().getStates() };
        const uint32_t root{ manager.getRootLevel() };
        const SMScene* scene{ manager.getCurrentScene() };
        check(scene != nullptr, "the root level is shown");
        if (scene == nullptr)
            return 1;

        const QHash<uint32_t, const SMStateItem*> before{ stateItems(*scene, level) };
        check((before.size() == level.getElementCount()) && (before.values().contains(nullptr) == false), "every state of the level is on the canvas");
        large.getSelectionModel().setSelection(QList<uint32_t>{ level.getElements().at(5)->getId() });
        edit(large);
        check(stateItems(*scene, level) == before, "the edits keep the items of the canvas");

        uint32_t nested{ 0u };
        for (const SMStateEntry* state : level.getElements())
        {
            nested = ((nested == 0u) && state->hasNestedStates()) ? state->getId() : nested;
        }

        check(manager.navigateTo(nested), "the nested level is shown");
        QApplication::processEvents();
        const SMScene* inner{ manager.getCurrentScene() };
        check((inner != nullptr) && (inner != scene), "the nested level has its own scene");
        check(manager.navigateTo(root) && (manager.getCurrentScene() == scene), "the root level keeps its scene");
        check(manager.navigateTo(nested) && (manager.getCurrentScene() == inner), "the nested level keeps its scene");
        check(manager.navigateTo(root) && (stateItems(*scene, level) == before), "the level switches keep the items of the canvas");
        QApplication::processEvents();
    }

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
