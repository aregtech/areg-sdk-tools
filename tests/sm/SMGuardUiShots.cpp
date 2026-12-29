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
 *  \file        tests/sm/SMGuardUiShots.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Guard editor UI harness: drives the REAL SMGuardBar and Methods
 *               page widgets programmatically (no input injection), checks the field
 *               invariants and the form-first parity at widget level, and saves
 *               QWidget::grab() screenshots (lens, grid, island, Methods page).
 *
 *               Usage: lusan_sm_guard_ui_shots <doc.fsml> [grab dir]
 *
 ************************************************************************/

#include "lusan/data/sm/SMMethodKind.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/SMTransition.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/sm/SMGuardCommands.hpp"
#include "lusan/model/common/MethodModel.hpp"
#include "lusan/model/sm/SMGuardParser.hpp"
#include "lusan/model/sm/SMGuardRender.hpp"
#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/view/sm/SMArgMapTable.hpp"
#include "lusan/view/sm/SMGuardBar.hpp"
#include "lusan/view/sm/SMGuardHelpCard.hpp"
#include "lusan/view/sm/SMGuardCallsOutline.hpp"
#include "lusan/view/sm/SMGuardCatalog.hpp"
#include "lusan/view/sm/SMHoverCard.hpp"
#include "lusan/view/sm/SMGuardDataPanel.hpp"
#include "lusan/view/sm/SMGuardField.hpp"
#include "lusan/view/sm/SMGuardHelpCard.hpp"
#include "lusan/view/sm/SMGuardPopout.hpp"
#include "lusan/view/sm/SMInlineToken.hpp"
#include "lusan/view/sm/SMIslandEditor.hpp"
#include "lusan/view/sm/SMMethod.hpp"
#include "lusan/view/common/MethodListView.hpp"
#include "lusan/view/sm/SMRefCompleter.hpp"
#include "lusan/view/sm/SMSignatureCard.hpp"
#include "lusan/view/sm/NEGuardStyle.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include "lusan/view/sm/SMAccordion.hpp"
#include <QClipboard>
#include <QComboBox>
#include <QTextDocument>
#include <QDir>
#include <QGuiApplication>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QMimeData>
#include <QPushButton>
#include <QScreen>
#include <QScrollArea>
#include <QScrollBar>
#include <QTextCursor>
#include <QToolButton>
#include <QTreeWidget>
#include <cstdio>

/**
 * \class   ProbeField
 * \brief   Lifts the field's clipboard overrides to public, so the copy/paste legs of
 *          the field are exercised directly on the real code paths -- the system
 *          clipboard is not reachable from a harness process on every desktop.
 **/
class ProbeField : public SMGuardField
{
public:
    using SMGuardField::SMGuardField;
    using SMGuardField::createMimeDataFromSelection;
    using SMGuardField::insertFromMimeData;
};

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

    void checkEq(const QString& actual, const QString& expected, const char* what)
    {
        ++gChecks;
        if (actual != expected)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n         expected: %s\n         actual  : %s\n",
                        what, expected.toStdString().c_str(), actual.toStdString().c_str());
        }
    }

    //!< Spins the event loop for \p ms (deferred rebuilds, debounce, delayed commits).
    void pump(int ms)
    {
        LusanTest::letPass(ms);
    }

    //!< Sends a synthetic key press+release carrying \p text to \p w (drives the field's keys).
    void typeChar(QWidget* w, int key, const QString& text)
    {
        QKeyEvent press(QEvent::KeyPress, key, Qt::NoModifier, text);
        QApplication::sendEvent(w, &press);
        QKeyEvent release(QEvent::KeyRelease, key, Qt::NoModifier, text);
        QApplication::sendEvent(w, &release);
    }

    void grab(QWidget* widget, const QString& dir, const char* name)
    {
        const QString path = dir + QLatin1Char('/') + QString::fromLatin1(name);
        if (widget->grab().save(path))
        {
            std::printf("  [SHOT] %s\n", path.toStdString().c_str());
        }
        else
        {
            std::printf("  [WARN] could not save %s\n", path.toStdString().c_str());
        }
    }

    //!< The first transition of the document (the demo machine has exactly one).
    uint32_t firstTransition(const StateMachineData& data)
    {
        for (const SMStateEntry* state : data.getStates().getElements())
        {
            if (state == nullptr)
                continue;
            for (const SMTransitionEntry* transition : state->getTransitions().getElements())
            {
                if ((transition != nullptr) && (transition->isInitial() == false))
                {
                    return transition->getId();
                }
            }
        }

        return 0u;
    }

    //!< Installs guard \p text through the same command path the field commit uses.
    void setGuard(StateMachineModel& model, uint32_t transitionId, const QString& text)
    {
        SMGuard guard = SMGuardParser::parseToGuard(model.getData(), transitionId, text);
        model.getUndoStack().push(SMGuardCommands::setGuard(model.getData(), model.getNotifier(), transitionId, guard, QStringLiteral("set")));
    }

    QString guardText(const StateMachineModel& model, uint32_t transitionId)
    {
        const SMTransitionEntry* transition = model.getData().findTransitionById(transitionId);
        return (transition != nullptr) ? SMGuardRender::guardText(model.getData(), transitionId, transition->getGuard()) : QString();
    }

    //!< The DISPLAY name (PropName) of the first folded chip token in the field, or empty.
    QString firstChipName(SMGuardField* field)
    {
        const QString text = field->toPlainText();
        QTextCursor cursor(field->document());
        for (int i = 0; i < text.length(); ++i)
        {
            if (text.at(i) == QChar::ObjectReplacementCharacter)
            {
                cursor.setPosition(i + 1);
                const QTextCharFormat format = cursor.charFormat();
                if (SMInlineToken::isChip(format))
                {
                    return format.property(SMInlineToken::PropName).toString();
                }
            }
        }

        return QString();
    }
}

int main(int argc, char** argv)
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    QApplication app(argc, argv);
    if (argc < 2)
    {
        std::printf("usage: lusan_sm_guard_ui_shots <doc.fsml> [grab dir]\n");
        return 2;
    }

    const QString docPath = QString::fromLocal8Bit(argv[1]);
    const QString grabDir = (argc > 2) ? QString::fromLocal8Bit(argv[2]) : QStringLiteral(".");
    QDir().mkpath(grabDir);

    StateMachineModel model;
    if (model.loadFromFile(docPath) == false)
    {
        std::printf("cannot load %s\n", docPath.toStdString().c_str());
        return 2;
    }

    const uint32_t transId = firstTransition(model.getData());
    check(transId != 0u, "the demo document has a transition");
    if (transId == 0u)
    {
        return 1;
    }


    SMGuardBar bar(model);
    bar.resize(640, 520);
    bar.show();
    bar.setTransition(transId);
    pump(150);

    // ---- the running example B committed into the guard --------------------
    std::printf("[ RUN  ] guardExample\n");
    setGuard(model, transId, QStringLiteral("WalkRequested && (has_waiting(count) || count >= MIN_WAITING) && !IsNightMode"));
    pump(300);
    grab(&bar, grabDir, "guard-open.png");

    // ---- The island token is ONE character to caret/selection/clipboard --
    std::printf("[ RUN  ] islandAtomicity\n");
    const QString body = QStringLiteral(" const uint16_t effective = count + 2u;\n return effective >= MIN_WAITING; ");
    const QString islandText = QStringLiteral("WalkRequested && {") + body + QStringLiteral("}");
    setGuard(model, transId, islandText);
    pump(300);

    SMGuardField* field = bar.field();
    check(field->islandCount() == 1, "the island folded to one token");
    checkEq(field->islandBody(0), body, "the token carries the body byte-exact");

    // F1 belongs to the guard editor while it has the focus, not to a shortcut of the window.
    QKeyEvent helpOverride(QEvent::ShortcutOverride, Qt::Key_F1, Qt::NoModifier);
    helpOverride.ignore();
    QApplication::sendEvent(field, &helpOverride);
    check(helpOverride.isAccepted(), "the guard editor claims F1 ahead of the window shortcuts");
    QKeyEvent helpPress(QEvent::KeyPress, Qt::Key_F1, Qt::NoModifier);
    QApplication::sendEvent(field, &helpPress);
    SMGuardHelpCard* helpCard = bar.findChild<SMGuardHelpCard*>();
    check((helpCard != nullptr) && helpCard->isVisible(), "F1 in the guard editor opens its help card");
    if (helpCard != nullptr)
    {
        helpCard->hide();
    }

    // Caret: crossing the token is one step.
    const QString docText = field->toPlainText();
    const int tokenAt = docText.indexOf(QChar(0xFFFC));
    check(tokenAt >= 0, "the token is one character in the document");
    QTextCursor cursor = field->textCursor();
    cursor.setPosition(tokenAt);
    field->setTextCursor(cursor);
    cursor.movePosition(QTextCursor::Right);
    check(cursor.position() == tokenAt + 1, "caret crosses the island in ONE step");

    // Selection + copy: the mime data built from the selection expands the island
    // byte-exact (the real createMimeDataFromSelection override, no system clipboard).
    ProbeField probe(model);
    probe.resize(600, 60);
    probe.show();
    probe.setTarget(transId);
    pump(300);
    check(probe.islandCount() == 1, "the probe field folded the island");

    probe.selectAll();
    QMimeData* copied = probe.createMimeDataFromSelection();
    check(copied != nullptr, "copy builds mime data");
    if (copied != nullptr)
    {
        checkEq(copied->text(), islandText, "copy round-trips the island byte-exact");
    }

    // Paste: the balanced block re-enters as a token with the same body (the real
    // insertFromMimeData override).
    probe.selectAll();
    probe.textCursor().removeSelectedText();
    check(probe.islandCount() == 0, "the probe field was cleared");
    if (copied != nullptr)
    {
        probe.insertFromMimeData(copied);
        pump(250);
        check(probe.islandCount() == 1, "paste recreated the island token");
        checkEq(probe.islandBody(0), body, "pasted body is byte-exact");
        checkEq(probe.committableText(), islandText, "pasted committable text is byte-exact");
        delete copied;
    }

    probe.hide();
    checkEq(field->committableText(), islandText, "committable text round-trips byte-exact");

    // ---- The island editor --------------------------------------------------
    std::printf("[ RUN  ] islandEditor\n");
    bar.islandEditor()->openFor(model, transId, 0, body);
    pump(150);
    check(bar.islandEditor()->isVisible(), "the island editor is open");
    grab(&bar, grabDir, "island-open.png");
    bar.islandEditor()->hide();

    // ---- accordion: selecting a call binds the inline Arguments table (retired grid) ----
    // The old two-way mapping popover (SMMappingGrid) is replaced by the accordion Arguments
    // table (SMArgMapTable + SMArgSinkGuard). The inline-mapping parity (a mapping rewrites the
    // tree, one undo restores both) is covered headless in SMArgMapTableTests; here we assert the
    // outline lists the call and selecting it binds the shared table.
    std::printf("[ RUN  ] accordionArguments\n");
    setGuard(model, transId, QStringLiteral("has_waiting(count)"));
    pump(300);

    // Section order is Generated (0), Conditions (1), Arguments (2) -- Generated sits directly
    // under the editor.
    bar.accordion()->setCurrentIndex(1);        // the Conditions pickup section.
    pump(50);
    check(bar.accordion()->isSectionOpen(1), "the Conditions section opens from the accordion");
    check(bar.calls()->insertRowCount() >= 1, "the Conditions pickup list offers the condition method");
    pump(150);
    // The Arguments table follows the single call in the guard (caret-driven binding).
    check((bar.args() != nullptr) && (bar.args()->rowCount() >= 1), "the Arguments table binds to the guard's call");
    bar.accordion()->setCurrentIndex(2);        // the Arguments section, for the shot.
    pump(50);
    check(bar.accordion()->isSectionOpen(2), "opening Arguments closed Conditions (compact mode)");
    check(bar.accordion()->isSectionOpen(1) == false, "compact mode keeps exactly one section open");
    grab(&bar, grabDir, "accordion-arguments.png");

    // ---- the Data catalog: the whole insertable universe, browsable ------------------
    // The completer answers "what fits here" only after you type `#`. The Data
    // section answers "what may I even use?" without typing anything.
    std::printf("[ RUN  ] dataCatalog\n");
    {
        setGuard(model, transId, QStringLiteral("has_waiting(count)"));
        pump(300);
        bar.accordion()->setCurrentIndex(3);        // the Data section
        pump(100);

        SMGuardDataPanel* data = bar.dataPanel();
        check(data != nullptr, "the bar owns a Data catalog panel");
        const int all = (data != nullptr) ? data->symbolRowCount() : 0;
        check(all >= 4, "the catalog lists parameters, attributes, constants and conditions");

        data->setFilter(QStringLiteral("has_waiting"));
        pump(50);
        check(data->symbolRowCount() < all, "the search box narrows the catalog");
        check(data->symbolRowCount() >= 1, "the searched symbol is still listed");

        data->setFilter(QString());
        pump(50);
        check(data->symbolRowCount() == all, "clearing the search restores the whole universe");
        grab(&bar, grabDir, "guard-data-catalog.png");

        // Enter in the two lists inserts the selected entry, on every system.
        const auto insertsByEnter = [&](const QString& name, const QString& text) {
                setGuard(model, transId, QString());
                pump(300);
                QListWidget* list{ bar.findChild<QListWidget*>(name) };
                const QList<QListWidgetItem*> found{ list != nullptr ? list->findItems(text, Qt::MatchContains) : QList<QListWidgetItem*>() };
                if (found.isEmpty())
                    return false;

                list->setCurrentItem(found.last());
                list->setFocus();
                QKeyEvent enter(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier);
                QApplication::sendEvent(list, &enter);
                pump(100);
                return field->committableText().contains(text);
            };
        bar.activateWindow();
        check(insertsByEnter(QStringLiteral("smGuardDataList"), QStringLiteral("has_waiting")), "Enter inserts the entry of the Data list");
        bar.accordion()->setCurrentIndex(1);
        pump(50);
        check(insertsByEnter(QStringLiteral("smGuardCallsList"), QStringLiteral("has_waiting")), "Enter inserts the entry of the Conditions list");
    }

    // ---- inserting a condition lands the caret ON its first unmapped formal ----------
    // A freshly inserted call has every formal unmapped; leaving the caret after the whole call
    // makes the developer hunt for the first slot.
    std::printf("[ RUN  ] firstGhostSelected\n");
    {
        setGuard(model, transId, QStringLiteral("has_waiting()"));
        pump(300);
        check(field->selectFirstGhost(), "an unmapped formal is found and selected");
        checkEq(field->textCursor().selectedText(), QStringLiteral("<count>")
              , "the selection IS the first unmapped formal's ghost, ready to be typed over");

        setGuard(model, transId, QStringLiteral("has_waiting(count)"));
        pump(300);
        check(field->selectFirstGhost() == false, "a fully mapped call leaves the caret alone");
    }

    // ---- canvas label: a long or block-carrying guard collapses STRUCTURALLY ----------
    // The transition label on the design canvas has room for a few words. A short plain guard is
    // shown whole; a long one keeps its condition names and drops the bulk; an inline C++ block
    // says what it IS, not what it contains.
    std::printf("[ RUN  ] canvasSummary\n");
    {
        const StateMachineData& data = model.getData();

        setGuard(model, transId, QStringLiteral("count > 3"));
        const SMTransitionEntry* t1 = data.findTransitionById(transId);
        checkEq(SMGuardRender::canvasSummary(data, transId, t1->getGuard()), QStringLiteral("count > 3")
              , "a short plain guard summarises to itself");

        setGuard(model, transId, QStringLiteral("has_waiting(count) && WalkRequested"));
        const SMTransitionEntry* t2 = data.findTransitionById(transId);
        checkEq(SMGuardRender::canvasSummary(data, transId, t2->getGuard())
              , QStringLiteral("has_waiting(...) && WalkRequested")
              , "a condition call keeps its name and collapses its arguments");

        setGuard(model, transId, QStringLiteral("{ return count > 3; } && WalkRequested"));
        const SMTransitionEntry* t3 = data.findTransitionById(transId);
        checkEq(SMGuardRender::canvasSummary(data, transId, t3->getGuard())
              , QStringLiteral("this -> bool && WalkRequested")
              , "an inline block reads as the anonymous lambda it is");
    }

    setGuard(model, transId, QString());
    pump(150);

    // ---- Catalog / Insert produces the same id-bound tree as typing --------
    std::printf("[ RUN  ] catalogInsert\n");
    {
        const QList<SMGuardSymbol> catalog = SMGuardCatalog::build(model.getData(), transId);
        const SMGuardSymbol* value = nullptr;
        const SMGuardSymbol* call  = nullptr;
        for (const SMGuardSymbol& sym : catalog)
        {
            if ((value == nullptr) && (sym.isCall == false)) { value = &sym; }
            if ((call == nullptr) && sym.isCall)             { call = &sym; }
        }

        check(value != nullptr, "the catalog offers a value symbol to insert");
        if (value != nullptr)
        {
            setGuard(model, transId, QString());
            pump(200);
            field->setFocus();
            field->insertReference(*value);         // inserts the canonical reference and commits.
            pump(300);
            const QString viaInsert = guardText(model, transId);

            setGuard(model, transId, value->mention());     // type the same canonical reference.
            pump(300);
            const QString viaType = guardText(model, transId);
            checkEq(viaInsert, viaType, "inserting a symbol == typing its canonical reference (id-bound)");
        }

        if (call != nullptr)
        {
            setGuard(model, transId, QString());
            pump(200);
            field->setFocus();
            field->insertReference(*call);          // inserts `#cond:name()`, caret in the parens.
            pump(150);
            check(field->committableText().contains(call->name + QLatin1Char('(')), "inserting a call inserts name( with the caret in the parens");
        }
    }

    // The unmapped-argument warning list and the raw-collision quick-fix bar were REMOVED from the
    // Conditions tab: the Arguments section already shows which formals
    // are unmapped and the status line already states any error, so both advisory strips were
    // duplicative clutter. The multi-kind bindRaw disambiguation picker itself still exists on the
    // field and is covered by the completer checks above.

    // ---- form-first parity: the clause popover path equals the typed path -----
    std::printf("[ RUN  ] formFirstParity\n");
    setGuard(model, transId, QString());
    pump(300);
    field->appendClause(QStringLiteral("&&"), QStringLiteral("has_waiting(count)"));
    pump(600);      // the visible-insert delay plus the deferred rebuild
    checkEq(guardText(model, transId), QStringLiteral("has_waiting(count)"), "the popover-built clause committed");

    const SMTransitionEntry* transition = model.getData().findTransitionById(transId);
    SMGuardParser::Result typed = SMGuardParser::parse(model.getData(), transId, QStringLiteral("has_waiting(count)"));
    check((transition != nullptr) && typed.resolved() && (typed.tree != nullptr)
          && transition->getGuard().isOk()
          && transition->getGuard().getTree()->equals(*typed.tree)
        , "the stored tree equals the typed-path tree");
    delete typed.tree;

    // ---- Committed references fold into chips; committable/clipboard exact ----
    std::printf("[ RUN  ] chips\n");
    setGuard(model, transId, QStringLiteral("WalkRequested && count >= MIN_WAITING"));
    pump(300);
    check(field->chipCount() == 3, "three references folded into chips (attr, param, const)");
    checkEq(field->committableText(), QStringLiteral("WalkRequested && count >= MIN_WAITING")
          , "committableText expands chips to canonical text (no markers reach the tree, 12.7)");
    grab(&bar, grabDir, "guard-chips.png");

    {
        ProbeField chipProbe(model);
        chipProbe.resize(600, 60);
        chipProbe.show();
        chipProbe.setTarget(transId);
        pump(300);
        check(chipProbe.chipCount() == 3, "the probe folded the same three chips");
        chipProbe.selectAll();
        QMimeData* chipCopy = chipProbe.createMimeDataFromSelection();
        check(chipCopy != nullptr, "copy builds mime data over chips");
        if (chipCopy != nullptr)
        {
            checkEq(chipCopy->text(), QStringLiteral("WalkRequested && count >= MIN_WAITING")
                  , "chip clipboard round-trips byte-exact");
            delete chipCopy;
        }
        chipProbe.hide();
    }

    // ---- the hover explanation: ONE surface, rendered as tooltip rich text ----
    // The arbitration itself (tooltip over a chip, silence everywhere else) is a hover and cannot be
    // driven offscreen; what IS testable here is that every symbol the editor can hold produces a
    // real explanation, since an empty tip is what the field reads as "say nothing".
    std::printf("[ RUN  ] symbolTip\n");
    {
        const QList<SMGuardSymbol> catalog = SMGuardCatalog::build(model.getData(), transId);
        check(catalog.isEmpty() == false, "the example document offers symbols to explain");
        bool everyTipSpeaks = true;
        bool everyTipNamesIt = true;
        bool everyTipShowsGenerated = true;
        for (const SMGuardSymbol& sym : catalog)
        {
            const QString tip = SMHoverCard::symbolTip(model, transId, sym);
            if (tip.isEmpty())                               { everyTipSpeaks = false; }
            if (tip.contains(sym.name.toHtmlEscaped()) == false) { everyTipNamesIt = false; }
            if (tip.contains(QStringLiteral("called as")) == false) { everyTipShowsGenerated = false; }
        }

        check(everyTipSpeaks, "every catalog symbol has something to say on hover");
        check(everyTipNamesIt, "every tip names the symbol it explains");
        check(everyTipShowsGenerated, "every tip shows the generated form");
    }

    // ---- the (?) card on a screen too small for it: nothing is lost, it scrolls ----
    // The card opens at its natural size and is capped to the screen, so on a laptop the cap is what
    // the user meets. What has to hold there is that the content becomes SCROLLABLE rather than
    // clipped: a word-wrapped label happily shrinks to one line and draws the rest outside itself,
    // which looks identical to a short card and loses the last sections in silence.
    std::printf("[ RUN  ] helpCardScroll\n");
    {
        SMGuardHelpCard help;
        QScrollArea* scroll = help.findChild<QScrollArea*>(QStringLiteral("smGuardHelpScroll"));
        check(scroll != nullptr, "the help card holds its content in a scroll area");
        if (scroll != nullptr)
        {
            const QSize natural = help.sizeHint();
            help.resize(natural);
            help.show();
            pump(150);

            QScrollBar* vbar = scroll->verticalScrollBar();
            const int fullHeight = scroll->widget()->height();
            check(fullHeight > 0, "the card has content to show");
            check(vbar->maximum() == 0, "at its natural size the card needs no scrolling");

            // A quarter of the card's own height stands in for a screen it does not fit on.
            help.resize(natural.width(), qMax(120, natural.height() / 4));
            pump(150);

            check(vbar->maximum() > 0, "a card taller than its window can be scrolled");
            check(vbar->maximum() + scroll->viewport()->height() >= scroll->widget()->height()
                , "scrolling reaches the bottom of the content");
            check(scroll->widget()->height() >= fullHeight
                , "the squeezed content keeps its full height instead of compressing its text");

            vbar->setValue(vbar->maximum());
            pump(100);
            const QWidget* last = scroll->widget()->layout()->itemAt(scroll->widget()->layout()->count() - 1)->widget();
            check(last != nullptr, "the card ends with a widget");
            if (last != nullptr)
            {
                // Scrolling moves the content widget itself, so its own y is the offset: the last
                // section sits at last->y() inside a widget parked at a negative y.
                const int lastBottom = scroll->widget()->y() + last->y() + last->height();
                check(lastBottom <= scroll->viewport()->height()
                    , "scrolled to the end, the last section is inside the viewport");
            }

            // Opened for real, the card is a popup, and a popup delivers keys to its own focus
            // widget or to nothing at all. A small screen is often a laptop with no wheel worth
            // the name, so PageDown and the arrows have to work.
            help.hide();
            help.popupAt(bar);
            pump(150);
            check(help.focusWidget() == scroll, "the opened card puts focus where the keys can scroll");
            help.resize(help.width(), qMax(120, natural.height() / 4));
            pump(150);

            const int before = vbar->value();
            typeChar(scroll, Qt::Key_PageDown, QString());
            pump(100);
            check(vbar->maximum() > 0, "the squeezed popup still has content below the fold");
            check(vbar->value() > before, "PageDown scrolls the card");

            help.hide();
        }
    }

    // ---- The reference completer: pass-through, Esc, filter, clamp ----
    std::printf("[ RUN  ] completer\n");
    setGuard(model, transId, QString());
    pump(200);
    field->setFocus();
    SMRefCompleter* comp = field->findChild<SMRefCompleter*>(QStringLiteral("smRefCompleter"));
    check(comp != nullptr, "the field owns a reference completer");
    if (comp != nullptr)
    {
        typeChar(field, Qt::Key_NumberSign, QStringLiteral("#"));
        pump(120);
        check(comp->isVisible(), "typing @ opens the completer");

        // 12.6 pass-through: typing narrows the list AND the characters reach the document.
        typeChar(field, Qt::Key_W, QStringLiteral("W"));
        typeChar(field, Qt::Key_A, QStringLiteral("a"));
        pump(120);
        check(field->committableText().contains(QStringLiteral("#Wa")), "typed characters pass through to the document (no swallow, 12.6)");
        check(comp->isVisible(), "the completer stays open while typing");

        // Esc closes but keeps the text; it does not reopen for the same token.
        typeChar(field, Qt::Key_Escape, QString());
        pump(80);
        check(comp->isVisible() == false, "Esc closes the completer");
        check(field->committableText().contains(QStringLiteral("#Wa")), "Esc keeps the typed characters");
        typeChar(field, Qt::Key_L, QStringLiteral("l"));
        pump(80);
        check(comp->isVisible() == false, "the completer does not reopen for the same token after Esc");
    }

    // Widget-level: a `@kind:` filter shows only that kind and inserts the canonical @kind:name;
    // a caret at the screen corner keeps the popup fully on-screen (12.5).
    {
        SMRefCompleter probe;
        probe.setSymbols(SMGuardCatalog::build(model.getData(), transId));
        probe.showFor({ SMGuardSymbol::eRefKind::Attr }, QString(), QRect(QPoint(120, 120), QSize(2, 16)));
        const SMGuardSymbol* cur = probe.currentSymbol();
        check((cur != nullptr) && (cur->refkind == SMGuardSymbol::eRefKind::Attr), "a #attr: filter shows only attributes");
        if (cur != nullptr)
        {
            check(cur->mention().startsWith(QStringLiteral("#attr:")), "an attribute inserts as #attr:name");
        }

        const QRect avail = QGuiApplication::primaryScreen()->availableGeometry();
        probe.showFor({}, QString(), QRect(QPoint(avail.right() - 2, avail.bottom() - 2), QSize(2, 16)));
        const QRect g = probe.geometry();
        check((g.left() >= avail.left()) && (g.top() >= avail.top())
              && (g.right() <= avail.right()) && (g.bottom() <= avail.bottom())
            , "the completer clamps within the screen at a corner caret (12.5)");
        probe.hide();
    }

    setGuard(model, transId, QString());
    pump(150);

    // ---- Signature help (the completer yields, then returns) ----
    std::printf("[ RUN  ] signatureHelp\n");
    setGuard(model, transId, QString());
    pump(150);
    field->setFocus();
    SMSignatureCard* sig = field->findChild<SMSignatureCard*>(QStringLiteral("smSignatureCard"));
    SMRefCompleter* comp2 = field->findChild<SMRefCompleter*>(QStringLiteral("smRefCompleter"));
    check(sig != nullptr, "the field owns a signature card");
    if ((sig != nullptr) && (comp2 != nullptr))
    {
        for (const QChar c : QStringLiteral("has_waiting("))
        {
            typeChar(field, c.unicode(), QString(c));
        }
        pump(150);
        check(sig->isVisible(), "signature help shows while the caret is inside a call's parentheses");

        // Typing '#' opens the completer OVER the tooltip and hides it.
        typeChar(field, Qt::Key_NumberSign, QStringLiteral("#"));
        pump(150);
        check(comp2->isVisible(), "typing @ inside the call opens the completer");
        check(sig->isVisible() == false, "the completer hides the signature card");

        // Closing the completer restores the signature card.
        typeChar(field, Qt::Key_Escape, QString());
        pump(150);
        check(comp2->isVisible() == false, "Esc closes the completer");
        check(sig->isVisible(), "closing the completer restores the signature card");
    }
    setGuard(model, transId, QString());
    pump(150);

    // ---- 12.3: a foreign rename re-projects the chips but keeps a half-typed token ----
    // Renaming a method on the Methods page while the guard field holds an uncommitted, half-typed
    // token must UPDATE the folded chips (the method chip respells to the new name) WITHOUT
    // reflowing the field -- the half-typed text the developer is mid-way through survives, and no
    // spurious undo step is manufactured.
    std::printf("[ RUN  ] foreignRenameKeepsTyping\n");
    {
        setGuard(model, transId, QStringLiteral("has_waiting(count)"));
        pump(300);
        check(field->chipCount() >= 1, "the call folded to a chip");
        checkEq(firstChipName(field), QStringLiteral("has_waiting"), "the method chip shows its name before the rename");

        const MethodEntry* hw = model.getData().getMethods().findMethod(QStringLiteral("has_waiting"));
        check(hw != nullptr, "the demo document has the has_waiting condition method");
        if (hw != nullptr)
        {
            const uint32_t methodId = hw->getId();

            // The developer types a half-typed token AFTER the committed call (uncommitted: the
            // 150 ms debounce has not fired and 'ReadyChk' is an incomplete identifier).
            field->setFocus();
            QTextCursor tail = field->textCursor();
            tail.movePosition(QTextCursor::End);
            field->setTextCursor(tail);
            field->insertPlainText(QStringLiteral(" && ReadyChk"));

            const int undoBefore = model.getUndoStack().index();

            // A foreign rename (Methods page): fires elementChanged(methodId != transitionId).
            model.getMethodModel().renameMethod(methodId, QStringLiteral("still_waiting"));
            pump(40);   // reproject is synchronous; stay well under the 150 ms commit debounce.

            checkEq(firstChipName(field), QStringLiteral("still_waiting"), "the method chip respelled to the new name (12.3 re-projection)");
            check(field->committableText().contains(QStringLiteral("ReadyChk")), "the half-typed token survived the foreign rename (12.3: no reflow)");
            check(field->committableText().contains(QStringLiteral("still_waiting")), "committable text carries the new canonical name, not the stale one");
            check(model.getUndoStack().index() == undoBefore + 1, "the rename is one undo step; the re-projection adds none");
        }
    }

    setGuard(model, transId, QString());
    pump(200);      // let the pending typing debounce fire (a no-op commit on the now-empty field)

    // ---- The pop-out editor (a bigger editor over the same model) ----
    // Open from the top strip, edit, OK -> the base reflows to the new tree (one undo step);
    // reopen, edit, Cancel -> the base is unchanged. The base is read-only the whole time a
    // pop-out owns editing. Shares the model, not the document (each field its own).
    std::printf("[ RUN  ] popout\n");
    setGuard(model, transId, QStringLiteral("WalkRequested"));
    pump(300);

    QToolButton* popoutBtn = bar.findChild<QToolButton*>(QStringLiteral("smGuardPopout"));
    check(popoutBtn != nullptr, "the Pop-out top-strip button exists");
    check((popoutBtn != nullptr) && popoutBtn->isEnabled(), "the Pop-out button is enabled");
    if (popoutBtn != nullptr)
    {
        popoutBtn->click();
    }
    pump(200);

    SMGuardPopout* popout = bar.popout();
    check(popout != nullptr, "clicking Pop-out opens the pop-out window");
    check((popout != nullptr) && popout->isVisible(), "the pop-out is visible and non-modal");
    check(field->isReadOnly(), "the base field is read-only while the pop-out is open");
    check((popoutBtn != nullptr) && (popoutBtn->isEnabled() == false), "the Pop-out button is disabled while a pop-out is open");
    if (popout != nullptr)
    {
        check(popout->field()->document() != field->document(), "the pop-out has its OWN document (not shared)");
        checkEq(popout->field()->committableText(), QStringLiteral("WalkRequested"), "the pop-out seeded from the base's committable text");
        grab(popout, grabDir, "guard-popout-open.png");

        // Edit in the pop-out, then OK: the base reflows from the model to the new tree, in ONE undo step.
        const int beforeOk = model.getUndoStack().index();
        popout->field()->setPlainText(QStringLiteral("WalkRequested && count >= MIN_WAITING"));
        pump(250);
        QPushButton* ok = popout->findChild<QPushButton*>(QStringLiteral("smGuardPopoutOk"));
        check(ok != nullptr, "the pop-out has an OK button");
        if (ok != nullptr)
        {
            ok->click();
        }
        pump(300);
        checkEq(guardText(model, transId), QStringLiteral("WalkRequested && count >= MIN_WAITING"), "OK reflows the base from the model (new tree)");
        check(model.getUndoStack().index() == beforeOk + 1, "one OK == one undo step");
        check(bar.popout() == nullptr, "the pop-out closed after OK");
        check(field->isReadOnly() == false, "the base field is editable again after OK");

        // Atomicity: one undo restores the whole prior guard.
        model.getUndoStack().undo();
        pump(200);
        checkEq(guardText(model, transId), QStringLiteral("WalkRequested"), "one undo restores the pre-OK guard");
        model.getUndoStack().redo();
        pump(200);
    }

    // Reopen, edit, Cancel: the base guard is untouched and pushes no undo step.
    if (popoutBtn != nullptr)
    {
        popoutBtn->click();
    }
    pump(200);
    SMGuardPopout* popout2 = bar.popout();
    check(popout2 != nullptr, "the pop-out reopens from the top strip");
    if (popout2 != nullptr)
    {
        const QString baseBefore = guardText(model, transId);
        const int beforeCancel = model.getUndoStack().index();
        popout2->field()->setPlainText(QStringLiteral("count >= MIN_WAITING"));
        pump(250);
        QPushButton* cancel = popout2->findChild<QPushButton*>(QStringLiteral("smGuardPopoutCancel"));
        check(cancel != nullptr, "the pop-out has a Cancel button");
        if (cancel != nullptr)
        {
            cancel->click();
        }
        pump(300);
        checkEq(guardText(model, transId), baseBefore, "Cancel leaves the base guard unchanged");
        check(model.getUndoStack().index() == beforeCancel, "Cancel pushes no undo step");
        check(bar.popout() == nullptr, "the pop-out closed after Cancel");
        check(field->isReadOnly() == false, "the base field is editable again after Cancel");
    }

    setGuard(model, transId, QString());
    pump(150);

    // ---- Adding a formal to a referenced condition keeps the existing mapping ----
    // Adding a parameter to a condition a guard already references was reported
    // to empty the Arguments table and lose the mapping. Bindings key on the formal's ID, so
    // the first formal's value must survive the add; the newly declared formal shows up unmapped
    // and its row is tinted amber. This reproduces that scenario end-to-end through the real table.
    // is_calm_hours is used here rather than has_waiting: the foreign-rename scenario above renamed
    // has_waiting to still_waiting and does not restore it, so is_calm_hours is the untouched condition.
    std::printf("[ RUN  ] addParamKeepsMapping\n");
    {
        setGuard(model, transId, QStringLiteral("is_calm_hours(count)"));
        pump(300);
        bar.accordion()->setCurrentIndex(2);        // open the Arguments section.
        pump(150);

        SMArgMapTable* args = bar.args();
        check(args != nullptr, "the Arguments table is bound to the referenced condition");
        if (args != nullptr)
        {
            check(args->rowCount() == 1, "is_calm_hours starts with a single formal");
            QComboBox* v0 = qobject_cast<QComboBox*>(args->valueWidget(0));
            check((v0 != nullptr) && (v0->currentText() == QStringLiteral("count")), "formal 0 is mapped to count");

            MethodEntry* hw = model.getData().getMethods().findMethod(QStringLiteral("is_calm_hours"));
            check(hw != nullptr, "the demo document has the is_calm_hours condition method");
            if (hw != nullptr)
            {
                // Add a SECOND formal on the Methods side: this fires elementChanged for the method
                // id (not the transition), so the table re-projects rather than the field reflowing.
                model.getMethodModel().createParam(hw, QStringLiteral("extra"));

                // The rebuild is deferred via QTimer::singleShot(0, ...); a synchronous assert here
                // would read the stale one-row projection. Pump the event loop first.
                pump(400);

                check(args->rowCount() == 2, "the added formal appears as a second row");

                QComboBox* r0 = qobject_cast<QComboBox*>(args->valueWidget(0));
                check((r0 != nullptr) && (r0->currentText() == QStringLiteral("count"))
                    , "formal 0 KEEPS its mapping across the parameter add (bind-by-id)");

                QComboBox* r1 = qobject_cast<QComboBox*>(args->valueWidget(1));
                check((r1 != nullptr) && r1->currentText().isEmpty(), "the newly declared formal is unmapped");

                const QString tint = NEGuardStyle::unmappedTint().name();
                QLabel* n1 = args->nameLabel(1);
                check((n1 != nullptr) && n1->styleSheet().contains(tint), "the unmapped formal's row is tinted amber");
                QLabel* n0 = args->nameLabel(0);
                check((n0 != nullptr) && (n0->styleSheet().contains(tint) == false), "the mapped formal's row is not tinted");
            }
        }
    }

    setGuard(model, transId, QString());
    pump(150);

    // ---- The Methods page kind split ----------------------------------------
    std::printf("[ RUN  ] methodsPage\n");
    SMMethod page(model.getMethodModel(), model);
    page.resize(980, 620);
    page.show();
    pump(250);

    QTreeWidget* tree = page.getList()->ctrlTableList();
    bool sawHandler = false;
    bool sawLambda = false;
    for (int i = 0; i < tree->topLevelItemCount(); ++i)
    {
        const QString kind = tree->topLevelItem(i)->text(1);
        sawHandler = sawHandler || (kind == QStringLiteral("h handler"));
        sawLambda = sawLambda || (kind == QStringLiteral("{} lambda"));
        if ((kind == QStringLiteral("h handler")) || (kind == QStringLiteral("{} lambda")))
        {
            tree->setCurrentItem(tree->topLevelItem(i));
        }
    }

    check(sawHandler, "the Methods page shows an 'h handler' condition");
    check(sawLambda, "the Methods page shows a '{} lambda' condition");
    pump(150);
    grab(&page, grabDir, "methods-page.png");

    std::printf("Done: %d checks, %d failure%s\n", gChecks, gFailures, (gFailures == 1) ? "" : "s");
    return (gFailures == 0) ? 0 : 1;
}
