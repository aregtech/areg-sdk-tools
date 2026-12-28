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
 *  \file        tests/sm/SMRunViewTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The diagram that shows a run of a state machine: the canvas that only shows the
 *               document changes nothing whatever the mouse and the keys do, tells what was
 *               clicked, and draws the run states on every level. Without a run the diagram
 *               looks as it did.
 *
 *  Usage: lusan_sm_run_view_tests <TrafficLight.fsml path> [picture folder]
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/sm/SMSelectionModel.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/sm/SMEdgeItem.hpp"
#include "lusan/view/sm/SMGraphicsView.hpp"
#include "lusan/view/sm/SMNoteItem.hpp"
#include "lusan/view/sm/SMScene.hpp"
#include "lusan/view/sm/SMSceneManager.hpp"
#include "lusan/view/sm/SMStateItem.hpp"
#include "lusan/view/sm/StateMachine.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QGraphicsProxyWidget>
#include <QImage>
#include <QKeyEvent>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QMouseEvent>
#include <QPainter>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QUndoStack>

#include <cstdio>

namespace
{
    using RunInfo  = SMCanvasItem::sRunInfo;
    using RunState = SMCanvasItem::eRunState;

    int gChecks   = 0;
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

    //!< The states and transitions of the sample document used here.
    constexpr uint32_t  LightOff    { 25 };     //!< A plain state of the first level.
    constexpr uint32_t  PowerOn     { 27 };     //!< The transition from LightOff to LightOn.
    constexpr uint32_t  LightOn     { 28 };     //!< A state with states inside.
    constexpr uint32_t  Initialize  { 30 };     //!< A state inside LightOn.

    void sendMouse(SMGraphicsView& view, QEvent::Type type, const QPointF& scenePos, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        const QPoint at{ view.mapFromScene(scenePos) };
        const Qt::MouseButton  button { type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton };
        const Qt::MouseButtons buttons{ type == QEvent::MouseButtonRelease ? Qt::NoButton : Qt::LeftButton };
        QMouseEvent event(type, QPointF(at), QPointF(view.viewport()->mapToGlobal(at)), button, buttons, modifiers);
        QApplication::sendEvent(view.viewport(), &event);
    }

    void click(SMGraphicsView& view, const QPointF& at, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        sendMouse(view, QEvent::MouseButtonPress, at, modifiers);
        sendMouse(view, QEvent::MouseButtonRelease, at, modifiers);
        QApplication::processEvents();
    }

    void doubleClick(SMGraphicsView& view, const QPointF& at, Qt::KeyboardModifiers modifiers = Qt::NoModifier)
    {
        click(view, at, modifiers);
        sendMouse(view, QEvent::MouseButtonDblClick, at, modifiers);
        sendMouse(view, QEvent::MouseButtonRelease, at, modifiers);
        QApplication::processEvents();
    }

    void drag(SMGraphicsView& view, const QPointF& from, const QPointF& to)
    {
        sendMouse(view, QEvent::MouseButtonPress, from);
        for (int i = 1; i <= 8; ++i)
        {
            sendMouse(view, QEvent::MouseMove, from + (to - from) * (i / 8.0));
        }

        sendMouse(view, QEvent::MouseButtonRelease, to);
        QApplication::processEvents();
    }

    void key(SMScene& scene, int code, Qt::KeyboardModifiers modifiers = Qt::NoModifier, const QString& text = QString())
    {
        QKeyEvent press(QEvent::KeyPress, code, modifiers, text);
        QApplication::sendEvent(&scene, &press);
        QKeyEvent release(QEvent::KeyRelease, code, modifiers, text);
        QApplication::sendEvent(&scene, &release);
        QApplication::processEvents();
    }

    //!< The text of the document as it would be saved.
    QByteArray savedText(StateMachineModel& model, const QTemporaryDir& folder)
    {
        const QString path{ folder.filePath(QStringLiteral("saved.fsml")) };
        QFile::remove(path);
        if (model.getData().writeToFile(path) == false)
        {
            return QByteArray();
        }

        QFile file(path);
        return (file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
    }

    QImage picture(SMScene& scene, const QRectF& area)
    {
        QImage image(area.size().toSize(), QImage::Format_ARGB32_Premultiplied);
        image.fill(Qt::white);
        QPainter painter(&image);
        scene.render(&painter, QRectF(QPointF(0.0, 0.0), area.size()), area);
        return image;
    }

    QRectF levelArea(const SMScene& scene)
    {
        return scene.itemsBoundingRect().adjusted(-30.0, -30.0, 30.0, 60.0).toAlignedRect();
    }

    void savePicture(SMScene& scene, const QString& folder, const char* name)
    {
        if (folder.isEmpty() == false)
        {
            QDir().mkpath(folder);
            picture(scene, levelArea(scene)).save(QDir(folder).filePath(QString::fromLatin1(name)));
        }
    }

    bool hasEditor(const SMScene& scene)
    {
        const QList<QGraphicsItem*> items{ scene.items() };
        for (const QGraphicsItem* item : items)
        {
            if (dynamic_cast<const QGraphicsProxyWidget*>(item) != nullptr)
            {
                return true;
            }
        }

        return false;
    }

    //!< Every gesture that changes a document in the editor, on every element of the level.
    void tryToChange(SMGraphicsView& view, SMScene& scene)
    {
        const QList<QGraphicsItem*> items{ scene.items() };
        QList<QRectF> boxes;
        for (const QGraphicsItem* item : items)
        {
            const SMStateItem* state = dynamic_cast<const SMStateItem*>(item);
            const SMNoteItem*  note  = dynamic_cast<const SMNoteItem*>(item);
            if (state != nullptr)
            {
                boxes.append(state->getBoxGeometry());
            }
            else if (note != nullptr)
            {
                boxes.append(note->sceneBoundingRect());
            }
        }

        const QPointF step(60.0, 40.0);
        for (const QRectF& box : boxes)
        {
            view.centerOn(box.center());
            click(view, box.center());
            drag(view, box.center(), box.center() + step);
            drag(view, box.bottomRight(), box.bottomRight() + step);
            drag(view, QPointF(box.right(), box.center().y()), QPointF(box.right(), box.center().y()) + step);
            click(view, box.center(), Qt::ControlModifier);
            click(view, box.center(), Qt::ControlModifier | Qt::ShiftModifier);
            doubleClick(view, box.center());
            click(view, box.center());
            for (int code : { Qt::Key_F2, Qt::Key_Left, Qt::Key_Down, Qt::Key_Return, Qt::Key_Space, Qt::Key_Delete })
            {
                key(scene, code);
            }

            key(scene, Qt::Key_X, Qt::NoModifier, QStringLiteral("x"));
        }

        for (const NESMDesign::eCanvasTool tool : { NESMDesign::eCanvasTool::AddState, NESMDesign::eCanvasTool::AddTransition })
        {
            scene.setActiveTool(tool, true);
            drag(view, view.mapToScene(20, 20), view.mapToScene(120, 90));
        }

        scene.setActiveTool(NESMDesign::eCanvasTool::Select);
    }

    void testNothingChanges(const QString& document)
    {
        std::printf("[view only] the mouse and the keys change nothing\n");
        QTemporaryDir folder;
        for (const bool viewOnly : { true, false })
        {
            StateMachineModel model;
            check(model.loadFromFile(document), "the sample document loads");
            SMSceneManager levels(model);
            levels.reset();
            levels.setViewOnly(viewOnly);

            SMGraphicsView view;
            view.resize(1200, 800);
            view.setScene(levels.getCurrentScene());
            view.show();
            QApplication::processEvents();

            const QByteArray before{ savedText(model, folder) };
            check(before.isEmpty() == false, "the document can be written");
            if (viewOnly)
            {
                bool editor{ false };
                for (const uint32_t level : { levels.getRootLevel(), LightOn })
                {
                    check(levels.navigateTo(level), "the level opens");
                    view.setScene(levels.getCurrentScene());
                    tryToChange(view, *levels.getCurrentScene());
                    editor = editor || hasEditor(*levels.getCurrentScene());
                }

                check(model.getUndoStack().count() == 0, "no change is recorded");
                check(model.isDirty() == false, "the document is not modified");
                check(savedText(model, folder) == before, "the document is written as before");
                check(editor == false, "no editor opens on the canvas");
            }
            else
            {
                // The same gestures must work in the editor. If not, the check above proves nothing.
                tryToChange(view, *levels.getCurrentScene());
                check(savedText(model, folder) != before, "the same gestures change the document in the editor");
            }
        }
    }

    void testClicks(const QString& document)
    {
        std::printf("[clicks] the canvas tells what was clicked\n");
        StateMachineModel model;
        check(model.loadFromFile(document), "the sample document loads");
        SMSceneManager levels(model);
        levels.reset();
        levels.setViewOnly(true);

        QHash<uint32_t, RunInfo> infos;
        infos.insert(LightOn, RunInfo{ RunState::Active, QStringLiteral("Function / Yellow"), QString() });
        levels.setRunInfos(infos);

        QList<uint32_t> clicked;
        QList<uint32_t> edited;
        QList<uint32_t> inside;
        QObject::connect(&levels, &SMSceneManager::signalElementClicked, &levels, [&clicked](uint32_t id) { clicked.append(id); });
        QObject::connect(&levels, &SMSceneManager::signalEditRequested, &levels, [&edited](uint32_t id) { edited.append(id); });
        QObject::connect(&levels, &SMSceneManager::signalLookInside, &levels, [&inside](uint32_t id) { inside.append(id); });

        SMScene& scene{ *levels.getCurrentScene() };
        SMGraphicsView view;
        view.resize(1200, 800);
        view.setScene(&scene);
        view.show();
        QApplication::processEvents();

        SMStateItem* off { scene.stateItem(LightOff) };
        SMStateItem* on  { scene.stateItem(LightOn) };
        SMEdgeItem*  edge{ dynamic_cast<SMEdgeItem*>(scene.findCanvasItem(PowerOn)) };
        check((off != nullptr) && (on != nullptr) && (edge != nullptr), "the level shows its states and transitions");
        if ((off == nullptr) || (on == nullptr) || (edge == nullptr))
        {
            return;
        }

        view.centerOn(on->sceneBoundingRect().center());
        click(view, off->getBoxGeometry().center());
        check(clicked == QList<uint32_t>{ LightOff }, "a click on a state names the state");
        check(model.getSelectionModel().getSelection() == QList<uint32_t>{ LightOff }, "a clicked state is selected");
        check(off->isSelected(), "the canvas shows the selection");

        clicked.clear();
        click(view, edge->mapToScene(edge->labelBounds().center()));
        check(clicked == QList<uint32_t>{ PowerOn }, "a click on the text of a transition names the transition");

        clicked.clear();
        click(view, off->getBoxGeometry().topLeft() - QPointF(60.0, 60.0));
        check(clicked == QList<uint32_t>{ 0u }, "a click on the empty canvas names nothing");
        check(model.getSelectionModel().getSelection().isEmpty(), "a click on the empty canvas selects nothing");

        clicked.clear();
        click(view, on->mapToScene(on->runInnerRect().center()));
        check((inside == QList<uint32_t>{ LightOn }) && clicked.isEmpty(), "a click on the inner states looks inside and does nothing else");
        check(edited.isEmpty(), "single clicks do not ask to edit");

        doubleClick(view, on->getBoxGeometry().center());
        check(edited == QList<uint32_t>{ LightOn }, "a double click on a state asks to edit it, also when it has states inside");
        check(levels.getCurrentLevel() == levels.getRootLevel(), "a double click does not change the level");
    }

    void testRunStates(const QString& document, const QString& shots)
    {
        std::printf("[run] the diagram draws the run states\n");
        StateMachineModel model;
        check(model.loadFromFile(document), "the sample document loads");
        SMSceneManager levels(model);
        levels.reset();
        SMScene& scene{ *levels.getCurrentScene() };
        SMStateItem* off{ scene.stateItem(LightOff) };
        SMStateItem* on { scene.stateItem(LightOn) };
        check((off != nullptr) && (on != nullptr), "the level shows its states");
        if ((off == nullptr) || (on == nullptr))
        {
            return;
        }

        const QRectF area { levelArea(scene) };
        const QImage plain{ picture(scene, area) };
        levels.setViewOnly(true);
        check(picture(scene, area) == plain, "a canvas that only shows looks as the editor");

        QHash<uint32_t, RunInfo> infos;
        infos.insert(LightOn, RunInfo{ RunState::Active, QStringLiteral("Function / Yellow"), QString() });
        infos.insert(PowerOn, RunInfo{ RunState::Taken, QString(), QString() });
        levels.setRunInfos(infos);
        check(off->getRunInfo().state == RunState::Idle, "a state the run does not name is idle");
        check(on->getRunInfo().state == RunState::Active, "the active state is active");
        const QImage active{ picture(scene, area) };
        check(active != plain, "a run changes the picture");

        // The frame is drawn outside the box, where the plain diagram has only the background.
        const QRectF  box  { on->getBoxGeometry() };
        const double  gap  { NESMDesign::RunFrameGap + NESMDesign::RunFrameWidth / 2.0 };
        const QPoint  frame{ (QPointF(box.center().x(), box.top() - gap) - area.topLeft()).toPoint() };
        check(active.pixelColor(frame) != plain.pixelColor(frame), "the active state has a frame around its box");
        savePicture(scene, shots, "run-active.png");

        const RunInfo missed{ RunState::Missed, QStringLiteral("Function / Yellow"), QStringLiteral("Red did not process PedestrianWalk") };
        infos.insert(LightOn, missed);
        levels.setRunInfos(infos);
        const QRectF inner{ on->runInnerRect() };
        const QRectF note { on->runNoteRect() };
        check((inner.isEmpty() == false) && (note.isEmpty() == false), "the inner states and the note have a place");
        const double height{ on->getBoxGeometry().height() };
        check((inner.bottom() <= height) || (inner.top() > height + gap), "the inner states do not cross the frame");
        check((note.top() > height + gap) && (note.top() >= inner.bottom()), "the note stands below the box and the inner states");
        check(on->boundingRect().contains(inner) && on->boundingRect().contains(note), "the item repaints its texts");
        savePicture(scene, shots, "run-missed.png");

        infos.insert(LightOn, RunInfo{ RunState::Active, QString(60, QLatin1Char('W')), QString() });
        levels.setRunInfos(infos);
        check(on->runInnerRect().top() > height + gap, "inner states that do not fit in the box stand below it");
        check(on->boundingRect().contains(on->runInnerRect()), "a long text is repainted as a whole");
        infos.insert(LightOn, missed);
        levels.setRunInfos(infos);

        check(levels.navigateTo(LightOn), "a level opens that was not shown before");
        SMStateItem* first{ levels.getCurrentScene()->stateItem(Initialize) };
        check((first != nullptr) && (first->getRunInfo().state == RunState::Idle), "a level opened later shows the same run");
        check(levels.getCurrentScene()->isViewOnly(), "a level opened later only shows the document");

        levels.setRunInfos(QHash<uint32_t, RunInfo>());
        check(picture(scene, area) == plain, "without a run the diagram looks as before");
    }

    void testEditOfReadOnlyView(const QString& document)
    {
        std::printf("[edit] a read only view can be edited when the file is opened on its own\n");
        MdiMainWindow window;
        check(window.openStateMachineReadOnly(document, QStringLiteral("Host : State")), "the document opens for reading");
        QMdiArea* area{ window.findChild<QMdiArea*>() };
        QMdiSubWindow* frame{ area != nullptr ? area->subWindowList().value(0) : nullptr };
        StateMachine* machine{ frame != nullptr ? qobject_cast<StateMachine*>(frame->widget()) : nullptr };
        check((machine != nullptr) && machine->getModel().isReadOnly(), "the view is read only");
        if (machine == nullptr)
        {
            return;
        }

        const QString title{ frame->windowTitle() };
        check(window.openStateMachineReadOnly(document, QStringLiteral("Host : State")) && machine->getModel().isReadOnly(), "opened for reading again it stays read only");
        check(window.openFile(document), "the file opens on its own");
        check(area->subWindowList().size() == 1, "the file has one window");
        check(machine->getModel().isReadOnly() == false, "the document can be edited");
        check(machine->isModified() == false, "the document is not modified");
        check((title.contains(QStringLiteral("read only"))) && (frame->windowTitle().contains(QStringLiteral("read only")) == false), "the title follows");
    }
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    if (argc < 2)
    {
        std::printf("Usage: %s <TrafficLight.fsml> [picture folder]\n", argv[0]);
        return 2;
    }

    const QString document{ QString::fromLocal8Bit(argv[1]) };
    testNothingChanges(document);
    testClicks(document);
    testRunStates(document, argc > 2 ? QString::fromLocal8Bit(argv[2]) : QString());
    testEditOfReadOnlyView(document);

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
