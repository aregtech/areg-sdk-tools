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
 *  \file        tests/sm/SMOperationsEditorTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The operations editor of a state's entry and exit lists and of a transition:
 *               what an edit stores in the document, what the status line and the rows say about
 *               it, and the mouse and key gestures of a value cell.
 *
 ************************************************************************/

#include "lusan/data/common/DataTypeEnum.hpp"
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/SMMethodKind.hpp"
#include "lusan/data/sm/SMOperation.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/SMTimerData.hpp"
#include "lusan/data/sm/SMTransition.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/common/AttributeModel.hpp"
#include "lusan/model/common/DocModelNotifier.hpp"
#include "lusan/model/sm/SMOperationValidation.hpp"
#include "lusan/model/sm/SMValidator.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/sm/SMArgMapTable.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMEdgeItem.hpp"
#include "lusan/view/sm/SMOperationsEditor.hpp"
#include "lusan/view/sm/SMScene.hpp"

#include <QAbstractItemView>
#include <QApplication>
#include <QComboBox>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QTextDocumentFragment>
#include <QToolButton>
#include <QUndoStack>
#include <QVBoxLayout>

#include <cstdio>

namespace
{
    using eOp     = SMOperationBase::eOperation;
    using eSource = SMArgumentEntry::eValueSource;

    int gChecks   = 0;
    int gFailures = 0;

    void check(bool condition, const QString& what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", qPrintable(what));
        }
    }

    void checkEq(const QString& actual, const QString& expected, const QString& what)
    {
        check(actual == expected, what + QStringLiteral("\n         expected: ") + expected + QStringLiteral("\n         actual  : ") + actual);
    }

    //!< Runs the pending events, the deferred refreshes included.
    void pump()
    {
        for (int i = 0; i < 5; ++i)
        {
            QApplication::processEvents();
        }
    }

    //!< Presses a key the way the keyboard does: the widget with the focus receives it.
    void pressKey(int key)
    {
        QWidget* target = QApplication::focusWidget();
        check(target != nullptr, QStringLiteral("a widget has the focus"));
        if (target != nullptr)
        {
            QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier);
            QApplication::sendEvent(target, &press);
        }
    }

    //!< Types a value into a cell and commits it with the Return key. The caret stays in the cell.
    void commitText(QComboBox* cell, const QString& text)
    {
        cell->lineEdit()->setFocus();
        cell->lineEdit()->setText(text);
        pressKey(Qt::Key_Return);
        pump();
    }

    //!< The lists the one editor serves.
    enum class eScope { Enter, Exit, Transition };

    QString scopeName(eScope scope)
    {
        return (scope == eScope::Enter) ? QStringLiteral("enter")
                                        : ((scope == eScope::Exit) ? QStringLiteral("exit") : QStringLiteral("transition"));
    }

    /**
     * \brief   A document with one transition `Idle -> Busy` on the trigger `go(amount : uint16)`,
     *          and the editor bound to one operation list of it.
     **/
    struct Fixture
    {
        StateMachineModel   model;
        SMStateEntry*       idle    { nullptr };
        SMTransitionEntry*  trans   { nullptr };
        QWidget             host;
        SMOperationsEditor* editor  { nullptr };
        QLineEdit*          outside { nullptr };
        eScope              scope;

        explicit Fixture(eScope where)
            : scope (where)
        {
            StateMachineData& data = model.getData();
            data.getOverview().setName(QStringLiteral("OpsMachine"));

            data.getAttributes().createAttribute(QStringLiteral("Count"))->setType(QStringLiteral("uint16"));
            data.getAttributes().createAttribute(QStringLiteral("Small"))->setType(QStringLiteral("uint8"));
            data.getAttributes().createAttribute(QStringLiteral("Big"))->setType(QStringLiteral("uint32"));
            data.getAttributes().createAttribute(QStringLiteral("Title"))->setType(QStringLiteral("String"));

            DataTypeEnum* color = data.getDataTypes().addEnum(QStringLiteral("eColor"));
            color->addField(QStringLiteral("Red"));
            color->addField(QStringLiteral("Green"));

            data.getMethods().createMethod(QStringLiteral("go"), NEMethod::SmTrigger)->addParam(QStringLiteral("amount"))->setType(QStringLiteral("uint16"));
            data.getMethods().createMethod(QStringLiteral("doWork"), NEMethod::SmAction)->addParam(QStringLiteral("count"))->setType(QStringLiteral("uint16"));
            data.getMethods().createMethod(QStringLiteral("paint"), NEMethod::SmAction)->addParam(QStringLiteral("color"))->setType(QStringLiteral("eColor"));
            data.getMethods().createMethod(QStringLiteral("reset"), NEMethod::SmAction);
            data.getEvents().createEvent(QStringLiteral("Level"))->addParam(QStringLiteral("value"))->setType(QStringLiteral("uint16"));
            data.getTimers().createTimer(QStringLiteral("Tick"));
            data.getTimers().createTimer(QStringLiteral("Tock"));

            data.getStates().createState(QStringLiteral("Begin"), SMStateEntry::eStateKind::Start);
            SMStateEntry* busy = data.getStates().createState(QStringLiteral("Busy"), SMStateEntry::eStateKind::Normal);
            idle  = data.getStates().createState(QStringLiteral("Idle"), SMStateEntry::eStateKind::Normal);
            trans = idle->getTransitions().createTransition(SMTransitionEntry::eStimulusKind::Trigger, QStringLiteral("go"), busy->getId(), SMTransitionEntry::eTransitionKind::External);
            // The event has a listener, so sending it is no finding of its own.
            busy->getTransitions().createTransition(SMTransitionEntry::eStimulusKind::Event, QStringLiteral("Level"), idle->getId(), SMTransitionEntry::eTransitionKind::External);

            QVBoxLayout* box = new QVBoxLayout(&host);
            editor  = new SMOperationsEditor(model);
            outside = new QLineEdit();
            box->addWidget(editor);
            box->addWidget(outside);
            host.resize(420, 700);
            host.show();
            host.activateWindow();

            if (scope == eScope::Transition)
            {
                editor->bind(trans->getId(), eDocElementKind::Transition, trans->getId(), trans, &trans->getOperations());
            }
            else
            {
                editor->bind(idle->getId(), eDocElementKind::State, 0u, idle, &list());
            }

            pump();
        }

        SMOperationList& list()
        {
            return (scope == eScope::Enter) ? idle->getEntryList()
                                            : ((scope == eScope::Exit) ? idle->getExitList() : trans->getOperations());
        }

        //!< Picks an entry of a drop-down the way the mouse does.
        void pick(QComboBox* combo, const QString& text)
        {
            const int index = (combo != nullptr) ? combo->findText(text) : -1;
            check(index >= 0, QStringLiteral("the list offers '%1'").arg(text));
            if (index >= 0)
            {
                combo->setCurrentIndex(index);
                emit combo->activated(index);
                pump();
            }
        }

        //!< The mapping table under the action or under the event, or nullptr when it has no rows.
        SMArgMapTable* table(bool ofEvent) const
        {
            const QWidget* section = (ofEvent ? editor->eventCombo() : editor->actionCombo())->parentWidget();
            for (SMArgMapTable* one : editor->findChildren<SMArgMapTable*>())
            {
                if ((one->parentWidget() == section) && (one->rowCount() > 0))
                {
                    return one;
                }
            }

            return nullptr;
        }

        //!< The value cell of the first parameter.
        QComboBox* cell(bool ofEvent = false) const
        {
            SMArgMapTable* rows = table(ofEvent);
            return (rows != nullptr) ? qobject_cast<QComboBox*>(rows->valueWidget(0)) : nullptr;
        }

        //!< The name label of the first action parameter.
        QLabel* nameLabel() const
        {
            SMArgMapTable* rows = table(false);
            return (rows != nullptr) ? rows->nameLabel(0) : nullptr;
        }

        //!< Types a value into a cell, commits it and leaves the cell.
        void type(QComboBox* target, const QString& text)
        {
            check(target != nullptr, QStringLiteral("there is a cell to type '%1' into").arg(text));
            if (target != nullptr)
            {
                commitText(target, text);
                outside->setFocus();
                pump();
            }
        }

        QToolButton* button(const char* name) const
        {
            return editor->findChild<QToolButton*>(QString::fromLatin1(name));
        }

        void click(const char* name)
        {
            QToolButton* target = button(name);
            check(target != nullptr, QStringLiteral("the button '%1' exists").arg(QString::fromLatin1(name)));
            if (target != nullptr)
            {
                target->click();
                pump();
            }
        }

        //!< The stored operations as one text, for example `doWork(count=Value:5) Level() +Tick`.
        QString stored()
        {
            QStringList parts;
            const auto call = [&parts](const QString& name, const QList<SMArgumentEntry>& args)
            {
                QStringList texts;
                for (const SMArgumentEntry& arg : args)
                {
                    texts.append(arg.getName() + QLatin1Char('=') + QString::fromLatin1(SMArgumentEntry::toString(arg.getSource()))
                                 + QLatin1Char(':') + arg.getValue());
                }

                parts.append(name + QLatin1Char('(') + texts.join(QLatin1Char(',')) + QLatin1Char(')'));
            };

            for (SMOperationBase* op : list().getOperations())
            {
                switch (op->getOperationType())
                {
                case eOp::ActionCall:
                    call(static_cast<SMActionCall*>(op)->getAction(), static_cast<SMActionCall*>(op)->getArguments());
                    break;

                case eOp::EventSend:
                    call(static_cast<SMEventSend*>(op)->getEvent(), static_cast<SMEventSend*>(op)->getArguments());
                    break;

                case eOp::TimerStart:
                    parts.append(QLatin1Char('+') + static_cast<SMTimerStart*>(op)->getTimer());
                    break;

                case eOp::TimerStop:
                    parts.append(QLatin1Char('-') + static_cast<SMTimerStop*>(op)->getTimer());
                    break;

                default:
                    parts.append(QStringLiteral("?"));
                    break;
                }
            }

            return parts.join(QLatin1Char(' '));
        }

        QLabel* status() const
        {
            return editor->findChild<QLabel*>(QStringLiteral("smOperationsStatus"));
        }

        //!< The severity word the status line starts with, or an empty text when it is hidden.
        QString word() const
        {
            const QLabel* line = status();
            return ((line != nullptr) && line->isVisible())
                   ? QTextDocumentFragment::fromHtml(line->text()).toPlainText().section(QLatin1Char(':'), 0, 0)
                   : QString();
        }

        QString detail() const
        {
            const QLabel* line = status();
            return (line != nullptr) ? line->toolTip() : QString();
        }

        //!< The word the canvas mark of the owner stands for.
        QString canvasWord()
        {
            DocIssue::eSeverity worst = DocIssue::eSeverity::Info;
            const bool marked = (scope == eScope::Transition)
                                ? SMOperationValidation::worstForTransition(model.getData(), trans->getId(), worst)
                                : SMOperationValidation::worstForState(model.getData(), idle->getId(), worst);
            return (marked == false) ? QStringLiteral("ok")
                                     : ((worst == DocIssue::eSeverity::Error) ? QStringLiteral("err") : QStringLiteral("warn"));
        }

        //!< The word the validation of the document stands for, counting the operations only.
        QString validationWord()
        {
            QString result = QStringLiteral("ok");
            for (const SMIssue& issue : SMValidator::validate(model.getData()))
            {
                if (issue.kind == eDocElementKind::Operation)
                {
                    if (issue.severity == DocIssue::eSeverity::Error)
                    {
                        return QStringLiteral("err");
                    }

                    result = QStringLiteral("warn");
                }
            }

            return result;
        }

        //!< The validation, the status line and the canvas must all say \p expected.
        void agree(const QString& expected, const QString& what)
        {
            const QString where = scopeName(scope) + QStringLiteral(": ") + what;
            checkEq(validationWord(), expected, where + QStringLiteral(", validation"));
            checkEq(word(), expected, where + QStringLiteral(", status line"));
            checkEq(canvasWord(), expected, where + QStringLiteral(", canvas"));
        }

        //!< True when the name of the first action parameter is painted over a colour.
        bool marked() const
        {
            const QLabel* label = nameLabel();
            return (label != nullptr) && label->styleSheet().contains(QStringLiteral("background-color"));
        }
    };

    // Every kind of operation in one list: what is picked is what the document holds, in the order
    // action, event, timers, and one undo step takes back one edit.
    void storesEveryKind(eScope scope)
    {
        const QString where = scopeName(scope) + QStringLiteral(": ");
        Fixture f(scope);
        checkEq(f.stored(), QString(), where + QStringLiteral("nothing is stored before the first edit"));

        f.pick(f.editor->eventCombo(), QStringLiteral("Level"));
        checkEq(f.stored(), QStringLiteral("Level()"), where + QStringLiteral("the picked event is stored"));
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        checkEq(f.stored(), QStringLiteral("doWork() Level()"), where + QStringLiteral("the action runs before the event"));

        f.type(f.cell(false), QStringLiteral("5"));
        checkEq(f.stored(), QStringLiteral("doWork(count=Value:5) Level()"), where + QStringLiteral("a typed value is stored as a value"));
        f.type(f.cell(true), QStringLiteral("Count"));
        checkEq(f.stored(), QStringLiteral("doWork(count=Value:5) Level(value=Attribute:Count)")
               , where + QStringLiteral("the name of an attribute is stored as a reference"));

        f.click("smTimerStart");
        f.click("smTimerStop");
        const QString full = QStringLiteral("doWork(count=Value:5) Level(value=Attribute:Count) +Tick -Tick");
        checkEq(f.stored(), full, where + QStringLiteral("the timers follow the event"));

        QUndoStack& undo = f.model.getUndoStack();
        check(undo.index() == 6, where + QStringLiteral("six edits are six undo steps"));
        while (undo.canUndo())
        {
            undo.undo();
        }

        pump();
        checkEq(f.stored(), QString(), where + QStringLiteral("undo takes everything back"));
        checkEq(f.editor->actionCombo()->currentText(), f.editor->actionCombo()->itemText(0)
               , where + QStringLiteral("the action drop-down follows the undo"));
        while (undo.canRedo())
        {
            undo.redo();
        }

        pump();
        checkEq(f.stored(), full, where + QStringLiteral("redo brings everything back"));

        // The other lists of the document stay as they were.
        check((scope == eScope::Enter) || (f.idle->getEntryList().getCount() == 0), where + QStringLiteral("the enter list is not touched"));
        check((scope == eScope::Exit) || (f.idle->getExitList().getCount() == 0), where + QStringLiteral("the exit list is not touched"));
        check((scope == eScope::Transition) || (f.trans->getOperations().getCount() == 0), where + QStringLiteral("the transition list is not touched"));
    }

    // Changing and removing what is already there.
    void changesAndRemoves(eScope scope)
    {
        const QString where = scopeName(scope) + QStringLiteral(": ");
        Fixture f(scope);
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        f.type(f.cell(), QStringLiteral("5"));

        const int before = f.model.getUndoStack().index();
        f.pick(f.editor->actionCombo(), QStringLiteral("paint"));
        checkEq(f.stored(), QStringLiteral("paint()"), where + QStringLiteral("another action starts without the old arguments"));
        check(f.model.getUndoStack().index() == before + 1, where + QStringLiteral("changing the action is one undo step"));
        f.model.getUndoStack().undo();
        pump();
        checkEq(f.stored(), QStringLiteral("doWork(count=Value:5)"), where + QStringLiteral("undo restores the action with its argument"));

        f.type(f.cell(), QString());
        checkEq(f.stored(), QStringLiteral("doWork()"), where + QStringLiteral("an emptied cell removes the argument"));
        f.pick(f.editor->actionCombo(), f.editor->actionCombo()->itemText(0));
        checkEq(f.stored(), QString(), where + QStringLiteral("picking no action removes it"));

        f.click("smTimerStart");
        QComboBox* timer = nullptr;
        for (QComboBox* combo : f.editor->findChildren<QComboBox*>())
        {
            timer = (combo->findText(QStringLiteral("Tock")) >= 0) ? combo : timer;
        }

        f.pick(timer, QStringLiteral("Tock"));
        checkEq(f.stored(), QStringLiteral("+Tock"), where + QStringLiteral("the picked timer is stored"));
        f.click("smTimerRemove");
        checkEq(f.stored(), QString(), where + QStringLiteral("the remove button removes the timer"));
    }

    // Only a transition has a stimulus, so only a transition offers its parameters.
    void offersStimulusParameters()
    {
        for (eScope scope : { eScope::Enter, eScope::Exit, eScope::Transition })
        {
            Fixture f(scope);
            f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
            const bool offered = (f.cell() != nullptr) && (f.cell()->findText(QStringLiteral("amount")) >= 0);
            check(offered == (scope == eScope::Transition), scopeName(scope) + QStringLiteral(": the stimulus parameter is offered on a transition only"));
        }

        Fixture f(eScope::Transition);
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        f.pick(f.cell(), QStringLiteral("amount"));
        checkEq(f.stored(), QStringLiteral("doWork(count=Param:amount)"), QStringLiteral("a stimulus parameter is stored as a parameter"));
    }

    // The status line, the canvas mark and the validation say the same about every mapping.
    void statusFollowsTheEdit(eScope scope)
    {
        const QString where = scopeName(scope) + QStringLiteral(": ");
        Fixture f(scope);
        checkEq(f.word(), QString(), where + QStringLiteral("nothing to judge, no status line"));

        f.pick(f.editor->actionCombo(), QStringLiteral("reset"));
        f.agree(QStringLiteral("ok"), QStringLiteral("an action without parameters"));

        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        f.agree(QStringLiteral("err"), QStringLiteral("a required parameter without a value"));
        check(f.detail().contains(QStringLiteral("count")) && f.detail().contains(QStringLiteral("doWork"))
             , where + QStringLiteral("the status names the parameter and the action"));

        f.type(f.cell(), QStringLiteral("5"));
        f.agree(QStringLiteral("ok"), QStringLiteral("a fitting value"));
        f.type(f.cell(), QStringLiteral("70000"));
        f.agree(QStringLiteral("err"), QStringLiteral("a value out of the range of the type"));
        f.type(f.cell(), QStringLiteral("Small"));
        f.agree(QStringLiteral("ok"), QStringLiteral("a lossless conversion"));
        f.type(f.cell(), QStringLiteral("Big"));
        f.agree(QStringLiteral("warn"), QStringLiteral("a conversion that can lose a part of the value"));
        f.type(f.cell(), QStringLiteral("Title"));
        f.agree(QStringLiteral("err"), QStringLiteral("a text where a number is needed"));
        check(f.detail().contains(QStringLiteral("String")) && f.detail().contains(QStringLiteral("uint16"))
             , where + QStringLiteral("the status names both types"));

        f.type(f.cell(), QStringLiteral("Count"));
        f.agree(QStringLiteral("ok"), QStringLiteral("an attribute of the same type"));

        // The attribute changes on another page, the operation itself stays as it is.
        const uint32_t count = f.model.getData().getAttributes().findElement(QStringLiteral("Count"))->getId();
        f.model.getAttributeModel().setType(count, QStringLiteral("String"));
        pump();
        f.agree(QStringLiteral("err"), QStringLiteral("the attribute got another type"));
        f.model.getUndoStack().undo();
        pump();
        f.agree(QStringLiteral("ok"), QStringLiteral("the type of the attribute is back"));
        f.model.getAttributeModel().deleteAttribute(count);
        pump();
        f.agree(QStringLiteral("err"), QStringLiteral("the attribute is deleted"));
        f.model.getUndoStack().undo();
        pump();

        f.pick(f.editor->actionCombo(), QStringLiteral("paint"));
        f.type(f.cell(), QStringLiteral("Blue"));
        f.agree(QStringLiteral("err"), QStringLiteral("a name the enumeration does not have"));
        f.type(f.cell(), QStringLiteral("Green"));
        f.agree(QStringLiteral("ok"), QStringLiteral("a name of the enumeration"));

        f.pick(f.editor->actionCombo(), f.editor->actionCombo()->itemText(0));
        f.pick(f.editor->eventCombo(), QStringLiteral("Level"));
        f.agree(QStringLiteral("err"), QStringLiteral("an event with a parameter without a value"));
        f.type(f.cell(true), QStringLiteral("7"));
        f.agree(QStringLiteral("ok"), QStringLiteral("an event with its value"));

        // The caret stays in the cell: the status must not wait until the cell is left.
        QComboBox* cell = f.cell(true);
        check(cell != nullptr, where + QStringLiteral("the event has a value cell"));
        if (cell != nullptr)
        {
            commitText(cell, QStringLiteral("seven"));
            check(cell->lineEdit()->hasFocus(), where + QStringLiteral("the cell keeps the caret after Return"));
            f.agree(QStringLiteral("err"), QStringLiteral("a wrong value with the caret still in the cell"));
        }

        // Two findings at once: the line shows one of them, its tooltip names both.
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        check(f.detail().contains(QStringLiteral("doWork")) && f.detail().contains(QStringLiteral("seven"))
             , where + QStringLiteral("the tooltip of the status line lists every finding"));

        f.editor->clearBinding();
        pump();
        checkEq(f.word(), QString(), where + QStringLiteral("no list, no status line"));
    }

    // A row with a value that does not fit is marked without hovering, a sound row is not.
    void marksRows()
    {
        Fixture f(eScope::Transition);
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        check(f.marked(), QStringLiteral("a required parameter without a value is marked"));
        const QString unmapped = (f.nameLabel() != nullptr) ? f.nameLabel()->styleSheet() : QString();

        const struct { const char* value; bool marked; } cases[] =
        {
              { "5",       false }
            , { "70000",   true  }
            , { "Count",   false }
            , { "Small",   false }
            , { "Big",     true  }
            , { "Title",   true  }
            , { "amount",  false }
            , { "word",    true  }
        };

        for (const auto& entry : cases)
        {
            const QString value = QString::fromLatin1(entry.value);
            f.type(f.cell(), value);
            check(f.marked() == entry.marked, QStringLiteral("value '%1': a mark is %2").arg(value, entry.marked ? QStringLiteral("expected") : QStringLiteral("not expected")));
            const QLabel* label = f.nameLabel();
            check((label != nullptr) && (label->toolTip().isEmpty() != entry.marked), QStringLiteral("value '%1': only a marked name explains itself").arg(value));
        }

        f.type(f.cell(), QStringLiteral("Title"));
        check((f.nameLabel() != nullptr) && (f.nameLabel()->styleSheet() != unmapped), QStringLiteral("a wrong type does not look like a missing value"));

        QComboBox* cell = f.cell();
        if (cell != nullptr)
        {
            commitText(cell, QStringLiteral("5"));
            check(cell->lineEdit()->hasFocus() && (f.marked() == false), QStringLiteral("a corrected value loses its mark with the caret still in the cell"));
            commitText(cell, QStringLiteral("word"));
            check(cell->lineEdit()->hasFocus() && f.marked(), QStringLiteral("a wrong value gets its mark with the caret still in the cell"));
        }
    }

    // The canvas edge carries its mark for a wrong type too, and follows a change made elsewhere.
    void canvasFollowsTheType()
    {
        Fixture f(eScope::Transition);
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        f.type(f.cell(), QStringLiteral("Count"));

        SMDesign page(f.model);
        page.resize(900, 600);
        page.show();
        pump();

        const auto marked = [&page, &f]() -> bool
        {
            const SMEdgeItem* edge = dynamic_cast<SMEdgeItem*>(page.getScene().findCanvasItem(f.trans->getId()));
            check(edge != nullptr, QStringLiteral("the transition is on the canvas"));
            return (edge != nullptr) && edge->getActionText().startsWith(QStringLiteral("(!)"));
        };

        check(marked() == false, QStringLiteral("a fitting mapping carries no mark on the canvas"));
        const uint32_t count = f.model.getData().getAttributes().findElement(QStringLiteral("Count"))->getId();
        f.model.getAttributeModel().setType(count, QStringLiteral("String"));
        pump();
        check(marked(), QStringLiteral("the canvas marks the action when the attribute gets a wrong type"));
        f.model.getUndoStack().undo();
        pump();
        check(marked() == false, QStringLiteral("the canvas mark goes with the undo"));
    }

    // Icons and tooltips instead of bare signs.
    void timerButtons()
    {
        Fixture f(eScope::Enter);
        f.click("smTimerStart");
        for (const char* name : { "smTimerStart", "smTimerStop", "smTimerRemove" })
        {
            const QToolButton* button = f.button(name);
            const QString what = QString::fromLatin1(name);
            check((button != nullptr) && (button->icon().isNull() == false), what + QStringLiteral(" has an icon"));
            check((button != nullptr) && (button->toolTip().isEmpty() == false), what + QStringLiteral(" has a tooltip"));
        }

        for (const QToolButton* button : f.editor->findChildren<QToolButton*>())
        {
            check((button->text() != QStringLiteral("x")) && (button->text().startsWith(QLatin1Char('+')) == false)
                 , QStringLiteral("a button is labelled '%1'").arg(button->text()));
        }
    }

    // A value cell opens its list on a click, selects all on a double click, and Esc leaves the
    // document as it was.
    void cellGestures()
    {
        Fixture f(eScope::Transition);
        f.pick(f.editor->actionCombo(), QStringLiteral("doWork"));
        f.type(f.cell(), QStringLiteral("5"));
        QComboBox* cell = f.cell();
        check(cell != nullptr, QStringLiteral("the action has a value cell"));
        if (cell == nullptr)
        {
            return;
        }

        QLineEdit* edit = cell->lineEdit();
        const int steps = f.model.getUndoStack().index();
        edit->setFocus();
        edit->setText(QStringLiteral("99"));
        pressKey(Qt::Key_Escape);
        checkEq(edit->text(), QStringLiteral("5"), QStringLiteral("Esc puts the old value back"));
        f.outside->setFocus();
        pump();
        checkEq(f.stored(), QStringLiteral("doWork(count=Value:5)"), QStringLiteral("Esc changes nothing in the document"));
        check(f.model.getUndoStack().index() == steps, QStringLiteral("Esc adds no undo step"));

        // After a commit with the caret still in the cell, Esc goes back to the committed value.
        commitText(f.cell(), QStringLiteral("6"));
        f.cell()->lineEdit()->setText(QStringLiteral("99"));
        pressKey(Qt::Key_Escape);
        f.outside->setFocus();
        pump();
        checkEq(f.stored(), QStringLiteral("doWork(count=Value:6)"), QStringLiteral("Esc keeps the value committed before"));

        cell = f.cell();
        edit = cell->lineEdit();
        const QPointF spot(4.0, 4.0);
        const auto mouse = [edit, spot](QEvent::Type type, Qt::MouseButtons held)
        {
            QMouseEvent event(type, spot, edit->mapToGlobal(spot), Qt::LeftButton, held, Qt::NoModifier);
            QApplication::sendEvent(edit, &event);
        };

        mouse(QEvent::MouseButtonPress, Qt::LeftButton);
        check(cell->view()->isVisible() == false, QStringLiteral("the press alone opens nothing"));
        mouse(QEvent::MouseButtonRelease, Qt::NoButton);
        check(cell->view()->isVisible(), QStringLiteral("a click in the cell opens its list"));
        cell->hidePopup();

        edit->deselect();
        mouse(QEvent::MouseButtonDblClick, Qt::LeftButton);
        checkEq(edit->selectedText(), edit->text(), QStringLiteral("a double click selects the whole value"));
        check(f.model.getUndoStack().index() == steps + 1, QStringLiteral("clicking adds no undo step"));
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    qputenv("QT_QPA_PLATFORM", QByteArrayLiteral("offscreen"));
    QApplication app(argc, argv);

    for (eScope scope : { eScope::Enter, eScope::Exit, eScope::Transition })
    {
        std::printf("sect: the document after an edit (%s)\n", qPrintable(scopeName(scope)));
        storesEveryKind(scope);
        changesAndRemoves(scope);
        std::printf("sect: the status line (%s)\n", qPrintable(scopeName(scope)));
        statusFollowsTheEdit(scope);
    }

    std::printf("sect: stimulus parameters\n");
    offersStimulusParameters();
    std::printf("sect: marked rows\n");
    marksRows();
    std::printf("sect: canvas mark\n");
    canvasFollowsTheType();
    std::printf("sect: timer buttons\n");
    timerButtons();
    std::printf("sect: gestures of a value cell\n");
    cellGestures();

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
