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
 *  \file        lusan/model/sm/SMValidator.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM structural and reference validation engine.
 *
 ************************************************************************/

#include "lusan/model/common/DocRules.hpp"
#include "lusan/model/sm/SMValidator.hpp"

#include "lusan/common/DocReservedNames.hpp"

#include "lusan/model/sm/SMGuardValidation.hpp"
#include "lusan/model/sm/SMOperationValidation.hpp"

#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/data/sm/SMGuardTree.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/SMTransition.hpp"
#include "lusan/data/sm/SMCondition.hpp"
#include "lusan/data/sm/SMOperation.hpp"
#include "lusan/data/sm/SMMethodKind.hpp"
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/SMTimerData.hpp"
#include "lusan/data/common/AttributeDataSection.hpp"
#include "lusan/data/common/ConstantDataSection.hpp"
#include "lusan/data/common/IncludeEntry.hpp"
#include "lusan/data/sm/SMImportResolver.hpp"
#include "lusan/data/common/DataTypeDataSection.hpp"

#include "lusan/data/common/ConstantEntry.hpp"
#include "lusan/data/common/MethodParameter.hpp"
#include "lusan/data/common/ParamBase.hpp"
#include "lusan/data/common/DataTypeContainer.hpp"
#include "lusan/data/common/DataTypeCustom.hpp"
#include "lusan/data/common/DataTypeEnum.hpp"
#include "lusan/data/common/DataTypeStructure.hpp"
#include "lusan/data/common/FieldEntry.hpp"

#include "lusan/model/sm/SMTypeCompat.hpp"
#include "lusan/model/sm/SMGuardSymbols.hpp"
#include "lusan/model/common/DocRuleChecks.hpp"
#include "lusan/model/common/LiteralValidator.hpp"

#include <QCoreApplication>
#include <QHash>
#include <QSet>

namespace
{
    using eSeverity = SMIssue::eSeverity;
    using eValueSource = SMArgumentEntry::eValueSource;

    /**
     * \brief   The broad type family of an operand or mapping target, used to pick the right
     *          literal, comparison and assignment rules without re-inspecting the type name.
     **/
    enum class eTypeCat
    {
          Unknown       //!< Empty, unresolved, or an opaque/imported type: not judged.
        , Bool
        , Char
        , StringT
        , Numeric       //!< Any integer or floating-point primitive.
        , Enum
        , Structure
        , Container
    };

    //!< Translatable finding text.
    QString vtr(const char* text)
    {
        return QCoreApplication::translate("SMValidator", text);
    }

    /**
     * \brief   The stimulus context a value source is evaluated in, used to decide whether a
     *          `Param` reference is in scope. Entry/exit/do lists carry no stimulus; a
     *          transition carries the parameters of its trigger or event stimulus (a timer
     *          stimulus carries none).
     **/
    struct Scope
    {
        bool                                inTransition { false };                             //!< True inside a transition's ops/conditions.
        SMTransitionEntry::eStimulusKind    stimKind     { SMTransitionEntry::eStimulusKind::Timer };
        const MethodBase*                   stimParams   { nullptr };                           //!< The stimulus parameter owner (null for timer/entry/exit).
    };

    /**
     * \struct  GuardUses
     * \brief   The declarations a transition guard references, by name.
     **/
    struct GuardUses
    {
        QSet<QString> attributes;
        QSet<QString> constants;
        QSet<QString> conditions;
        QSet<QString> types;
    };

    /**
     * \brief   Collects every declaration a committed guard tree references. A guard binds by
     *          document id, so the name-keyed usage sets can only be filled through this walk.
     **/
    void collectGuardUses(const StateMachineData& data, const SMGuardNode* node, GuardUses& out)
    {
        if (node == nullptr)
            return;

        switch (node->getKind())
        {
        case SMGuardNode::eKind::Attr:
        {
            const QString name = SMGuardSymbols::attributeName(data, node->getSymbolId());
            if (name.isEmpty() == false) out.attributes.insert(name);
            break;
        }
        case SMGuardNode::eKind::Const:
        {
            const QString name = SMGuardSymbols::constantName(data, node->getSymbolId());
            if (name.isEmpty() == false) out.constants.insert(name);
            break;
        }
        case SMGuardNode::eKind::Call:
        {
            const MethodEntry* method = SMGuardSymbols::method(data, node->getSymbolId());
            if (method != nullptr) out.conditions.insert(method->getName());
            break;
        }
        case SMGuardNode::eKind::Lit:
        {
            // `PowerState::On` names its enumeration as plainly as a declaration does, and for a
            // type used nowhere else the guard literal is the only thing keeping it alive. An
            // imported type carries its namespace, so the type is more than the first segment.
            const QString typeName = SMGuardSymbols::scopedTypeName(data, node->getText().split(QStringLiteral("::")));
            if (typeName.isEmpty() == false) out.types.insert(typeName);
            break;
        }
        default:
            break;
        }

        for (const SMGuardNode* child : node->getChildren())
        {
            collectGuardUses(data, child, out);
        }
    }

    //!< Which kind a finding on one include row carries: the kind follows the row, so a `.fsml`
    //!< entry reports as Import and everything else as Include.
    eDocElementKind kindOfInclude(const IncludeEntry& entry)
    {
        return (includeKindOf(entry.getLocation(), QStringLiteral("fsml")) == eIncludeKind::Document
                ? eDocElementKind::Import : eDocElementKind::Include);
    }

    /**
     * \class   Ctx
     * \brief   One validation run: holds the document, the accumulated findings, and the
     *          registry lookups every rule shares.
     **/
    class Ctx
    {
    public:
        explicit Ctx(const StateMachineData& data)
            : mData  (data)
            , mIssues( )
            , mChecks(mIssues, data.getDataTypes())
        {
        }

        QList<SMIssue> run();

        //!< The findings on one operation list, or on the value of one parameter.
        QList<SMIssue> runOperations(const SMOperationList& ops, const SMTransitionEntry* transition);
        QList<SMIssue> runArgument(const SMArgumentEntry& arg, const QString& targetType, const SMTransitionEntry* transition);

    private:
        void add(uint32_t id, eDocElementKind kind, eSeverity sev, int rule, const QString& message, const QString& detail = QString());

        //!< Collects every machine level (root + painted nested) with its owner state ID.
        struct LevelInfo { const SMStateData* level; bool isRoot; uint32_t ownerId; };
        void collectLevels(const SMStateData& level, bool isRoot, uint32_t ownerId, QList<LevelInfo>& out) const;

        void checkIdentifier(uint32_t id, eDocElementKind kind, const QString& name, const QString& what);
        void checkDataType(uint32_t id, eDocElementKind kind, const QString& typeName);

        void checkDuplicateIds();
        void collectIds(const SMStateData& level, QHash<uint32_t, int>& counts) const;
        void checkDuplicateStateNames(const QList<LevelInfo>& levels);
        void checkRegistryNames();

        void validateLevel(const LevelInfo& info);
        void validateState(const SMStateEntry& state, const SMStateData& level, bool isRootLevel);
        void validatePseudoStart(const SMStateEntry& state, bool isRootLevel);
        void validateTransitionKind(const SMStateEntry& owner, const SMTransitionEntry& tr);
        //!< The pair of states of one level a cross level transition belongs between, as a clause to append.
        QString siblingHint(const SMStateEntry& source, const SMStateEntry& target) const;
        QString historyHint(const SMStateEntry& source, const SMStateEntry& marker, const SMStateEntry& from, const SMStateEntry& to) const;
        //!< The state directly in a composite that is, or holds, a state below it; nullptr when the state is not below it.
        const SMStateEntry* childOn(const SMStateEntry& owner, const SMStateEntry& state) const;
        //!< Where a composite's transition to a state inside it belongs, as a clause to append.
        QString insideHint(const SMStateEntry& source, const SMStateEntry& target, const SMStateEntry& below) const;
        //!< Where a transition to a composite that holds its source belongs, as a clause to append.
        QString aboveHint(const SMStateEntry& source, const SMStateEntry& target, const SMStateEntry& above) const;
        void validateTransition(const SMStateEntry& owner, const SMStateData& level, const SMTransitionEntry& tr);
        //!< What the stimulus of a transition brings into the scope of its operations and conditions.
        Scope scopeOf(const SMTransitionEntry& tr) const;
        void validateOperations(const SMOperationList& ops, const Scope& scope);
        void validateArguments(uint32_t ownerId, eDocElementKind kind, const MethodBase* target, const QList<SMArgumentEntry>& args, const Scope& scope);
        void validateArgument(uint32_t ownerId, eDocElementKind kind, const SMArgumentEntry& arg, const QString& targetType, const Scope& scope);
        void validateValueSource(uint32_t ownerId, eDocElementKind kind, eValueSource source, const QString& ref, const QString& expr, const Scope& scope, bool valuePosition);
        void validateConditions(const SMConditionList& conditions, const Scope& scope);
        void validateOperand(uint32_t ownerId, eValueSource kind, const QString& ref, const Scope& scope, bool isRhs);
        void validateParamScope(uint32_t ownerId, eDocElementKind kind, const QString& paramName, const Scope& scope);

        bool hasParam(const MethodBase* owner, const QString& name) const;

        // Type / literal rules (10.1 rules 13-17).
        const DataTypeCustom* customType(const QString& typeName) const;
        eTypeCat categorize(const QString& typeName) const;
        QString operandType(eValueSource kind, const QString& ref, const Scope& scope) const;
        void checkLiteral(uint32_t id, eDocElementKind kind, const QString& targetType, const QString& literal, int rule);
        void checkAssignment(uint32_t id, eDocElementKind kind, eValueSource src, const QString& ref, const QString& targetType, const Scope& scope, int mismatchRule);
        void checkComparisonTypes(const SMConditionEntry& leaf, const Scope& scope);

        // Warning rules (10.2 rules 1-11).
        void checkWarnings(const QList<LevelInfo>& levels);
        void checkGuards();
        void checkDescriptions();

        // Elements the format does not define.
        void checkUnknownElements();

        // A default value that is not in trailing position, on any declaration that takes parameters.
        void checkDefaultOrder(const MethodBase& owner, eDocElementKind kind, const QString& ownerName);

        // A condition whose name is already the name of a generated function.
        void checkConditionCallableName(const MethodEntry& method);

        // Import rules.
        void checkImports(const QList<LevelInfo>& levels);
        void checkHostedHandlerNames();
        void checkNameCollisions(const QList<LevelInfo>& levels);

    private:
        const StateMachineData& mData;
        QList<SMIssue>          mIssues;
        DocRuleChecks           mChecks;    //!< The rules every document kind shares.
    };

    void Ctx::add(uint32_t id, eDocElementKind kind, eSeverity sev, int rule, const QString& message, const QString& detail)
    {
        // A check that explains itself keeps its own words; the rest fall back to what the rule
        // means, so a finding always reaches the results panel with a reason attached.
        mChecks.add(id, kind, sev, rule, message
                   , detail.isEmpty() ? SMValidator::explainRule(mChecks.ruleId(rule, sev), sev) : detail);
    }

    bool Ctx::hasParam(const MethodBase* owner, const QString& name) const
    {
        return (owner != nullptr) && owner->hasElement(name);
    }

    void Ctx::collectLevels(const SMStateData& level, bool isRoot, uint32_t ownerId, QList<LevelInfo>& out) const
    {
        out.append(LevelInfo{ &level, isRoot, ownerId });
        for (SMStateEntry* state : level.getElements())
        {
            if ((state != nullptr) && state->hasNestedStates())
            {
                collectLevels(*state->getNestedStates(), false, state->getId(), out);
            }
        }
    }

    void Ctx::checkIdentifier(uint32_t id, eDocElementKind kind, const QString& name, const QString& what)
    {
        mChecks.checkIdentifier(id, kind, name, what);
    }

    void Ctx::checkDataType(uint32_t id, eDocElementKind kind, const QString& typeName)
    {
        // A declaration with no type is left alone here: a condition that returns nothing and an
        // untyped parameter are the concern of the checks that own those declarations.
        mChecks.checkDeclaredType(id, kind, typeName, QString(), false);
    }

    void Ctx::collectIds(const SMStateData& level, QHash<uint32_t, int>& counts) const
    {
        auto note = [&counts](uint32_t id) { if (id != 0) counts[id] += 1; };
        auto noteOps = [&](const SMOperationList& ops)
        {
            for (SMOperationBase* op : ops.getOperations())
            {
                if (op == nullptr)
                    continue;
                note(op->getId());
                if (SMActionCall* a = dynamic_cast<SMActionCall*>(op))
                    for (const SMArgumentEntry& arg : a->getArguments()) note(arg.getId());
                else if (SMEventSend* e = dynamic_cast<SMEventSend*>(op))
                    for (const SMArgumentEntry& arg : e->getArguments()) note(arg.getId());
            }
        };

        for (SMStateEntry* state : level.getElements())
        {
            if (state == nullptr)
                continue;
            note(state->getId());
            noteOps(state->getEntryList());
            noteOps(state->getExitList());
            for (SMTransitionEntry* tr : state->getTransitions().getElements())
            {
                if (tr == nullptr)
                    continue;
                note(tr->getId());
                noteOps(tr->getOperations());
                for (SMConditionEntry* leaf : tr->getConditions().collectLeaves())
                {
                    if (leaf == nullptr)
                        continue;
                    note(leaf->getId());
                    for (const SMArgumentEntry& arg : leaf->getArguments()) note(arg.getId());
                }
            }
            if (state->hasNestedStates())
            {
                collectIds(*state->getNestedStates(), counts);
            }
        }
    }

    void Ctx::checkDuplicateIds()
    {
        // A document that arrived with one ID on two elements was renumbered while it was read,
        // so the finding names what changed rather than what is still wrong.
        for (const StateMachineData::IdRepair& repair : mData.getRepairedIds())
        {
            add(repair.assigned, eDocElementKind::State, eSeverity::Error, DocRules::RULE_DUPLICATE_ID,
                vtr("Element ID %1 was duplicated and has been changed to %2").arg(repair.duplicated).arg(repair.assigned));
        }

        QHash<uint32_t, int> counts;
        collectIds(mData.getStates(), counts);
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m == nullptr) continue;
            counts[m->getId()] += 1;
            for (const MethodParameter& p : m->getElements()) counts[p.getId()] += 1;
        }
        for (SMEventEntry* e : mData.getEvents().getElements())
        {
            if (e == nullptr) continue;
            counts[e->getId()] += 1;
            for (const MethodParameter& p : e->getElements()) counts[p.getId()] += 1;
        }
        for (const SMTimerEntry& t : mData.getTimers().getElements())     counts[t.getId()] += 1;
        for (const AttributeEntry& a : mData.getAttributes().getElements()) counts[a.getId()] += 1;
        for (const ConstantEntry& c : mData.getConstants().getElements())  counts[c.getId()] += 1;
        for (const IncludeEntry& i : mData.getIncludes().getElements())    counts[i.getId()] += 1;
        for (DataTypeCustom* d : mData.getDataTypes().getCustomDataTypes())
            if (d != nullptr) counts[d->getId()] += 1;

        for (auto it = counts.constBegin(); it != counts.constEnd(); ++it)
        {
            if (it.value() > 1)
            {
                add(it.key(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_DUPLICATE_ID,
                    vtr("Duplicate element ID %1 (used %2 times)").arg(it.key()).arg(it.value()));
            }
        }
    }

    void Ctx::checkDuplicateStateNames(const QList<LevelInfo>& levels)
    {
        QHash<QString, int> seen;
        for (const LevelInfo& info : levels)
        {
            for (SMStateEntry* state : info.level->getElements())
            {
                if (state == nullptr)
                    continue;
                const QString& name = state->getName();
                if (name.isEmpty())
                    continue;
                if (++seen[name] > 1)
                {
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_STATE_NAME,
                        vtr("Duplicate state name '%1'").arg(name));
                }
            }
        }
    }

    void Ctx::checkRegistryNames()
    {
        // Names must be unique inside each registry, and triggers, events and timers share one
        // stimulus name space, so a name may belong to only one of them.

        // Methods are unique per kind, not per name: a trigger, an action and a condition may all
        // be called `on`. Keying the name by its kind expresses that.
        DocNameSet methods(mChecks, eDocElementKind::Method);
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m != nullptr)
            {
                methods.claimKeyed(m->getId(), m->getType() + QLatin1Char(' ') + m->getName()
                                  , vtr("%1 '%2'").arg(m->kind().label, m->getName()));
            }
        }

        DocNameSet events(mChecks, eDocElementKind::Event);
        for (SMEventEntry* e : mData.getEvents().getElements())
        {
            if (e != nullptr)
            {
                events.claim(e->getId(), e->getName(), vtr("Event '%1'").arg(e->getName()));
                mChecks.noteDeprecatedElement(*e, eDocElementKind::Event, vtr("Event '%1'").arg(e->getName()));
                for (const MethodParameter& p : e->getElements())
                {
                    mChecks.noteDeprecatedElement(p, eDocElementKind::Event
                                                 , vtr("Parameter '%1' of event '%2'").arg(p.getName(), e->getName()));
                }
            }
        }

        DocNameSet timers(mChecks, eDocElementKind::Timer);
        for (const SMTimerEntry& t : mData.getTimers().getElements())
        {
            timers.claim(t.getId(), t.getName(), vtr("Timer '%1'").arg(t.getName()));
            mChecks.noteDeprecatedElement(t, eDocElementKind::Timer, vtr("Timer '%1'").arg(t.getName()));
        }

        DocNameSet attributes(mChecks, eDocElementKind::Attribute);
        for (const AttributeEntry& a : mData.getAttributes().getElements())
        {
            attributes.claim(a.getId(), a.getName(), vtr("Attribute '%1'").arg(a.getName()));
            mChecks.noteDeprecatedElement(a, eDocElementKind::Attribute, vtr("Attribute '%1'").arg(a.getName()));
        }

        DocNameSet constants(mChecks, eDocElementKind::Constant);
        for (const ConstantEntry& c : mData.getConstants().getElements())
        {
            constants.claim(c.getId(), c.getName(), vtr("Constant '%1'").arg(c.getName()));
            mChecks.noteDeprecatedElement(c, eDocElementKind::Constant, vtr("Constant '%1'").arg(c.getName()));
        }

        // The include registry is keyed by location, so getName() is the path -- the alias is the
        // registry name here, and collecting getName() would quietly check the wrong thing.
        DocNameSet imports(mChecks, eDocElementKind::Import);
        for (const IncludeEntry* i : mData.machineImports())
            imports.claim(i->getId(), i->getAlias(), vtr("Import '%1'").arg(i->getAlias()));

        for (const IncludeEntry& i : mData.getIncludes().getElements())
        {
            mChecks.noteDeprecatedElement(i, kindOfInclude(i), vtr("Include '%1'").arg(i.getLocation()));
        }

        // A file listed twice is redundant rather than wrong. The UI cannot create one, so this
        // only fires on a hand-edited or merged file. An include is keyed by its location, so the
        // duplicate rule reads the path here.
        QSet<QString> seenLocations;
        for (const IncludeEntry& i : mData.getIncludes().getElements())
        {
            if (i.getLocation().isEmpty())
                continue;
            if (seenLocations.contains(i.getLocation()))
            {
                mChecks.add(i.getId(), kindOfInclude(i), eSeverity::Warning, DocRules::RULE_DUPLICATE_NAME
                           , vtr("'%1' is included more than once").arg(i.getLocation())
                           , DocRuleChecks::explainShape(DocRuleChecks::eShape::DuplicateName));
            }

            seenLocations.insert(i.getLocation());
        }

        DocNameSet dataTypes(mChecks, eDocElementKind::DataType);
        for (DataTypeCustom* d : mData.getDataTypes().getCustomDataTypes())
        {
            if (d == nullptr)
                continue;

            dataTypes.claim(d->getId(), d->getName(), vtr("Data type '%1'").arg(d->getName()));
            if (d->getCategory() == DataTypeBase::eCategory::Container)
                mChecks.checkContainerKey(d->getId(), eDocElementKind::DataType, *static_cast<DataTypeContainer*>(d));
        }

        // The shared stimulus name space: a name used by more than one of trigger/event/timer
        // is reported on each element after the first owner.
        QHash<QString, eDocElementKind> firstOwner;
        auto stimulus = [&](const QString& name, uint32_t id, eDocElementKind kind)
        {
            if (name.isEmpty())
                return;
            auto it = firstOwner.find(name);
            if (it == firstOwner.end())
                firstOwner.insert(name, kind);
            else if (it.value() != kind)
                add(id, kind, eSeverity::Error, DocRules::RULE_DUPLICATE_NAME, vtr("Stimulus name '%1' collides across trigger/event/timer").arg(name));
        };
        for (MethodEntry* m : mData.getMethods().getElements())
            if ((m != nullptr) && NESMMethod::isTrigger(m)) stimulus(m->getName(), m->getId(), eDocElementKind::Method);
        for (SMEventEntry* e : mData.getEvents().getElements())
            if (e != nullptr) stimulus(e->getName(), e->getId(), eDocElementKind::Event);
        for (const SMTimerEntry& t : mData.getTimers().getElements())
            stimulus(t.getName(), t.getId(), eDocElementKind::Timer);

        // Parameter names must be unique within a single parameter list.
        auto dupParams = [this](const MethodBase* owner, eDocElementKind kind)
        {
            if (owner == nullptr) return;
            DocNameSet params(mChecks, kind);
            for (const MethodParameter& p : owner->getElements())
            {
                params.claim(p.getId(), p.getName(), vtr("Parameter '%1' of '%2'").arg(p.getName(), owner->getName()));
            }
        };
        for (MethodEntry* m : mData.getMethods().getElements()) dupParams(m, eDocElementKind::Method);
        for (SMEventEntry* e : mData.getEvents().getElements())   dupParams(e, eDocElementKind::Event);
    }

    void Ctx::validateLevel(const LevelInfo& info)
    {
        int startCount = 0;
        int historyCount = 0;
        SMStateEntry* firstStart = nullptr;
        for (SMStateEntry* state : info.level->getElements())
        {
            if ((state != nullptr) && (state->getKind() == SMStateEntry::eStateKind::Start))
            {
                ++startCount;
                if (firstStart == nullptr)
                    firstStart = state;
                else
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_START_STATE,
                        vtr("More than one Start state on this machine level"));
            }
            else if ((state != nullptr) && (state->getKind() == SMStateEntry::eStateKind::History))
            {
                ++historyCount;
                if (historyCount > 1)
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_HISTORY_DUPLICATE,
                        vtr("More than one History state on this machine level"));
                if (info.isRoot)
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_HISTORY_ROOT,
                        vtr("A History state is not allowed at the root level"));
            }
        }

        if (startCount == 0)
        {
            if (info.isRoot)
                add(0, eDocElementKind::State, eSeverity::Error, DocRules::RULE_START_STATE, vtr("The machine has no Start state"));
            else
                add(info.ownerId, eDocElementKind::State, eSeverity::Error, DocRules::RULE_NESTED_START,
                    vtr("Submachine level has no Start state"));
        }

        for (SMStateEntry* state : info.level->getElements())
        {
            if (state != nullptr)
                validateState(*state, *info.level, info.isRoot);
        }
    }

    void Ctx::validateState(const SMStateEntry& state, const SMStateData& level, bool isRootLevel)
    {
        const uint32_t id = state.getId();
        checkIdentifier(id, eDocElementKind::State, state.getName(), vtr("The state"));

        const bool composite = state.isComposite();
        const bool hasSubstates = composite;

        // A Final state is terminal; a Start state cannot itself be a composite.
        if (state.getKind() == SMStateEntry::eStateKind::Final)
        {
            if (state.getTransitions().hasElements())
                add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_FINAL_STATE, vtr("A Final state cannot have outgoing transitions"));
            if (hasSubstates)
                add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_FINAL_STATE, vtr("A Final state cannot have substates"));
        }
        else if (state.isPseudoStart())
        {
            if (hasSubstates)
                add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_START_SUBSTATES, vtr("A Start state cannot own substates"));

            validatePseudoStart(state, isRootLevel);
        }
        else if (state.isHistoryMarker())
        {
            if (state.hasOperations() || state.getTransitions().hasElements() || state.hasNestedStates())
                add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_HISTORY_SHAPE,
                    vtr("A History state cannot have operations, transitions or a nested StateList"));
        }

        // A painted submachine and an imported one are mutually exclusive, neither belongs on
        // a Start or Final state, and history/completion hooks need a composite to act on.
        if (state.hasNestedStates() && state.isImportedSubmachine())
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_STATE_SHAPE, vtr("A state cannot have both a Submachine and a painted StateList"));
        if (state.isImportedSubmachine() && (state.getKind() != SMStateEntry::eStateKind::Normal))
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_STATE_SHAPE, vtr("A Submachine is not allowed on a Start or Final state"));
        if ((state.getHistory() != SMStateEntry::eHistory::None) && (composite == false))
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_STATE_SHAPE, vtr("History is only allowed on a composite state"));
        if ((state.getHistory() != SMStateEntry::eHistory::None) && composite && (state.getNestedStates() != nullptr))
        {
            for (SMStateEntry* child : state.getNestedStates()->getElements())
            {
                if ((child != nullptr) && (child->getKind() == SMStateEntry::eStateKind::History))
                {
                    add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_HISTORY_CONFLICT,
                        vtr("A state cannot carry both its own History attribute and a Kind=\"History\" child"));
                    break;
                }
            }
        }
        if ((state.getOnFinal().isEmpty() == false) && (composite == false))
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_STATE_SHAPE, vtr("OnFinal is only allowed on a composite state"));

        // A submachine alias must name a declared import; the completion hook must name an event.
        if (state.isImportedSubmachine() && (mData.findImportByAlias(state.getSubmachine()) == nullptr))
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Submachine import '%1' is not declared").arg(state.getSubmachine()));
        if ((state.getOnFinal().isEmpty() == false) && (mData.getEvents().findEvent(state.getOnFinal()) == nullptr))
        {
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("OnFinal event '%1' is not declared").arg(state.getOnFinal()));
        }
        else if (state.getOnFinal().isEmpty() == false)
        {
            // A completion hook is a bare attribute
            const SMEventEntry* onFinal = mData.getEvents().findEvent(state.getOnFinal());
            for (const MethodParameter& param : onFinal->getElements())
            {
                if (param.hasDefault() == false)
                {
                    add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_ARGUMENT_MAPPING
                        , vtr("OnFinal event '%1' has parameter '%2' with no default, and a completion hook cannot map one")
                            .arg(state.getOnFinal(), param.getName()));
                }
            }
        }

        // Entry and exit operations carry no stimulus scope.
        const Scope entryScope;
        validateOperations(state.getEntryList(), entryScope);
        validateOperations(state.getExitList(), entryScope);

        for (SMTransitionEntry* tr : state.getTransitions().getElements())
        {
            if (tr != nullptr)
                validateTransition(state, level, *tr);
        }
    }

    void Ctx::validatePseudoStart(const SMStateEntry& state, bool isRootLevel)
    {
        // Kind="Start" is a pseudo-state, not a state. It never becomes an entry
        const uint32_t id   = state.getId();
        const QString& name = state.getName();

        if (state.getEntryList().isEmpty() == false)
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_PSEUDO_START
               , vtr("Start state '%1' has entry operations; a Start is a marker and performs nothing").arg(name));
        if (state.getExitList().isEmpty() == false)
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_PSEUDO_START
               , vtr("Start state '%1' has exit operations; a Start is a marker and performs nothing").arg(name));

        // The outgoing transitions are the level's initial transitions
        int outgoing = 0;
        int unguarded = 0;
        for (const SMTransitionEntry* tr : state.getTransitions().getElements())
        {
            if (tr == nullptr)
                continue;

            if (tr->hasTarget() == false)
                continue;

            ++outgoing;
            if (tr->hasCondition() == false)
                ++unguarded;

            if (isRootLevel && tr->hasCondition())
            {
                add(tr->getId(), eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_PSEUDO_START
                   , vtr("The root Start state '%1' has a conditional initial transition; there is no parent state to remain in, so the condition has no meaning")
                        .arg(name));
            }
        }

        if (outgoing == 0)
        {
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_PSEUDO_START
               , vtr("Start state '%1' has no outgoing transition, so the level never initialises").arg(name));
        }
        else if (isRootLevel)
        {
            if (outgoing > 1)
            {
                add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_PSEUDO_START
                   , vtr("The root Start state '%1' must have exactly one initial transition, not %2").arg(name).arg(outgoing));
            }
        }
        else if ((outgoing > 1) && (unguarded > 0))
        {
            // Document order is priority order
            add(id, eDocElementKind::State, eSeverity::Error, DocRules::RULE_PSEUDO_START
               , vtr("Start state '%1' has %2 initial transitions, of which %3 carry no condition; with more than one every transition must carry one")
                    .arg(name).arg(outgoing).arg(unguarded));
        }
    }

    void Ctx::validateTransitionKind(const SMStateEntry& owner, const SMTransitionEntry& tr)
    {
        // `Kind` says what the transition is, `To` and `Stimulus` are then required or
        // forbidden rather than being the thing the meaning is read off.
        const uint32_t id    = tr.getId();
        const QString& where = owner.getName();
        const bool startOwned = owner.isPseudoStart();

        switch (tr.getKind())
        {
        case SMTransitionEntry::eTransitionKind::External:
            if (startOwned)
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("Start state '%1' owns an External transition; a Start is left on entering the level, so everything it owns is an Initial transition").arg(where));
            }
            if (tr.hasTarget() == false)
            {
                // The whole reason `Kind` exists: this used to be byte-identical to an internal
                // transition, so a half-drawn edge silently meant "run the operations in place".
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("The transition on '%1' names no target state: it is an unfinished edge. Connect it, or make it Internal if it was meant to stay in the state").arg(where));
            }
            break;

        case SMTransitionEntry::eTransitionKind::Internal:
            if (startOwned)
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("Start state '%1' owns an Internal transition; a Start performs nothing and everything it owns is an Initial transition").arg(where));
            }
            if (tr.hasTarget())
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("The Internal transition on '%1' names a target state; an internal transition runs its operations without leaving the state").arg(where));
            }
            break;

        case SMTransitionEntry::eTransitionKind::Initial:
            if (startOwned == false)
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("State '%1' owns an Initial transition, but only a Start state has one: an initial transition is taken on entering the level, and nothing enters a real state that way").arg(where));
            }
            if (tr.hasTarget() == false)
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("The initial transition of '%1' names no target state, so the level never initialises").arg(where));
            }
            if (tr.getStimulus().isEmpty() == false)
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
                   , vtr("The initial transition of '%1' names a stimulus ('%2'); it is taken on entering the level, so nothing fires it").arg(where, tr.getStimulus()));
            }
            break;
        }

        // Required for the two kinds that react to something
        if ((tr.isInitial() == false) && tr.getStimulus().isEmpty())
        {
            add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND
               , vtr("The transition on '%1' names no stimulus; only an initial transition may leave it out").arg(where));
        }
    }

    QString Ctx::siblingHint(const SMStateEntry& source, const SMStateEntry& target) const
    {
        const SMStateData& root = mData.getStates();
        for (const SMStateEntry* from = &source; from != nullptr; from = root.findOwnerOfRecursive(from->getId()))
        {
            const SMStateEntry* fromOwner = root.findOwnerOfRecursive(from->getId());
            for (const SMStateEntry* to = &target; to != nullptr; to = root.findOwnerOfRecursive(to->getId()))
            {
                if ((from == to) || (root.findOwnerOfRecursive(to->getId()) != fromOwner))
                    continue;

                if (target.isHistoryMarker())
                    return historyHint(source, target, *from, *to);

                QString hint;
                if (from != &source)
                {
                    hint += vtr("; draw it from '%1', which holds '%2' on the level of '%3'").arg(from->getName(), source.getName(), to->getName());
                }

                if (to != &target)
                {
                    hint += (from != &source ? QStringLiteral(", ") : QStringLiteral("; "));
                    hint += vtr("target '%1', which holds '%2' and enters at its start state; to land on '%2', send an event from this transition that the start state of '%1' takes towards '%2'").arg(to->getName(), target.getName());
                }

                return hint;
            }
        }

        if (const SMStateEntry* below = childOn(source, target))
            return insideHint(source, target, *below);

        if (const SMStateEntry* above = childOn(target, source))
            return aboveHint(source, target, *above);

        return QString();
    }

    const SMStateEntry* Ctx::childOn(const SMStateEntry& owner, const SMStateEntry& state) const
    {
        const SMStateData& root = mData.getStates();
        for (const SMStateEntry* level = &state; level != nullptr; level = root.findOwnerOfRecursive(level->getId()))
        {
            if (root.findOwnerOfRecursive(level->getId()) == &owner)
                return level;
        }

        return nullptr;
    }

    QString Ctx::insideHint(const SMStateEntry& source, const SMStateEntry& target, const SMStateEntry& below) const
    {
        QString hint = vtr("; '%1' is inside '%2', whose own transitions reach only its own level: draw this one from the state inside '%2' that is current when it fires, beside '%3'")
            .arg(target.getName(), source.getName(), below.getName());

        if (target.isHistoryMarker())
            return hint + historyHint(source, target, source, below);

        if (&below != &target)
        {
            hint += vtr(", and target '%1', which holds '%2' and enters at its start state; to land on '%2', send an event from that transition that the start state of '%1' takes towards '%2'")
                .arg(below.getName(), target.getName());
        }

        return hint;
    }

    QString Ctx::aboveHint(const SMStateEntry& source, const SMStateEntry& target, const SMStateEntry& above) const
    {
        QString hint = vtr("; '%1' is inside '%2', which is entered already: to go to another state inside '%2', target it")
            .arg(source.getName(), target.getName());
        if (&above != &source)
            hint += vtr(" from '%1', which holds '%2' on that level").arg(above.getName(), source.getName());

        return hint + vtr("; to leave '%1', give the transition to '%1' itself, towards a state beside it").arg(target.getName());
    }

    QString Ctx::historyHint(const SMStateEntry& source, const SMStateEntry& marker, const SMStateEntry& from, const SMStateEntry& to) const
    {
        const SMStateEntry* owner = mData.getStates().findOwnerOfRecursive(marker.getId());
        if (owner == nullptr)
            return QString();

        if (&to == &marker)
        {
            return vtr("; '%1' resumes '%2', which holds '%3': a History marker is reached only from a state beside '%2', so from inside it target the state to enter")
                .arg(marker.getName(), owner->getName(), source.getName());
        }

        QString hint;
        if (&from != &source)
        {
            hint += vtr("; draw it from '%1', which holds '%2' on the level of '%3'").arg(from.getName(), source.getName(), to.getName());
        }

        if (&to == owner)
            return hint;

        hint += vtr("; '%1' resumes only '%2', the state that holds it, and is reached only from a state beside '%2'. To resume '%3' where it left off, target ")
            .arg(marker.getName(), owner->getName(), to.getName());

        if (to.getHistory() != SMStateEntry::eHistory::None)
            return hint + vtr("'%1' itself, whose History attribute resumes it on every entry").arg(to.getName());

        const SMStateEntry* own = nullptr;
        const SMStateData* nested = to.getNestedStates();
        if (nested != nullptr)
        {
            for (const SMStateEntry* child : nested->getElements())
            {
                if (child->isHistoryMarker())
                {
                    own = child;
                    break;
                }
            }
        }

        if (own != nullptr)
            hint += vtr("'%1', the History marker '%2' holds").arg(own->getName(), to.getName());
        else
            hint += vtr("a History marker placed directly in '%1' (Deep restores every state below it, Shallow only the state directly in it)").arg(to.getName());

        return hint + vtr("; to resume only '%1', target '%2' and send an event from this transition that the start state of '%2' takes towards '%3': '%2' starts again at its start state")
            .arg(owner->getName(), to.getName(), marker.getName());
    }

    void Ctx::validateTransition(const SMStateEntry& owner, const SMStateData& level, const SMTransitionEntry& tr)
    {
        const uint32_t id = tr.getId();

        validateTransitionKind(owner, tr);

        // A named target must resolve to a state, and that state must be a sibling of the owner.
        if (tr.hasTarget())
        {
            const uint32_t targetId = tr.getToId();
            const SMStateEntry* sibling = level.findStateById(targetId);
            if (sibling == nullptr)
            {
                const SMStateEntry* target = mData.findStateById(targetId);
                const SMStateEntry* historyComposite = (target != nullptr ? mData.getStates().findOwnerOfRecursive(targetId) : nullptr);
                if (target == nullptr)
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TRANSITION_KIND, vtr("Transition target does not resolve"));
                else if ((target->isHistoryMarker() == false) || (historyComposite == nullptr) || (level.findStateById(historyComposite->getId()) == nullptr))
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_TARGET_SIBLING
                       , vtr("Transition target '%1' is not a sibling state").arg(target->getName()) + siblingHint(owner, *target));
                // else: a History pseudo-state whose composite sits on this level is the one
                // legal exception to RULE_TARGET_SIBLING.
            }
            else if (sibling->isPseudoStart())
            {
                // a pseudo-state exists to be passed through
                if (targetId == owner.getId())
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_PSEUDO_START
                       , vtr("The initial transition of Start state '%1' targets the Start itself, so the level never initialises").arg(sibling->getName()));
                else
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_PSEUDO_START
                       , vtr("Transition targets the Start state '%1'; a Start is a marker the machine never occupies").arg(sibling->getName()));
            }
            else if (sibling->isHistoryMarker())
            {
                add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_HISTORY_SIBLING
                   , vtr("Transition targets History state '%1' from inside its own level; it is reached only from outside the composite it resumes").arg(sibling->getName()));
            }
        }

        // The stimulus must exist in the registry its kind selects; that registry also
        // supplies the parameter names a Param reference is later checked against.
        const Scope scope = scopeOf(tr);
        const QString& stim = tr.getStimulus();

        // An initial transition names no stimulus at all
        if ((tr.isInitial() == false) && (stim.isEmpty() == false))
        {
            switch (tr.getStimulusKind())
            {
            case SMTransitionEntry::eStimulusKind::Trigger:
                if (scope.stimParams == nullptr)
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Trigger '%1' is not declared").arg(stim));
                break;
            case SMTransitionEntry::eStimulusKind::Event:
                if (scope.stimParams == nullptr)
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Event '%1' is not declared").arg(stim));
                break;
            case SMTransitionEntry::eStimulusKind::Timer:
                if (mData.getTimers().findElement(stim) == nullptr)
                    add(id, eDocElementKind::Transition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Timer '%1' is not declared").arg(stim));
                break;
            }
        }

        validateOperations(tr.getOperations(), scope);
        validateConditions(tr.getConditions(), scope);
    }

    Scope Ctx::scopeOf(const SMTransitionEntry& tr) const
    {
        Scope scope;
        scope.inTransition = true;
        scope.stimKind = tr.getStimulusKind();
        const QString& stim = tr.getStimulus();
        if ((tr.isInitial() == false) && (stim.isEmpty() == false))
        {
            if (scope.stimKind == SMTransitionEntry::eStimulusKind::Trigger)
                scope.stimParams = mData.getMethods().findMethod(stim, NEMethod::SmTrigger);
            else if (scope.stimKind == SMTransitionEntry::eStimulusKind::Event)
                scope.stimParams = mData.getEvents().findEvent(stim);
        }

        return scope;
    }

    QList<SMIssue> Ctx::runOperations(const SMOperationList& ops, const SMTransitionEntry* transition)
    {
        validateOperations(ops, (transition != nullptr) ? scopeOf(*transition) : Scope());
        return mIssues;
    }

    QList<SMIssue> Ctx::runArgument(const SMArgumentEntry& arg, const QString& targetType, const SMTransitionEntry* transition)
    {
        validateArgument(0u, eDocElementKind::Operation, arg, targetType, (transition != nullptr) ? scopeOf(*transition) : Scope());
        return mIssues;
    }

    void Ctx::validateOperations(const SMOperationList& ops, const Scope& scope)
    {
        for (SMOperationBase* op : ops.getOperations())
        {
            if (op == nullptr)
                continue;

            const uint32_t id = op->getId();
            switch (op->getOperationType())
            {
            case SMOperationBase::eOperation::ActionCall:
            {
                SMActionCall* call = static_cast<SMActionCall*>(op);
                MethodEntry* action = mData.getMethods().findMethod(call->getAction(), NEMethod::SmAction);
                if (action == nullptr)
                    add(id, eDocElementKind::Operation, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Action '%1' is not declared").arg(call->getAction()));
                validateArguments(id, eDocElementKind::Operation, action, call->getArguments(), scope);
                break;
            }
            case SMOperationBase::eOperation::AttributeSet:
            {
                SMAttributeSet* set = static_cast<SMAttributeSet*>(op);
                const AttributeEntry* attr = mData.getAttributes().findElement(set->getAttribute());
                if (attr == nullptr)
                    add(id, eDocElementKind::Operation, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Attribute '%1' is not declared").arg(set->getAttribute()));
                validateValueSource(id, eDocElementKind::Operation, set->getSource(), set->getValue(), set->getExpression(), scope, true);

                // The assigned value must fit the attribute's declared type
                if (attr != nullptr)
                    checkAssignment(id, eDocElementKind::Operation, set->getSource(), set->getValue(), attr->getType(), scope, DocRules::RULE_ATTRIBUTE_TYPE);
                break;
            }
            case SMOperationBase::eOperation::TimerStart:
            {
                SMTimerStart* start = static_cast<SMTimerStart*>(op);
                if (mData.getTimers().findElement(start->getTimer()) == nullptr)
                    add(id, eDocElementKind::Operation, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Timer '%1' is not declared").arg(start->getTimer()));
                break;
            }
            case SMOperationBase::eOperation::TimerStop:
            {
                SMTimerStop* stop = static_cast<SMTimerStop*>(op);
                if (mData.getTimers().findElement(stop->getTimer()) == nullptr)
                    add(id, eDocElementKind::Operation, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Timer '%1' is not declared").arg(stop->getTimer()));
                break;
            }
            case SMOperationBase::eOperation::EventSend:
            {
                SMEventSend* send = static_cast<SMEventSend*>(op);
                SMEventEntry* event = mData.getEvents().findEvent(send->getEvent());
                if (event == nullptr)
                    add(id, eDocElementKind::Operation, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Event '%1' is not declared").arg(send->getEvent()));
                validateArguments(id, eDocElementKind::Operation, event, send->getArguments(), scope);
                break;
            }
            }
        }
    }

    void Ctx::validateArguments(uint32_t ownerId, eDocElementKind kind, const MethodBase* target, const QList<SMArgumentEntry>& args, const Scope& scope)
    {
        QHash<QString, QString> paramTypes;
        if (target != nullptr)
        {
            for (const MethodParameter& p : target->getElements())
            {
                paramTypes.insert(p.getName(), p.getType());
            }

            mIssues += SMOperationValidation::argumentIssues(*target, args, ownerId, kind, QString());
        }

        for (const SMArgumentEntry& arg : args)
        {
            validateArgument(ownerId, kind, arg, paramTypes.value(arg.getName()), scope);
        }
    }

    void Ctx::validateArgument(uint32_t ownerId, eDocElementKind kind, const SMArgumentEntry& arg, const QString& targetType, const Scope& scope)
    {
        validateValueSource(ownerId, kind, arg.getSource(), arg.getValue(), arg.getExpression(), scope, true);
        // An argument without a parameter has no type to judge against.
        checkAssignment(ownerId, kind, arg.getSource(), arg.getValue(), targetType, scope, DocRules::RULE_ARGUMENT_TYPE);
    }

    void Ctx::validateValueSource(uint32_t ownerId, eDocElementKind kind, eValueSource source, const QString& ref, const QString& expr, const Scope& scope, bool valuePosition)
    {
        switch (source)
        {
        case eValueSource::Value:
            break;      // A literal; parsing it against the target type is another validator's job.
        case eValueSource::Param:
            validateParamScope(ownerId, kind, ref, scope);
            break;
        case eValueSource::Attribute:
            if (mData.getAttributes().findElement(ref) == nullptr)
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Attribute '%1' is not declared").arg(ref));
            break;
        case eValueSource::Constant:
            if (mData.getConstants().findElement(ref) == nullptr)
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Constant '%1' is not declared").arg(ref));
            break;
        case eValueSource::Condition:
        {
            MethodEntry* c = mData.getMethods().findMethod(ref, NEMethod::SmCondition);
            if (c == nullptr)
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Condition '%1' is not declared").arg(ref));
            else if (valuePosition && c->hasElements())
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_PARAMETERIZED_COND, vtr("Parameterized condition '%1' can be used as a left operand only").arg(ref));
            break;
        }
        case eValueSource::Expression:
            if (expr.trimmed().isEmpty())
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_EMPTY, vtr("Expression source has an empty expression"));
            if (ref.isEmpty() == false)
                add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_KIND, vtr("Expression source must not also carry a Value"));
            break;
        case eValueSource::Lambda:
            break;      // A lambda is only valid as a condition left operand; degenerate as a value source.
        case eValueSource::Invalid:
            add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_KIND, vtr("This argument uses a value source that is no longer supported. Re-map it to a parameter, attribute, constant, or a typed value."));
            break;
        }
    }

    void Ctx::validateParamScope(uint32_t ownerId, eDocElementKind kind, const QString& paramName, const Scope& scope)
    {
        if (scope.inTransition == false)
        {
            add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_SCOPE, vtr("Param source '%1' is only valid on a transition").arg(paramName));
        }
        else if (scope.stimKind == SMTransitionEntry::eStimulusKind::Timer)
        {
            add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_SCOPE, vtr("Param source '%1' is not available on a timer transition").arg(paramName));
        }
        else if ((scope.stimParams != nullptr) && (hasParam(scope.stimParams, paramName) == false))
        {
            add(ownerId, kind, eSeverity::Error, DocRules::RULE_SOURCE_SCOPE, vtr("The stimulus declares no parameter '%1'").arg(paramName));
        }
    }

    void Ctx::validateConditions(const SMConditionList& conditions, const Scope& scope)
    {
        for (SMConditionEntry* leaf : conditions.collectLeaves())
        {
            if (leaf == nullptr)
                continue;

            const uint32_t id = leaf->getId();

            if (leaf->isExpressionRow())
            {
                // An expression row carries only its verbatim text, and that text must be present.
                if (leaf->getExpression().trimmed().isEmpty())
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_SOURCE_EMPTY, vtr("Expression row has an empty expression"));
                if (leaf->hasOperator() || (leaf->getRhs().isEmpty() == false) || (leaf->getLhs().isEmpty() == false))
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_SOURCE_KIND, vtr("An expression row must not carry LHS/Operator/RHS"));
                continue;
            }
            if (leaf->isLambdaRow())
            {
                if (leaf->getBody().trimmed().isEmpty())
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_SOURCE_EMPTY, vtr("Lambda row has an empty body"));
                continue;
            }

            // A comparison row keeps its operands in the LHS/RHS fields, never as verbatim text.
            if (leaf->getExpression().isEmpty() == false)
                add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_SOURCE_KIND, vtr("A comparison row must not carry an Expression"));

            // A parameterized condition call is allowed as the left operand (but not the right).
            validateOperand(id, leaf->getLhsKind(), leaf->getLhs(), scope, false);
            if (leaf->getLhsKind() == eValueSource::Condition)
            {
                MethodEntry* c = mData.getMethods().findMethod(leaf->getLhs(), NEMethod::SmCondition);
                if ((c != nullptr) && c->hasElements())
                    validateArguments(id, eDocElementKind::Condition, c, leaf->getArguments(), scope);
            }

            if (leaf->hasOperator())
                validateOperand(id, leaf->getRhsKind(), leaf->getRhs(), scope, true);

            checkComparisonTypes(*leaf, scope);
        }
    }

    void Ctx::validateOperand(uint32_t ownerId, eValueSource kind, const QString& ref, const Scope& scope, bool isRhs)
    {
        switch (kind)
        {
        case eValueSource::Value:
        case eValueSource::Expression:
        case eValueSource::Lambda:
            break;      // Literal or verbatim: not a name reference.

        case eValueSource::Param:
            validateParamScope(ownerId, eDocElementKind::Condition, ref, scope);
            break;

        case eValueSource::Attribute:
            if (mData.getAttributes().findElement(ref) == nullptr)
                add(ownerId, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Attribute '%1' is not declared").arg(ref));
            break;

        case eValueSource::Constant:
            if (mData.getConstants().findElement(ref) == nullptr)
                add(ownerId, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Constant '%1' is not declared").arg(ref));
            break;

        case eValueSource::Condition:
        {
            MethodEntry* c = mData.getMethods().findMethod(ref, NEMethod::SmCondition);
            if (c == nullptr)
                add(ownerId, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_UNRESOLVED_ELEMENT, vtr("Condition '%1' is not declared").arg(ref));
            else if (isRhs && c->hasElements())
                add(ownerId, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_PARAMETERIZED_COND
                   , vtr("Parameterized condition '%1' can be used as a left operand only").arg(ref));
        }
        break;

        case eValueSource::Invalid:
            add(ownerId, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_SOURCE_KIND, vtr("This argument uses a value source that is no longer supported. Re-map it to a parameter, attribute, constant, or a typed value."));
            break;
        }
    }

    const DataTypeCustom* Ctx::customType(const QString& typeName) const
    {
        return mData.getDataTypes().findCustomDataType(typeName);
    }

    eTypeCat Ctx::categorize(const QString& typeName) const
    {
        if (typeName.isEmpty())
            return eTypeCat::Unknown;
        if (typeName == "bool")     return eTypeCat::Bool;
        if (typeName == "char")     return eTypeCat::Char;
        if (typeName == "String")   return eTypeCat::StringT;
        if (SMTypeCompat::isPrimitive(typeName))
            return eTypeCat::Numeric;   // every remaining primitive is an integer or float.

        const DataTypeCustom* custom = customType(typeName);
        if (custom == nullptr)
            return eTypeCat::Unknown;   // an unresolved name
        if (custom->isEnumeration())    return eTypeCat::Enum;
        if (custom->isStructure())      return eTypeCat::Structure;
        if (custom->isContainer())      return eTypeCat::Container;
        return eTypeCat::Unknown;       // imported / opaque: the user owns its correctness.
    }

    QString Ctx::operandType(eValueSource kind, const QString& ref, const Scope& scope) const
    {
        // The declared type of a non-literal source; a literal or verbatim operand has no
        // type of its own (it is judged against the position it fills).
        switch (kind)
        {
        case eValueSource::Param:
            if (scope.stimParams != nullptr)
            {
                for (const MethodParameter& p : scope.stimParams->getElements())
                {
                    if (p.getName() == ref)
                        return p.getType();
                }
            }
            return QString();
        
        case eValueSource::Attribute:
        {
            const AttributeEntry* a = mData.getAttributes().findElement(ref);
            return (a != nullptr) ? a->getType() : QString();
        }
        
        case eValueSource::Constant:
        {
            const ConstantEntry* c = mData.getConstants().findElement(ref);
            return (c != nullptr) ? c->getType() : QString();
        }
        
        case eValueSource::Condition:
        {
            MethodEntry* m = mData.getMethods().findMethod(ref, NEMethod::SmCondition);
            return (m != nullptr) ? m->getReturn() : QString();
        }

        default:
            return QString();
        }
    }

    void Ctx::checkLiteral(uint32_t id, eDocElementKind kind, const QString& targetType, const QString& literal, int rule)
    {
        // An unresolved or imported type is not judged: the shared answer is silent on both, and
        // the rule number stays this engine's because the caller picks the position it fills.
        const QString reason = DocRuleChecks::literalReason(mData.getDataTypes(), targetType, literal);
        if (reason.isEmpty() == false)
        {
            add(id, kind, eSeverity::Error, rule, vtr("Invalid %1 literal '%2': %3").arg(targetType, literal, reason)
               , DocRuleChecks::explainShape(DocRuleChecks::eShape::BadLiteral));
        }
    }

    void Ctx::checkAssignment(uint32_t id, eDocElementKind kind, eValueSource src, const QString& ref, const QString& targetType, const Scope& scope, int mismatchRule)
    {
        if (targetType.isEmpty())
            return;                                     // no declared target: nothing to judge against.

        if (src == eValueSource::Value)
        {
            checkLiteral(id, kind, targetType, ref, DocRules::RULE_BAD_LITERAL);
            return;
        }
        if ((src == eValueSource::Expression) || (src == eValueSource::Lambda))
            return;                                     // verbatim: the user owns type correctness.

        const QString sourceType = operandType(src, ref, scope);
        if (sourceType.isEmpty())
            return;                                     // unresolved source

        // narrowing is legal C++ that the generator writes as `static_cast<Target>(...)`
        switch (SMTypeCompat::rank(sourceType, targetType))
        {
        case SMTypeCompat::eRank::Narrows:
            add(id, kind, eSeverity::Warning, mismatchRule
              , vtr("Narrowing '%1' to '%2': the value may be truncated").arg(sourceType, targetType)
              , vtr("A legal but lossy conversion. The generated code casts it explicitly, so this does not block generation -- check that the value cannot exceed the target's range."));
            break;

        case SMTypeCompat::eRank::Mismatch:
            add(id, kind, eSeverity::Error, mismatchRule
              , vtr("No conversion from '%1' to '%2'").arg(sourceType, targetType)
              , vtr("The two types are unrelated, so there is no cast the generated code could write. Change the source or the declared type."));
            break;

        default:
            break;      // Exact, Converts, Unknown: nothing to report.
        }
    }

    void Ctx::checkComparisonTypes(const SMConditionEntry& leaf, const Scope& scope)
    {
        const uint32_t id = leaf.getId();
        const QString lhsType = operandType(leaf.getLhsKind(), leaf.getLhs(), scope);

        // A boolean-test row (no operator): the single operand must be bool (rule 16).
        if (leaf.hasOperator() == false)
        {
            if (leaf.getLhsKind() == eValueSource::Value)
            {
                if ((leaf.getLhs().isEmpty() == false) && (LiteralValidator::validate("bool", leaf.getLhs()).isEmpty() == false))
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_BOOLEAN_OPERAND, vtr("A boolean-test operand must be a bool value"));
            }
            else
            {
                const eTypeCat cat = categorize(lhsType);
                if ((cat != eTypeCat::Unknown) && (cat != eTypeCat::Bool))
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_BOOLEAN_OPERAND, vtr("A boolean-test operand must be bool, not '%1'").arg(lhsType));
            }
            return;
        }

        const QString rhsType = operandType(leaf.getRhsKind(), leaf.getRhs(), scope);
        const SMConditionEntry::eOperator op = leaf.getOperator();
        const bool ordering = (op != SMConditionEntry::eOperator::Equal) && (op != SMConditionEntry::eOperator::NotEqual);
        const eTypeCat lc = categorize(lhsType);
        const eTypeCat rc = categorize(rhsType);

        // no structure/container operand, and no ordering on bool/String/enumeration.
        bool flagged14 = false;
        if ((lc == eTypeCat::Structure) || (lc == eTypeCat::Container) || (rc == eTypeCat::Structure) || (rc == eTypeCat::Container))
        {
            add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_COMPARE_OPERAND, vtr("A structure or container cannot be compared in a condition"));
            flagged14 = true;
        }
        else if (ordering && ((lc == eTypeCat::Bool) || (lc == eTypeCat::StringT) || (lc == eTypeCat::Enum)
                           || (rc == eTypeCat::Bool) || (rc == eTypeCat::StringT) || (rc == eTypeCat::Enum)))
        {
            add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_COMPARE_OPERAND
               , vtr("An ordering operator is not allowed on bool, String or enumeration operands"));
            flagged14 = true;
        }

        // literal operand must parse against the other operand's declared type.
        if ((leaf.getLhsKind() == eValueSource::Value) && (rhsType.isEmpty() == false))
            checkLiteral(id, eDocElementKind::Condition, rhsType, leaf.getLhs(), DocRules::RULE_BAD_LITERAL);
        if ((leaf.getRhsKind() == eValueSource::Value) && (lhsType.isEmpty() == false))
            checkLiteral(id, eDocElementKind::Condition, lhsType, leaf.getRhs(), DocRules::RULE_BAD_LITERAL);

        // both operand types known and no implicit widening path between them.
        if ((flagged14 == false) && (lhsType.isEmpty() == false) && (rhsType.isEmpty() == false))
        {
            const QString reason = SMTypeCompat::areComparable(lhsType, op, rhsType);
            if (reason.isEmpty() == false)
            {
                // bool against a number is a comparison C++ builds -- lossy, not illegal --
                // so it warns like every other narrowing conversion instead of refusing.
                if (SMTypeCompat::isBoolNumberComparison(lhsType, rhsType))
                    add(id, eDocElementKind::Condition, eSeverity::Warning, DocRules::RULE_ARGUMENT_TYPE
                       , vtr("Comparing '%1' with '%2' narrows: bool converts to 0 or 1 before the comparison").arg(lhsType, rhsType));
                else
                    add(id, eDocElementKind::Condition, eSeverity::Error, DocRules::RULE_ARGUMENT_TYPE, vtr("Type mismatch: %1").arg(reason));
            }
        }

        // a comparison of two design-time constants (literals or Constant sources).
        const bool lConst = (leaf.getLhsKind() == eValueSource::Value) || (leaf.getLhsKind() == eValueSource::Constant);
        const bool rConst = (leaf.getRhsKind() == eValueSource::Value) || (leaf.getRhsKind() == eValueSource::Constant);
        if (lConst && rConst)
            add(id, eDocElementKind::Condition, eSeverity::Warning, DocRules::RULE_CONSTANT_COMPARE, vtr("Both operands are constant at design time"));
    }

    QList<SMIssue> Ctx::run()
    {
        QList<LevelInfo> levels;
        collectLevels(mData.getStates(), true, 0, levels);

        for (const LevelInfo& info : levels)
            validateLevel(info);

        checkUnknownElements();
        checkDuplicateIds();
        checkDuplicateStateNames(levels);
        checkRegistryNames();

        // Registry entries: their names must be identifiers, and their declared types must resolve.
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m == nullptr) continue;
            // An action is generated behind 'action_', so a word C++ owns still compiles as one.
            // A trigger and a condition keep the document spelling and do not.
            if (NESMMethod::isAction(m))
                mChecks.checkIdentifierShape(m->getId(), eDocElementKind::Method, m->getName(), vtr("The %1").arg(m->kind().label.toLower()));
            else
                checkIdentifier(m->getId(), eDocElementKind::Method, m->getName(), vtr("The %1").arg(m->kind().label.toLower()));
            // An embedded condition owns its body and must supply one; every other method has none.
            const bool embedded = NESMMethod::isCondition(m) && (m->getImplement() == MethodEntry::eImplement::Embedded);
            if (embedded && m->getBody().trimmed().isEmpty())
                add(m->getId(), eDocElementKind::Method, eSeverity::Error, DocRules::RULE_CONDITION_BODY, vtr("Embedded condition '%1' has an empty body").arg(m->getName()));
            if ((embedded == false) && (m->getBody().trimmed().isEmpty() == false))
                add(m->getId(), eDocElementKind::Method, eSeverity::Error, DocRules::RULE_CONDITION_BODY, vtr("A body is only allowed on an Embedded condition"));
            // Return belongs to a condition method and is a declared type like any other.
            if (NESMMethod::isCondition(m))
            {
                checkDataType(m->getId(), eDocElementKind::Method, m->getReturn());
                checkConditionCallableName(*m);
            }
            for (const MethodParameter& p : m->getElements())
            {
                // The generated signature carries the parameter name as the document spells it.
                checkIdentifier(p.getId(), eDocElementKind::Method, p.getName()
                               , vtr("Parameter '%1' of %2 '%3'").arg(p.getName(), m->kind().label.toLower(), m->getName()));
                checkDataType(p.getId(), eDocElementKind::Method, p.getType());
            }

            checkDefaultOrder(*m, eDocElementKind::Method, m->getName());
        }
        for (SMEventEntry* e : mData.getEvents().getElements())
        {
            if (e == nullptr) continue;
            // An event is generated behind 'EVENT_', 'on_event_' and 'send_event_', so a word C++
            // owns still compiles as one.
            mChecks.checkIdentifierShape(e->getId(), eDocElementKind::Event, e->getName(), vtr("The event"));
            for (const MethodParameter& p : e->getElements())
            {
                checkIdentifier(p.getId(), eDocElementKind::Event, p.getName()
                               , vtr("Parameter '%1' of event '%2'").arg(p.getName(), e->getName()));
                checkDataType(p.getId(), eDocElementKind::Event, p.getType());
            }

            checkDefaultOrder(*e, eDocElementKind::Event, e->getName());
        }
        for (const SMTimerEntry& t : mData.getTimers().getElements())
            checkIdentifier(t.getId(), eDocElementKind::Timer, t.getName(), vtr("The timer"));
        DocAccessorSet accessors(mChecks, eDocElementKind::Attribute);
        for (const AttributeEntry& a : mData.getAttributes().getElements())
        {
            // The name itself only has to have the shape: what the generated class declares is
            // the converted name, and that is what the accessor set judges.
            mChecks.checkIdentifierShape(a.getId(), eDocElementKind::Attribute, a.getName(), vtr("The attribute"));
            accessors.claim(a.getId(), a.getName());
            checkDataType(a.getId(), eDocElementKind::Attribute, a.getType());
        }
        for (const ConstantEntry& c : mData.getConstants().getElements())
        {
            checkIdentifier(c.getId(), eDocElementKind::Constant, c.getName(), vtr("The constant"));
            checkDataType(c.getId(), eDocElementKind::Constant, c.getType());
        }
        for (const IncludeEntry* i : mData.machineImports())
        {
            if (i->getAlias().isEmpty())
                add(i->getId(), eDocElementKind::Import, eSeverity::Error, DocRules::RULE_STATE_SHAPE
                    , vtr("Imported machine '%1' has no alias, so no state can host it").arg(i->getLocation()));
            else
                checkIdentifier(i->getId(), eDocElementKind::Import, i->getAlias(), vtr("The import"));
        }
        if (mData.getOverview().getVersion().isValid() == false)
        {
            mChecks.add(mData.getOverview().getId(), eDocElementKind::Overview, eSeverity::Error
                       , DocRules::RULE_MISSING_VERSION, vtr("The state machine has no version")
                       , SMValidator::explainRule(DocRules::RULE_MISSING_VERSION, eSeverity::Error));
        }

        if (mData.getOverview().getIsDeprecated())
        {
            mChecks.noteDeprecated(mData.getOverview().getId(), eDocElementKind::Overview
                                  , vtr("The state machine"), eSeverity::Warning
                                  , mData.getOverview().getDeprecateHint());
        }

        checkIdentifier(mData.getOverview().getId(), eDocElementKind::Overview
                       , mData.getOverview().getName(), vtr("The state machine"));

        mChecks.noteFileNameMismatch(mData.getOverview().getId(), mData.getOverview().getName()
                                    , mData.getFilePath(), DocRules::RULE_FILE_NAME_MISMATCH);

        for (DataTypeCustom* d : mData.getDataTypes().getCustomDataTypes())
        {
            if (d == nullptr)
                continue;

            checkIdentifier(d->getId(), eDocElementKind::DataType, d->getName(), vtr("The data type"));
            if (d->isStructure())
            {
                for (const FieldEntry& f : static_cast<const DataTypeStructure*>(d)->getElements())
                {
                    const QString where = vtr("Field '%1' of structure '%2'").arg(f.getName(), d->getName());
                    checkIdentifier(d->getId(), eDocElementKind::DataType, f.getName(), where);
                    mChecks.noteDeprecatedElement(f, eDocElementKind::DataType, where);
                }
            }
            else if (d->isEnumeration())
            {
                for (const EnumEntry& e : static_cast<const DataTypeEnum*>(d)->getElements())
                {
                    const QString where = vtr("Value '%1' of enumeration '%2'").arg(e.getName(), d->getName());
                    checkIdentifier(d->getId(), eDocElementKind::DataType, e.getName(), where);
                    mChecks.noteDeprecatedElement(e, eDocElementKind::DataType, where);
                }
            }

            if (d->getIsDeprecated())
            {
                mChecks.noteDeprecated(d->getId(), eDocElementKind::DataType
                                      , vtr("Data type '%1'").arg(d->getName())
                                      , eSeverity::Info, d->getDeprecateHint());
            }

            // A composed type declares types of its own. Without this a structure field or a
            // container element could name a type nothing in the document defines, and the fault
            // only surfaced later, at whatever used the composed type.
            if (d->isStructure())
            {
                for (const FieldEntry& f : static_cast<const DataTypeStructure*>(d)->getElements())
                    checkDataType(f.getId(), eDocElementKind::DataType, f.getType());
            }
            else if (d->isEnumeration())
            {
                mChecks.checkEnumeratorValues(eDocElementKind::DataType, d->getName()
                                             , static_cast<const DataTypeEnum*>(d)->getElements());
            }
            else if (d->isContainer())
            {
                const DataTypeContainer* c = static_cast<const DataTypeContainer*>(d);
                checkDataType(c->getId(), eDocElementKind::DataType, c->getValue());
                checkDataType(c->getId(), eDocElementKind::DataType, c->getKey());
            }
        }

        checkImports(levels);
        checkHostedHandlerNames();
        checkNameCollisions(levels);
        checkWarnings(levels);
        checkGuards();
        checkDescriptions();

        return mIssues;
    }

    void Ctx::checkImports(const QList<LevelInfo>& levels)
    {
        // A data type document is included, not instantiated: it has no alias, hosts no state and
        // pins no version. All it has to do is lead to a file that reads as one.
        mChecks.checkImportedDocuments(eDocElementKind::Include, DocRules::RULE_BROKEN_IMPORT);

        QSet<QString> brokenAliases;
        for (const IncludeEntry* import : mData.machineImports())
        {
            const IncludeEntry& entry = *import;
            const uint32_t id = entry.getId();
            const QString  name = entry.getAlias();

            QStringList cycle;
            if (SMImportResolver::findCycle(mData, entry, cycle))
            {
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                    , vtr("Import '%1' closes a cycle: %2").arg(name, cycle.join(QStringLiteral(" imports "))));
                brokenAliases.insert(name);
                continue;
            }

            const SMImportResolver::Resolution resolution = SMImportResolver::resolve(mData, entry);
            switch (resolution.state)
            {
            case SMImportResolver::eState::NoLocation:
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                    , vtr("Import '%1' names no file").arg(name));
                brokenAliases.insert(name);
                continue;

            case SMImportResolver::eState::NotFound:
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                    , vtr("Import '%1' points at a file that does not exist: %2").arg(name, entry.getLocation())
                    , resolution.triedPaths.isEmpty()
                        ? QString()
                        : vtr("Looked for it at:") + QLatin1Char('\n') + resolution.triedPaths.join(QLatin1Char('\n')));
                brokenAliases.insert(name);
                continue;

            case SMImportResolver::eState::ParseFailed:
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                    , vtr("Import '%1' cannot be read as a state machine: %2").arg(name, entry.getLocation()));
                brokenAliases.insert(name);
                continue;

            case SMImportResolver::eState::Resolved:
                break;
            }

            // The cycle check terminates but does not bound the work
            QStringList deep;
            if (SMImportResolver::importDepth(resolution.absolutePath, SMImportResolver::MAX_IMPORT_DEPTH, deep)
                > SMImportResolver::MAX_IMPORT_DEPTH)
            {
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                    , vtr("Imported machine '%1' nests more than %2 levels of imports")
                        .arg(name).arg(SMImportResolver::MAX_IMPORT_DEPTH));
                brokenAliases.insert(name);
                continue;
            }

            const VersionNumber& pinned = entry.getVersion();
            const VersionNumber& actual = resolution.actualVersion;
            if (pinned.getMajor() != actual.getMajor())
            {
                add(id, eDocElementKind::Import, eSeverity::Error, DocRules::RULE_IMPORT_MAJOR
                    , vtr("Import '%1' is pinned to version %2 but the file is %3; use Update to accept it")
                        .arg(name, pinned.toString(), actual.toString()));
            }
            else if (pinned.getMinor() != actual.getMinor())
            {
                add(id, eDocElementKind::Import, eSeverity::Warning, DocRules::RULE_IMPORT_PATCH
                    , vtr("Import '%1' is pinned to version %2, the file is %3; updating is recommended")
                        .arg(name, pinned.toString(), actual.toString()));
            }
            else if (entry.consumeVersionPatchAutoFixed())
            {
                // A patch-only drift is fixed silently on load (see StateMachineModel::loadFromFile);
                // this is the one-time notice that it happened, not a finding to act on.
                add(id, eDocElementKind::Import, eSeverity::Info, DocRules::RULE_IMPORT_PATCH
                    , vtr("Import '%1' pin was updated to %2 to match the file's patch level")
                        .arg(name, pinned.toString()));
            }
            else if (pinned.getPatch() != actual.getPatch())
            {
                add(id, eDocElementKind::Import, eSeverity::Info, DocRules::RULE_IMPORT_PATCH
                    , vtr("Import '%1' is pinned to version %2, the file is %3")
                        .arg(name, pinned.toString(), actual.toString()));
            }
        }

        if (brokenAliases.isEmpty())
        {
            return;
        }

        for (const LevelInfo& info : levels)
        {
            for (const SMStateEntry* state : info.level->getElements())
            {
                if ((state != nullptr) && brokenAliases.contains(state->getSubmachine()))
                {
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_BROKEN_IMPORT
                        , vtr("State '%1' hosts submachine '%2', which is not available").arg(state->getName(), state->getSubmachine()));
                }
            }
        }
    }

    /**
     * \brief   One machine instantiated somewhere below this document: the chain of hosting
     *          states that reaches it, and the machine standing at the end of the chain.
     **/
    struct HostedMachine
    {
        uint32_t    rootId  { 0 };  //!< The state of THIS document the chain starts at.
        QStringList chain;          //!< Hosting state names, outermost first.
        QString     machine;        //!< The machine the chain instantiates.
    };

    //!< The action handler parameter the generator writes for a chain: the names joined by '_',
    //!< the first letter lowered.
    QString handlerParam(const QStringList& chain)
    {
        QString name = chain.join(QChar('_'));
        if (name.isEmpty() == false)
            name[0] = name[0].toLower();

        return name;
    }

    //!< Walks one document level and everything it hosts, appending a chain per hosted machine.
    void collectHosted(const StateMachineData& doc, const SMStateData& level, uint32_t rootId
                      , const QStringList& chain, int depth, QList<HostedMachine>& out)
    {
        for (const SMStateEntry* state : level.getElements())
        {
            if (state == nullptr)
                continue;

            if (state->hasNestedStates())
            {
                collectHosted(doc, *state->getNestedStates(), rootId, chain, depth, out);
                continue;
            }

            if (state->isImportedSubmachine() == false)
                continue;

            const IncludeEntry* entry = doc.findImportByAlias(state->getSubmachine());
            if (entry == nullptr)
                continue;

            const SMImportResolver::Resolution resolution = SMImportResolver::resolve(doc, *entry);
            if (resolution.isResolved() == false)
                continue;

            QStringList reached = chain;
            reached.append(state->getName());
            const uint32_t owner = (rootId != 0) ? rootId : state->getId();
            out.append(HostedMachine{ owner, reached, resolution.document->getOverview().getName() });

            // The depth bound is what terminates this: a cycle is reported elsewhere, and one
            // reported here as an endless walk would never be read.
            if (depth < SMImportResolver::MAX_IMPORT_DEPTH)
            {
                collectHosted(*resolution.document, resolution.document->getStates()
                             , owner, reached, depth + 1, out);
            }
        }
    }

    void Ctx::checkNameCollisions(const QList<LevelInfo>& levels)
    {
        // An attribute and a trigger of the same name both become members of the machine class and
        // collide there, whatever their parameter lists are. Always an error.
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if ((m == nullptr) || (NESMMethod::isTrigger(m) == false))
                continue;
            if (mData.getAttributes().findElement(m->getName()) != nullptr)
            {
                add(m->getId(), eDocElementKind::Method, eSeverity::Error, DocRules::RULE_ATTRIBUTE_STIMULUS
                  , vtr("Trigger '%1' has the same name as an attribute. An attribute and a trigger must have different names, because both become members of the machine class.").arg(m->getName()));
                continue;
            }

            // A trigger is spelled as written and an attribute by its converted accessors, so a
            // trigger can land on the getter or the setter of an attribute of another spelling.
            for (const AttributeEntry& a : mData.getAttributes().getElements())
            {
                const QString accessor = DocRuleChecks::toSnakeCase(a.getName());
                if ((m->getName() == accessor) || (m->getName() == QStringLiteral("set_") + accessor))
                {
                    add(m->getId(), eDocElementKind::Method, eSeverity::Error, DocRules::RULE_ATTRIBUTE_STIMULUS
                      , vtr("Trigger '%1' has the name of an accessor of attribute '%2'. Both become functions of the machine class, and a call reaches the trigger. Rename the trigger or the attribute.").arg(m->getName(), a.getName()));
                    break;
                }
            }
        }

        // Only a state that hosts an imported machine becomes a member: it holds the machine in
        // 'm' plus the state name. A plain state generates nothing, so its name is free.
        const bool isShared = (mData.getOverview().getThreading() == SMOverviewData::eThreading::Shared);
        const QList<const DocReservedNames::Row*> prefixes
            = DocReservedNames::stateMachine(DocReservedNames::eKind::NamePrefix, isShared);

        for (const LevelInfo& info : levels)
        {
            for (SMStateEntry* state : info.level->getElements())
            {
                if ((state == nullptr) || (state->isImportedSubmachine() == false))
                    continue;

                const QString& name = state->getName();
                const QString member = QStringLiteral("m") + name;

                if (const DocReservedNames::Row* row = DocReservedNames::fixedMember(member, isShared))
                {
                    add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_RESERVED_PREFIX
                      , vtr("Hosting state '%1' generates a member named '%2', which the machine class already uses for %3. Rename the state.")
                            .arg(name, member, QString(row->owner)));
                    continue;
                }

                for (const DocReservedNames::Row* row : prefixes)
                {
                    const QLatin1StringView word = DocReservedNames::reservedWord(*row);
                    if ((name.size() > word.size()) && name.startsWith(word))
                    {
                        add(state->getId(), eDocElementKind::State, eSeverity::Error, DocRules::RULE_RESERVED_PREFIX
                          , vtr("Hosting state '%1' generates a member named '%2', and the prefix '%3' is reserved for %4. Rename the state so that it does not begin with '%5'.")
                                .arg(name, member, QString(row->member), QString(row->owner), QString(word)));
                        break;
                    }
                }
            }
        }

        for (const SMTimerEntry& timer : mData.getTimers().getElements())
        {
            const QString member = QStringLiteral("mTimer") + timer.getName();
            if (const DocReservedNames::Row* row = DocReservedNames::fixedMember(member, isShared))
            {
                add(timer.getId(), eDocElementKind::Timer, eSeverity::Error, DocRules::RULE_RESERVED_PREFIX
                  , vtr("Timer '%1' generates a member named '%2', which the machine class already uses for %3. Rename the timer.")
                        .arg(timer.getName(), member, QString(row->owner)));
            }
        }

        // A trigger or condition whose parameter carries the method's own name: inside the body the
        // parameter hides the method and its attribute getter. An action is generated with a name
        // prefix, so the same parameter name is harmless there.
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if ((m == nullptr) || ((NESMMethod::isTrigger(m) == false) && (NESMMethod::isCondition(m) == false)))
                continue;
            for (const MethodParameter& p : m->getElements())
            {
                if (p.getName() == m->getName())
                {
                    add(p.getId(), eDocElementKind::Method, eSeverity::Warning, DocRules::RULE_PARAM_SHADOWS
                      , vtr("Parameter '%1' has the same name as its %2, and hides the method and its attribute getter inside the body. Rename the parameter.")
                            .arg(m->getName(), NESMMethod::isTrigger(m) ? QStringLiteral("trigger") : QStringLiteral("condition")));
                    break;
                }
            }
        }
    }

    void Ctx::checkHostedHandlerNames()
    {
        if (mData.machineImports().isEmpty())
            return;

        QList<HostedMachine> hosted;
        collectHosted(mData, mData.getStates(), 0, QStringList(), 1, hosted);

        QHash<QString, int> taken;
        for (int i = 0; i < hosted.size(); ++i)
        {
            const QString param = handlerParam(hosted.at(i).chain);
            const QHash<QString, int>::const_iterator found = taken.constFind(param);
            if (found == taken.constEnd())
            {
                taken.insert(param, i);
                continue;
            }

            const HostedMachine& first = hosted.at(found.value());
            const HostedMachine& clash = hosted.at(i);
            add(clash.rootId, eDocElementKind::State, eSeverity::Error, DocRules::RULE_HANDLER_NAME
              , vtr("Hosting states '%1' running '%2' and '%3' running '%4' both name the action handler '%5'")
                    .arg(first.chain.join(QStringLiteral(" -> ")), first.machine
                       , clash.chain.join(QStringLiteral(" -> ")), clash.machine)
                    .arg(param)
              , vtr("The generated constructor takes one action handler per machine below this one, named after the chain of hosting states. Two chains that join to the same name cannot both be declared, so rename one of the hosting states."));
        }
    }

    void Ctx::checkUnknownElements()
    {
        mChecks.noteUnknownElements(eDocElementKind::Overview, DocRules::RULE_UNKNOWN_ELEMENT
                                  , mData.getUnknownElements(), QStringLiteral("fsml"));
        mChecks.noteUnknownAttributes(eDocElementKind::Overview, DocRules::RULE_UNKNOWN_ATTRIBUTE
                                    , mData.getUnknownAttributes());
    }

    void Ctx::checkDefaultOrder(const MethodBase& owner, eDocElementKind kind, const QString& ownerName)
    {
        const int misplaced = owner.misplacedDefaultPosition();
        if (misplaced < 0)
        {
            return;
        }

        const MethodParameter& param = owner.getElements().at(misplaced);
        add(param.getId(), kind, eSeverity::Error, DocRules::RULE_DEFAULT_ORDER
          , vtr("Parameter '%1' of '%2' has a default value but is not among the last parameters")
                .arg(param.getName(), ownerName)
          , vtr("A default value stands in for an argument the caller leaves out, so every parameter after one that has a default must have a default too. "
                "Move the parameter to the end, or give the parameters after it defaults as well."));
    }

    void Ctx::checkConditionCallableName(const MethodEntry& method)
    {
        // A condition keeps its document name in the generated code, while an action is generated
        // under a prefix. A condition already spelled that way lands on the same identifier.
        const QList<const DocReservedNames::Row*> reserved
            = DocReservedNames::stateMachine(DocReservedNames::eKind::FunctionPrefix, false);

        const QString& name = method.getName();
        for (const DocReservedNames::Row* row : reserved)
        {
            if ((row->applies & DocReservedNames::AppliesCondition) == 0)
            {
                continue;
            }

            if ((name.size() > row->member.size()) && name.startsWith(row->member))
            {
                add(method.getId(), eDocElementKind::Method, eSeverity::Warning, DocRules::RULE_ACTION_PREFIX
                  , vtr("Condition '%1' is generated under that exact name, and '%2' is the prefix of %3")
                        .arg(name, QString(row->member), QString(row->owner))
                  , vtr("Two declarations can reach one C++ identifier this way, and the build then refuses whichever comes second. "
                        "Rename the condition unless nothing calls both."));
                break;
            }
        }
    }

    void Ctx::checkGuards()
    {
        for (const SMGuardValidation::Finding& finding : SMGuardValidation::validate(mData))
        {
            const eDocElementKind kind = eDocElementKind::Transition;
            // An unbound call parameter is the argument-mapping fault wherever it is found, so it
            // keeps that number here rather than being filed as a guard fault.
            const int rule = (finding.kind == SMGuardValidation::eKind::UnmappedArg)
                                ? DocRules::RULE_ARGUMENT_MAPPING
                                : DocRules::RULE_GUARD;
            // Through add(), so a non-error guard finding carries the same offset number the
            // generator uses instead of the bare rule id.
            add(finding.target.getId(), kind, finding.severity, rule
               , finding.message, SMGuardValidation::describe(finding.kind));
            mIssues.last().location = finding.location;
        }
    }

    void Ctx::checkDescriptions()
    {
        // A description is what the code generator turns into the element's comment
        const QString detail = vtr("The code generator writes the description as the comment of the generated element. Add one so the generated code explains itself.");
        auto note = [this, &detail](uint32_t id, eDocElementKind kind, const QString& message, const QString& description)
        {
            if (description.trimmed().isEmpty())
            {
                add(id, kind, eSeverity::Info, DocRules::RULE_MISSING_DESCRIPTION, message, detail);
            }
        };

        const SMOverviewData& overview = mData.getOverview();
        note(overview.getId(), eDocElementKind::Overview
            , vtr("Machine '%1' has no description").arg(overview.getName()), overview.getDescription());

        for (DataTypeCustom* d : mData.getDataTypes().getCustomDataTypes())
        {
            if (d == nullptr)
                continue;

            note(d->getId(), eDocElementKind::DataType, vtr("Data type '%1' has no description").arg(d->getName()), d->getDescription());
            if (d->isStructure())
            {
                for (const FieldEntry& f : static_cast<const DataTypeStructure*>(d)->getElements())
                    note(f.getId(), eDocElementKind::DataType
                        , vtr("Field '%1' of data type '%2' has no description").arg(f.getName(), d->getName()), f.getDescription());
            }
            else if (d->isEnumeration())
            {
                for (const EnumEntry& e : static_cast<const DataTypeEnum*>(d)->getElements())
                    note(e.getId(), eDocElementKind::DataType
                        , vtr("Field '%1' of data type '%2' has no description").arg(e.getName(), d->getName()), e.getDescription());
            }
        }

        for (const AttributeEntry& a : mData.getAttributes().getElements())
            note(a.getId(), eDocElementKind::Attribute, vtr("Attribute '%1' has no description").arg(a.getName()), a.getDescription());

        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m == nullptr)
                continue;

            note(m->getId(), eDocElementKind::Method, vtr("Method '%1' has no description").arg(m->getName()), m->getDescription());
            for (const MethodParameter& p : m->getElements())
                note(p.getId(), eDocElementKind::Method
                    , vtr("Parameter '%1' of method '%2' has no description").arg(p.getName(), m->getName()), p.getDescription());
        }

        for (SMEventEntry* e : mData.getEvents().getElements())
        {
            if (e != nullptr)
                note(e->getId(), eDocElementKind::Event, vtr("Event '%1' has no description").arg(e->getName()), e->getDescription());
        }

        for (const SMTimerEntry& t : mData.getTimers().getElements())
            note(t.getId(), eDocElementKind::Timer, vtr("Timer '%1' has no description").arg(t.getName()), t.getDescription());

        for (const ConstantEntry& c : mData.getConstants().getElements())
            note(c.getId(), eDocElementKind::Constant, vtr("Constant '%1' has no description").arg(c.getName()), c.getDescription());
    }

    void Ctx::checkWarnings(const QList<LevelInfo>& levels)
    {
        using eOp = SMOperationBase::eOperation;

        // Usage sets, filled by one document-wide walk; the unused-element warnings are decided against them.
        QSet<QString> triggersUsed, eventsReacted, eventsSent, timersReacted, timersStarted, timersStopped;
        QSet<QString> actionsUsed, conditionsUsed, attrsRead, attrsWritten, constsUsed, importsUsed, typesUsed;

        // The elements whose send/react status is resolved after the sets are complete.
        struct Use { uint32_t id; eDocElementKind kind; QString name; };
        QList<Use> reactedEvents, sentEvents, reactedTimers, startedTimers;

        auto noteType = [&typesUsed](const QString& t) { if (t.isEmpty() == false) typesUsed.insert(t); };
        auto noteSource = [&](eValueSource src, const QString& ref)
        {
            switch (src)
            {
            case eValueSource::Attribute:  attrsRead.insert(ref);      break;
            case eValueSource::Constant:   constsUsed.insert(ref);     break;
            case eValueSource::Condition:  conditionsUsed.insert(ref); break;
            default: break;
            }
        };
        auto noteOps = [&](const SMOperationList& ops)
        {
            for (SMOperationBase* op : ops.getOperations())
            {
                if (op == nullptr)
                    continue;
                switch (op->getOperationType())
                {
                case eOp::ActionCall:
                {
                    SMActionCall* a = static_cast<SMActionCall*>(op);
                    actionsUsed.insert(a->getAction());
                    for (const SMArgumentEntry& arg : a->getArguments()) noteSource(arg.getSource(), arg.getValue());
                    break;
                }
                case eOp::AttributeSet:
                {
                    SMAttributeSet* s = static_cast<SMAttributeSet*>(op);
                    attrsWritten.insert(s->getAttribute());
                    noteSource(s->getSource(), s->getValue());
                    break;
                }
                case eOp::TimerStart:
                {
                    SMTimerStart* t = static_cast<SMTimerStart*>(op);
                    timersStarted.insert(t->getTimer());
                    startedTimers.append({ op->getId(), eDocElementKind::Operation, t->getTimer() });
                    break;
                }
                case eOp::TimerStop:
                    timersStopped.insert(static_cast<SMTimerStop*>(op)->getTimer());
                    break;
                case eOp::EventSend:
                {
                    SMEventSend* e = static_cast<SMEventSend*>(op);
                    eventsSent.insert(e->getEvent());
                    sentEvents.append({ op->getId(), eDocElementKind::Operation, e->getEvent() });
                    for (const SMArgumentEntry& arg : e->getArguments()) noteSource(arg.getSource(), arg.getValue());
                    break;
                }
                }
            }
        };

        // Which state owns each level, so a substate can ask what its ancestors do. A composite is
        // left by its own transitions while a descendant is active, taking the substate with it.
        QHash<uint32_t, uint32_t> ownerOf;
        for (const LevelInfo& info : levels)
        {
            for (const SMStateEntry* st : info.level->getElements())
            {
                if (st != nullptr)
                    ownerOf.insert(st->getId(), info.ownerId);
            }
        }

        // A way out of the state: any transition that is not internal. An internal one reacts and
        // stays, so a state that owns nothing else is still a place the machine cannot leave.
        auto hasExit = [](const SMStateEntry& state)
        {
            for (const SMTransitionEntry* tr : state.getTransitions().getElements())
            {
                if ((tr != nullptr) && (tr->isInternal() == false))
                    return true;
            }

            return false;
        };

        auto ancestorExits = [&](uint32_t stateId)
        {
            for (uint32_t owner = ownerOf.value(stateId, 0); owner != 0; owner = ownerOf.value(owner, 0))
            {
                const SMStateEntry* ancestor = mData.findStateById(owner);
                if (ancestor == nullptr)
                    break;
                if (hasExit(*ancestor))
                    return true;
            }

            return false;
        };

        // Incoming sibling transition targets per level. The second set drops what the Start state
        // points at, because entering a level once is not a re-entry.
        QHash<const SMStateData*, QSet<uint32_t>> incoming;
        QHash<const SMStateData*, QSet<uint32_t>> reentered;
        for (const LevelInfo& info : levels)
        {
            QSet<uint32_t>& targets = incoming[info.level];
            QSet<uint32_t>& repeats = reentered[info.level];
            for (SMStateEntry* st : info.level->getElements())
            {
                if (st == nullptr)
                    continue;
                const bool fromStart = (st->getKind() == SMStateEntry::eStateKind::Start);
                for (SMTransitionEntry* tr : st->getTransitions().getElements())
                {
                    if ((tr == nullptr) || (tr->hasTarget() == false))
                        continue;
                    targets.insert(tr->getToId());
                    if (fromStart == false)
                        repeats.insert(tr->getToId());
                }
            }
        }

        for (const LevelInfo& info : levels)
        {
            const QSet<uint32_t>& targets = incoming[info.level];
            const QSet<uint32_t>& repeats = reentered[info.level];
            for (SMStateEntry* st : info.level->getElements())
            {
                if (st == nullptr)
                    continue;
                const uint32_t sid = st->getId();
                const bool composite = st->isComposite();

                if (st->getOnFinal().isEmpty() == false)
                {
                    eventsSent.insert(st->getOnFinal());            // OnFinal counts as sending its event.
                    sentEvents.append({ sid, eDocElementKind::State, st->getOnFinal() });
                }
                if (st->isImportedSubmachine())
                    importsUsed.insert(st->getSubmachine());

                noteOps(st->getEntryList());
                noteOps(st->getExitList());

                // Unreachable: nothing at this level targets it and no Start descends into it. A Start
                // is the level's own marker and a History marker is entered from outside, so both skip.
                if ((st->isPseudoStart() == false) && (st->isHistoryMarker() == false) && (targets.contains(sid) == false))
                {
                    const SMStateEntry* owner = (info.isRoot ? nullptr : mData.findStateById(info.ownerId));
                    const QString where = (owner != nullptr ? QLatin1Char('\'') + owner->getName() + QLatin1Char('\'')
                                                            : vtr("the root level"));
                    add(sid, eDocElementKind::State, eSeverity::Warning, DocRules::RULE_UNREACHABLE_STATE
                       , vtr("State '%1' on %2 is unreachable: no transition targets it and no Start enters it").arg(st->getName(), where));
                }

                // A substate is not trapped by having no transition of its own: an enclosing
                // composite that reacts to a stimulus carries every descendant out with it.
                if ((st->getKind() == SMStateEntry::eStateKind::Normal) && (composite == false)
                    && (hasExit(*st) == false) && (ancestorExits(sid) == false))
                {
                    add(sid, eDocElementKind::State, eSeverity::Warning, DocRules::RULE_DEAD_END_STATE
                       , vtr("State '%1' is a dead end (no outgoing transition)").arg(st->getName()));
                }

                if (composite && (st->getHistory() != SMStateEntry::eHistory::None) && (repeats.contains(sid) == false))
                    add(sid, eDocElementKind::State, eSeverity::Warning, DocRules::RULE_UNUSED_HISTORY, vtr("History on '%1' is never re-entered").arg(st->getName()));

                // The entry operations of a nested Final run as it is entered, with the machine
                // still inside the composite. OnFinal only queues its event, so the composite is
                // left later. A Final at the root level has no composite to wait for.
                if ((st->getKind() == SMStateEntry::eStateKind::Final) && (info.isRoot == false)
                    && (st->getEntryList().isEmpty() == false))
                {
                    const SMStateEntry* holder = mData.findStateById(info.ownerId);
                    if ((holder != nullptr) && (holder->getOnFinal().isEmpty() == false))
                    {
                        add(sid, eDocElementKind::State, eSeverity::Warning, DocRules::RULE_FINAL_ENTRY_ORDER
                           , vtr("Entry operations on '%1' run while the machine is still inside the composite; move them to the transition '%2' takes on '%3'")
                                .arg(st->getName(), holder->getName(), holder->getOnFinal()));
                    }
                }

                QSet<QString> unconditionalStimuli;
                for (SMTransitionEntry* tr : st->getTransitions().getElements())
                {
                    if (tr == nullptr)
                        continue;
                    const uint32_t tid = tr->getId();
                    const QString& stim = tr->getStimulus();
                    // An initial transition reacts to nothing, so it uses nothing in the stimulus
                    // registries. Counting its empty name would make a trigger named "" look used.
                    if (tr->isInitial() == false)
                    {
                        switch (tr->getStimulusKind())
                        {
                        case SMTransitionEntry::eStimulusKind::Trigger:
                            triggersUsed.insert(stim);
                            break;
                        case SMTransitionEntry::eStimulusKind::Event:
                            eventsReacted.insert(stim);
                            reactedEvents.append({ tid, eDocElementKind::Transition, stim });
                            break;
                        case SMTransitionEntry::eStimulusKind::Timer:
                            timersReacted.insert(stim);
                            reactedTimers.append({ tid, eDocElementKind::Transition, stim });
                            break;
                        }
                    }

                    for (SMConditionEntry* leaf : tr->getConditions().collectLeaves())
                    {
                        if (leaf == nullptr)
                            continue;
                        noteSource(leaf->getLhsKind(), leaf->getLhs());
                        if (leaf->hasOperator()) noteSource(leaf->getRhsKind(), leaf->getRhs());
                        for (const SMArgumentEntry& arg : leaf->getArguments()) noteSource(arg.getSource(), arg.getValue());
                    }
                    noteOps(tr->getOperations());

                    // The canonical guard counts as a use, exactly as a legacy condition row does.
                    // A draft's last-good tree is walked too, so the list does not flicker mid-edit.
                    GuardUses guard;
                    collectGuardUses(mData, tr->getGuard().getTree(), guard);
                    attrsRead      += guard.attributes;
                    constsUsed     += guard.constants;
                    conditionsUsed += guard.conditions;
                    typesUsed      += guard.types;

                    // Condition-free means neither a legacy condition row nor a canonical guard.
                    const bool unconditional = tr->getConditions().collectLeaves().isEmpty() && (tr->getGuard().hasContent() == false);

                    if (tr->isInternal() && tr->getOperations().isEmpty() && unconditional)
                        add(tid, eDocElementKind::Transition, eSeverity::Warning, DocRules::RULE_EMPTY_INTERNAL
                           , vtr("Internal transition on '%1' has no operations or conditions").arg(stim));

                    if (tr->isInitial() == false)
                    {
                        const QString key = QString::number(static_cast<int>(tr->getStimulusKind())) + QLatin1Char(':') + stim;
                        if (unconditionalStimuli.contains(key))
                            add(tid, eDocElementKind::Transition, eSeverity::Warning, DocRules::RULE_SHADOWED_TRANSITION
                               , vtr("Transition on '%1' is shadowed by an earlier unconditional transition").arg(stim));
                        if (unconditional)
                            unconditionalStimuli.insert(key);
                    }
                }
            }
        }

        // Declared types referenced by declarations count as used
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m == nullptr)
                continue;
            if (NESMMethod::isCondition(m)) noteType(m->getReturn());
            for (const MethodParameter& p : m->getElements()) noteType(p.getType());
        }
        for (SMEventEntry* e : mData.getEvents().getElements())
            if (e != nullptr) for (const MethodParameter& p : e->getElements()) noteType(p.getType());
        for (const AttributeEntry& a : mData.getAttributes().getElements()) noteType(a.getType());
        for (const ConstantEntry& c : mData.getConstants().getElements()) noteType(c.getType());

        // Severity is decided per element kind. An unused method, event, timer, data type or
        // import is a warning; an unused constant is only information. An unused attribute is not
        // reported at all -- an attribute is public state and being read only by generated code
        // outside the machine is normal.
        for (MethodEntry* m : mData.getMethods().getElements())
        {
            if (m == nullptr)
                continue;
            bool used = false;
            if (NESMMethod::isAction(m))          used = actionsUsed.contains(m->getName());
            else if (NESMMethod::isCondition(m))  used = conditionsUsed.contains(m->getName());
            else if (NESMMethod::isTrigger(m))    used = triggersUsed.contains(m->getName());
            if (used == false)
                mChecks.noteUnreferenced(m->getId(), eDocElementKind::Method, vtr("%1 '%2'").arg(m->kind().label, m->getName()), eSeverity::Warning);
        }
        for (SMEventEntry* e : mData.getEvents().getElements())
        {
            if (e == nullptr)
                continue;
            if ((eventsSent.contains(e->getName()) == false) && (eventsReacted.contains(e->getName()) == false))
                mChecks.noteUnreferenced(e->getId(), eDocElementKind::Event, vtr("Event '%1'").arg(e->getName()), eSeverity::Warning);
        }
        for (const SMTimerEntry& t : mData.getTimers().getElements())
        {
            if ((timersStarted.contains(t.getName()) == false) && (timersStopped.contains(t.getName()) == false) && (timersReacted.contains(t.getName()) == false))
                mChecks.noteUnreferenced(t.getId(), eDocElementKind::Timer, vtr("Timer '%1'").arg(t.getName()), eSeverity::Warning);
        }
        for (const ConstantEntry& c : mData.getConstants().getElements())
        {
            if (constsUsed.contains(c.getName()) == false)
                mChecks.noteUnreferenced(c.getId(), eDocElementKind::Constant, vtr("Constant '%1'").arg(c.getName()), eSeverity::Info);
        }
        for (const IncludeEntry* i : mData.machineImports())
        {
            // An import is always another `.fsml` machine brought in to serve as a submachine
            if ((i->getAlias().isEmpty() == false) && (importsUsed.contains(i->getAlias()) == false))
            {
                mChecks.noteUnreferenced(i->getId(), eDocElementKind::Import, QString(), eSeverity::Warning
                                        , vtr("Import '%1' is never used as a submachine").arg(i->getAlias()));
            }
        }
        for (DataTypeCustom* d : mData.getDataTypes().getCustomDataTypes())
        {
            if ((d != nullptr) && (typesUsed.contains(d->getName()) == false))
                mChecks.noteUnreferenced(d->getId(), eDocElementKind::DataType, vtr("Data type '%1'").arg(d->getName()), eSeverity::Warning);
        }
        mChecks.noteUnusedImports(eDocElementKind::Include, DocRules::RULE_UNREFERENCED, typesUsed);

        // Warning 5: an event reacted to but never sent, or sent but never reacted to.
        for (const Use& u : reactedEvents)
            if (eventsSent.contains(u.name) == false)
                add(u.id, u.kind, eSeverity::Warning, DocRules::RULE_ONE_SIDED_EVENT, vtr("Event '%1' is reacted to but never sent").arg(u.name));
        for (const Use& u : sentEvents)
            if (eventsReacted.contains(u.name) == false)
                add(u.id, u.kind, eSeverity::Warning, DocRules::RULE_ONE_SIDED_EVENT, vtr("Event '%1' is sent but no transition reacts to it").arg(u.name));

        // Warning 6: a timer reacted to but never started, or started but never reacted to.
        for (const Use& u : reactedTimers)
            if (timersStarted.contains(u.name) == false)
                add(u.id, u.kind, eSeverity::Warning, DocRules::RULE_ONE_SIDED_TIMER, vtr("Timer '%1' is reacted to but never started").arg(u.name));
        for (const Use& u : startedTimers)
            if (timersReacted.contains(u.name) == false)
                add(u.id, u.kind, eSeverity::Warning, DocRules::RULE_ONE_SIDED_TIMER, vtr("Timer '%1' is started but no transition reacts to it").arg(u.name));
    }

} // namespace

QList<SMIssue> SMValidator::validate(const StateMachineData& data)
{
    Ctx ctx(data);
    return ctx.run();
}

QString SMValidator::explainRule(int rule, DocIssue::eSeverity severity)
{
    if (DocRuleChecks::isBanded(rule))
    {
        switch (DocRuleChecks::bareRule(rule))
        {
        case DocRules::RULE_UNREACHABLE_STATE:
            return vtr("The state cannot be reached by any transition, so its behaviour never runs.");
        case DocRules::RULE_DEAD_END_STATE:
            return vtr("The state has no way out. Once the machine enters it, it stays there.");
        case DocRules::RULE_SHADOWED_TRANSITION:
            return vtr("An earlier transition on the same stimulus always fires, so this one never gets its turn.");
        case DocRules::RULE_UNREFERENCED:
            return DocRuleChecks::explainShape(DocRuleChecks::eShape::Unreferenced);
        case DocRules::RULE_ONE_SIDED_EVENT:
            return vtr("Only one half of the event is here. An event needs something that sends it and a transition that reacts to it.");
        case DocRules::RULE_ONE_SIDED_TIMER:
            return vtr("Only one half of the timer is here. A timer needs something that starts it and a transition that reacts to it.");
        case DocRules::RULE_EMPTY_INTERNAL:
            return vtr("The transition reacts to the stimulus and then does nothing with it, so it has no visible effect.");
        case DocRules::RULE_CONSTANT_COMPARE:
            return vtr("Both sides of the comparison are fixed before the machine runs, so the result is always the same. Compare against something the machine changes.");
        case DocRules::RULE_UNUSED_HISTORY:
            return vtr("History restores the substate the machine left last time, but nothing ever comes back to this state to use it.");
        case DocRules::RULE_FINAL_ENTRY_ORDER:
            return vtr("The Final state ends its level, it does not leave the composite. Its entry operations run first and the composite is left afterwards, when the queued OnFinal event is dispatched. Put the work on the transition the composite takes on that event and keep the Final empty.");
        case DocRules::RULE_IMPORT_PATCH:
            return vtr("The imported document has moved on since the version recorded here. Accept the new version, or pin the import to the file you mean.");
        case DocRules::RULE_ARGUMENT_TYPE:
            return vtr("The value reaches the target through a conversion that can lose part of it. Match the types, or accept that the stored value may differ from the written one.");
        case DocRules::RULE_MISSING_DESCRIPTION:
            return vtr("The code generator writes the description as the comment of the generated element. Add one so the generated code explains itself.");
        case DocRules::RULE_GUARD:
            return vtr("The guard holds text this tool passes through untouched. It reaches the generated code exactly as written, and nothing here checks it.");
        case DocRules::RULE_PARAM_SHADOWS:
            return vtr("The parameter hides a declaration of the same name for the whole body. Rename the parameter to reach both.");
        case DocRules::RULE_ACTION_PREFIX:
            return vtr("The generated name begins with a prefix this framework reserves, so the declaration is easy to mistake for a generated one. Rename it.");
        case DocRules::RULE_DEPRECATED:
            return DocRuleChecks::explainShape(DocRuleChecks::eShape::Deprecated);
        case DocRules::RULE_FILE_NAME_MISMATCH:
            return DocRuleChecks::explainShape(DocRuleChecks::eShape::FileNameMismatch);
        default: return vtr("Advisory only. The document still generates.");
        }
    }

    switch (rule)
    {
    case DocRules::RULE_START_STATE:
        return vtr("Every machine level needs exactly one Start state; it marks where execution begins.");
    case DocRules::RULE_DUPLICATE_ID:
        return vtr("Every element ID must be unique in the document; a repeat breaks layout and reference tracking.");
    case DocRules::RULE_STATE_NAME:
        return vtr("Two states of the same level carry this name, so a transition naming it does not say which one it means.");
    case DocRules::RULE_DUPLICATE_NAME:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::DuplicateName);
    case DocRules::RULE_INVALID_IDENTIFIER:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::InvalidIdentifier);
    case DocRules::RULE_UNRESOLVED_TYPE:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::UnresolvedType);
    case DocRules::RULE_UNRESOLVED_ELEMENT:
        return vtr("The name is referenced here but declared nowhere of that kind. Check the spelling, and check the kind: an action and a trigger of the same name are different declarations.");
    case DocRules::RULE_TARGET_SIBLING:
        return vtr("A transition may only target a state of its own level. Cross-level jumps go through the parent -- except a History pseudo-state, which is reached by a transition from a state beside the composite that holds it.");
    case DocRules::RULE_MISSING_VERSION:
        return vtr("The version is generated into the code and tells a client which contract it was built against. Give the document one.");
    case DocRules::RULE_FINAL_STATE:
        return vtr("A Final state is terminal: it ends the level, so it can neither lead anywhere nor contain anything.");
    case DocRules::RULE_START_SUBSTATES:
        return vtr("Start and Final are pseudo-states: they mark entry and termination and cannot own substates or a submachine.");
    case DocRules::RULE_ARGUMENT_MAPPING:
        return vtr("The argument does not match the parameter it is bound to.");
    case DocRules::RULE_NESTED_START:
        return vtr("A submachine level begins where its Start state is. Without one, entering the level has no defined first state.");
    case DocRules::RULE_SOURCE_SCOPE:
        return vtr("A Param reference resolves against the stimulus of its own transition; this stimulus declares no such parameter.");
    case DocRules::RULE_ARGUMENT_TYPE:
        return vtr("The value cannot reach the parameter: the two types have no conversion between them.");
    case DocRules::RULE_ATTRIBUTE_TYPE:
        return vtr("The value cannot reach the attribute: the two types have no conversion between them.");
    case DocRules::RULE_BAD_LITERAL:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::BadLiteral);
    case DocRules::RULE_COMPARE_OPERAND:
        return vtr("The two operands have no common type, so the comparison has no defined result.");
    case DocRules::RULE_BOOLEAN_OPERAND:
        return vtr("A boolean test reads its operand as true or false, and this operand is of a type that carries neither.");
    case DocRules::RULE_STATE_SHAPE:
        return vtr("A submachine belongs on a composite state; Start and Final cannot carry one.");
    case DocRules::RULE_HISTORY_SHAPE:
        return vtr("A History state is a pseudo-state: the machine never occupies it, so it owns no operations, no transitions and no nested StateList.");
    case DocRules::RULE_HISTORY_DUPLICATE:
        return vtr("Only one History state may mark a level's re-entry point. A second one would leave two markers naming the same decision.");
    case DocRules::RULE_HISTORY_ROOT:
        return vtr("A History state resumes a composite. The root level is not a composite, so there is nothing for it to resume.");
    case DocRules::RULE_HISTORY_SIBLING:
        return vtr("A History state is reached only by a transition entering its level from outside. From inside the same level it is an ordinary, unreachable target.");
    case DocRules::RULE_HISTORY_CONFLICT:
        return vtr("The composite's own History attribute and a Kind=\"History\" child both decide what re-entry does. Keep one; they disagree if both are written.");
    case DocRules::RULE_CONDITION_BODY:
        return vtr("An Embedded condition is the code it carries. Write the body, or make it a condition of another kind.");
    case DocRules::RULE_PARAMETERIZED_COND:
        return vtr("A condition that takes parameters may appear as the left operand only. The right side must be a plain value.");
    case DocRules::RULE_IMPORT_MAJOR:
        return vtr("The imported document has changed in a way that can break what reads it. Open it, check what moved, then accept the new version.");
    case DocRules::RULE_SOURCE_KIND:
        return vtr("The value source and the target disagree; pick a source of a compatible kind.");
    case DocRules::RULE_SOURCE_EMPTY:
        return vtr("The row names a source but carries nothing to read from it. Fill it in, or remove the row.");
    case DocRules::RULE_PSEUDO_START:
        return vtr("A Start state is a marker: it records where the level begins and performs nothing itself. Move what it carries to the state it enters.");
    case DocRules::RULE_TRANSITION_KIND:
        return vtr("The transition is of a kind this state cannot own, or it names no target. Connect it, or change its kind.");
    case DocRules::RULE_HANDLER_NAME:
        return vtr("Two declarations generate one handler of this name, so only one of them can be reached. Rename one.");
    case DocRules::RULE_ATTRIBUTE_STIMULUS:
        return vtr("The name is already an attribute's. An attribute and a stimulus generate different members and cannot share a name.");
    case DocRules::RULE_RESERVED_PREFIX:
        return vtr("The generated member would take a name the machine class already uses. Rename the declaration.");
    case DocRules::RULE_DEFAULT_ORDER:
        return vtr("A caller may only leave out trailing arguments, so every parameter after a defaulted one needs a default too.");
    case DocRules::RULE_DUPLICATE_ENUM_VALUE:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::DuplicateEnumValue);
    case DocRules::RULE_BROKEN_IMPORT:
        return DocRuleChecks::explainShape(DocRuleChecks::eShape::BrokenImport);
    default: return (severity == DocIssue::eSeverity::Error)
                        ? vtr("The document will not generate until this is resolved.")
                        : QString();
    }
}

QList<SMIssue> SMValidator::operationIssues(const StateMachineData& data, const SMOperationList& list, const SMTransitionEntry* transition)
{
    return Ctx(data).runOperations(list, transition);
}

QList<SMIssue> SMValidator::argumentIssues(const StateMachineData& data, const SMArgumentEntry& arg, const QString& targetType, const SMTransitionEntry* transition)
{
    return Ctx(data).runArgument(arg, targetType, transition);
}

eIssueField SMValidator::fieldOfRule(int rule)
{
    // An error keeps the plain number, a warning and an information finding carry a band, so
    // the band comes off before the number means anything.
    const bool banded = DocRuleChecks::isBanded(rule);
    const int plain = DocRuleChecks::bareRule(rule);

    if (banded)
    {
        switch (plain)
        {
        case DocRules::RULE_MISSING_DESCRIPTION:     return eIssueField::Description;
        case DocRules::RULE_FILE_NAME_MISMATCH:      return eIssueField::Name;
        default:                                        return eIssueField::None;
        }
    }

    switch (plain)
    {
    case DocRules::RULE_DUPLICATE_NAME:
    case DocRules::RULE_INVALID_IDENTIFIER:
    case DocRules::RULE_UNRESOLVED_ELEMENT:
        return eIssueField::Name;

    case DocRules::RULE_UNRESOLVED_TYPE:
        return eIssueField::Type;

    case DocRules::RULE_DUPLICATE_ENUM_VALUE:
        return eIssueField::Value;

    default:
        return eIssueField::None;
    }
}
