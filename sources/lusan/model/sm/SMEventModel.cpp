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
 *  \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 *  \file        lusan/model/sm/SMEventModel.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM Events page model.
 *
 ************************************************************************/

#include "lusan/model/sm/SMEventModel.hpp"

#include "lusan/model/sm/StateMachineModel.hpp"
#include "lusan/model/common/DocElementCommands.hpp"
#include "lusan/model/sm/SMRenameCommands.hpp"

namespace
{
    //!< The default flag + literal committed as one undo step, matching the single user
    //!< gesture (a "Default:" check-box next to the value field).
    struct ParamDefaultState
    {
        bool    hasDefault { false };
        QString value      { };
    };

    //!< Deprecation flag + hint committed as one undo step, matching the single user gesture.
    struct DeprecationState
    {
        bool    flag { false };
        QString hint { };
    };
}

SMEventModel::SMEventModel(StateMachineModel& facade)
    : mFacade(facade)
{
}

const QList<SMEventEntry*>& SMEventModel::getEvents() const
{
    return events().getElements();
}

int SMEventModel::getEventCount() const
{
    return events().getElementCount();
}

SMEventEntry* SMEventModel::findEvent(const QString& name) const
{
    return events().findEvent(name);
}

SMEventEntry* SMEventModel::findEvent(uint32_t id) const
{
    return events().findEvent(id);
}

int SMEventModel::findIndex(uint32_t id) const
{
    return events().findIndex(id);
}

int SMEventModel::findIndex(const SMEventEntry* event) const
{
    return (event != nullptr ? events().findIndex(event->getId()) : -1);
}

DataTypeModel& SMEventModel::getDataTypeModel() const
{
    return mFacade.getDataTypeModel();
}

DocModelNotifier& SMEventModel::getNotifier() const
{
    return mFacade.getNotifier();
}

const StateMachineData& SMEventModel::getData() const
{
    return mFacade.getData();
}

SMSelectionModel& SMEventModel::getSelectionModel() const
{
    return mFacade.getSelectionModel();
}

StateMachineData::StimulusRef SMEventModel::findStimulus(const QString& name) const
{
    return mFacade.getData().findStimulus(name);
}

const QList<MethodParameter>& SMEventModel::getParams(const SMEventEntry* event) const
{
    static const QList<MethodParameter> _empty;
    return (event != nullptr ? event->getElements() : _empty);
}

int SMEventModel::getParamCount(const SMEventEntry* event) const
{
    return (event != nullptr ? event->getElementCount() : 0);
}

MethodParameter* SMEventModel::findParam(const SMEventEntry* event, uint32_t paramId) const
{
    return (event != nullptr ? const_cast<SMEventEntry*>(event)->findElement(paramId) : nullptr);
}

MethodParameter* SMEventModel::findParam(const SMEventEntry* event, const QString& name) const
{
    return (event != nullptr ? const_cast<SMEventEntry*>(event)->findElement(name) : nullptr);
}

int SMEventModel::findParamIndex(const SMEventEntry* event, uint32_t paramId) const
{
    return (event != nullptr ? event->findIndex(paramId) : -1);
}

SMEventEntry* SMEventModel::createEvent(const QString& name)
{
    if (findEvent(name) != nullptr)
        return nullptr;

    SMEventEntry* entry = new SMEventEntry(0, name);
    mFacade.getUndoStack().push(new TDocAddCommand<SMEventEntry*, DocumentElem>(getNotifier(), events(), entry, eDocElementKind::Event, QObject::tr("Add event")));
    return findEvent(name);
}

SMEventEntry* SMEventModel::insertEvent(int position, const QString& name)
{
    if (findEvent(name) != nullptr)
        return nullptr;

    SMEventEntry* entry = new SMEventEntry(0, name);
    mFacade.getUndoStack().push(buildInsertCommand<SMEventEntry*, DocumentElem>(getNotifier(), events(), entry, position, 0u, eDocElementKind::Event, QObject::tr("Insert event")));
    return findEvent(name);
}

void SMEventModel::deleteEvent(uint32_t id)
{
    mFacade.getUndoStack().push(new TDocRemoveCommand<SMEventEntry*, DocumentElem>(getNotifier(), events(), id, eDocElementKind::Event, QObject::tr("Delete event")));
}

uint32_t SMEventModel::moveEvent(uint32_t id, int delta)
{
    return docMoveElement<SMEventEntry*, DocumentElem>(mFacade.getUndoStack(), getNotifier(), events(), id, delta, 0u, eDocElementKind::Event, QObject::tr("Reorder events"));
}

void SMEventModel::renameEvent(uint32_t id, const QString& newName)
{
    SMEventEntry* entry = findEvent(id);
    if ((entry == nullptr) || (newName == entry->getName()))
        return;

    const QString oldName{ entry->getName() };
    StateMachineModel* facade = &mFacade;
    auto getter = [facade, id]() -> QString { SMEventEntry* e = facade->getData().getEvents().findEvent(id); return (e != nullptr ? e->getName() : QString()); };
    auto setter = [facade, id](const QString& value) { SMEventEntry* e = facade->getData().getEvents().findEvent(id); if (e != nullptr) e->setName(value); };

    SMCompositeCommand* composite = new SMCompositeCommand(mFacade.getData(), getNotifier(), QObject::tr("Rename event"));
    new TDocSetPropertyCommand<QString>(getNotifier(), id, eDocElementKind::Event, getter, setter, newName, QObject::tr("Rename event"), composite);
    new SMRewriteReferencesCommand(mFacade.getData(), getNotifier(), SMReferences::eTarget::Event, id, oldName, newName, QObject::tr("Rename event"), composite);
    mFacade.getUndoStack().push(composite);
}

void SMEventModel::setDescription(uint32_t id, const QString& text)
{
    SMEventEntry* entry = findEvent(id);
    if ((entry == nullptr) || (text == entry->getDescription()))
        return;

    StateMachineModel* facade = &mFacade;
    auto getter = [facade, id]() -> QString { SMEventEntry* e = facade->getData().getEvents().findEvent(id); return (e != nullptr ? e->getDescription() : QString()); };
    auto setter = [facade, id](const QString& value) { SMEventEntry* e = facade->getData().getEvents().findEvent(id); if (e != nullptr) e->setDescription(value); };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), id, eDocElementKind::Event, getter, setter, text, QObject::tr("Set description")));
}

void SMEventModel::setDeprecated(uint32_t id, bool deprecated)
{
    SMEventEntry* entry = findEvent(id);
    if (entry == nullptr)
        return;

    StateMachineModel* facade = &mFacade;
    auto getter = [facade, id]() -> DeprecationState
    {
        SMEventEntry* e = facade->getData().getEvents().findEvent(id);
        return (e != nullptr ? DeprecationState{ e->getIsDeprecated(), e->getDeprecateHint() } : DeprecationState{});
    };
    auto setter = [facade, id](const DeprecationState& value)
    {
        SMEventEntry* e = facade->getData().getEvents().findEvent(id);
        if (e != nullptr) { e->setIsDeprecated(value.flag); e->setDeprecateHint(value.hint); }
    };
    const DeprecationState next{ deprecated, deprecated ? entry->getDeprecateHint() : QString() };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<DeprecationState>(getNotifier(), id, eDocElementKind::Event, getter, setter, next, QObject::tr("Set deprecated")));
}

void SMEventModel::setLogValue(uint32_t id, bool isLogged)
{
    const SMEventEntry* entry = findEvent(id);
    if ((entry != nullptr) && (entry->getLogValue() != isLogged))
    {
        pushLogValues(QList<uint32_t>{ id }, isLogged);
    }
}

void SMEventModel::setLogValues(bool isLogged)
{
    // A mark that was set earlier is also cleared when there is nothing to log at the moment.
    QList<uint32_t> ids;
    for (const SMEventEntry* entry : getEvents())
    {
        if ((entry->getLogValue() != isLogged) && (isLogged || (entry->getElementCount() > 0)))
        {
            ids.append(entry->getId());
        }
    }

    if (ids.isEmpty() == false)
    {
        pushLogValues(ids, isLogged);
    }
}

void SMEventModel::pushLogValues(const QList<uint32_t>& ids, bool isLogged)
{
    StateMachineModel* facade = &mFacade;
    auto setter = [facade](uint32_t id, bool value) { SMEventEntry* e = facade->getData().getEvents().findEvent(id); if (e != nullptr) e->setLogValue(value); };
    mFacade.getUndoStack().push(new DocLogValueCommand(getNotifier(), ids, eDocElementKind::Event, setter, isLogged));
}

void SMEventModel::setDeprecateHint(uint32_t id, const QString& hint)
{
    SMEventEntry* entry = findEvent(id);
    if ((entry == nullptr) || (entry->getIsDeprecated() == false) || (hint == entry->getDeprecateHint()))
        return;

    StateMachineModel* facade = &mFacade;
    auto getter = [facade, id]() -> QString { SMEventEntry* e = facade->getData().getEvents().findEvent(id); return (e != nullptr ? e->getDeprecateHint() : QString()); };
    auto setter = [facade, id](const QString& value) { SMEventEntry* e = facade->getData().getEvents().findEvent(id); if (e != nullptr) e->setDeprecateHint(value); };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), id, eDocElementKind::Event, getter, setter, hint, QObject::tr("Set deprecation hint")));
}

MethodParameter* SMEventModel::createParam(SMEventEntry* event, const QString& name)
{
    if ((event == nullptr) || (event->findElement(name) != nullptr))
        return nullptr;

    MethodParameter param(0, name, QStringLiteral("bool"), QString(), event->inheritsDefault(event->getElementCount()), nullptr);
    param.validate(getDataTypeModel().getCustomDataTypes());
    mFacade.getUndoStack().push(new TDocAddCommand<MethodParameter, DocumentElem>(getNotifier(), *event, param, eDocElementKind::Event, QObject::tr("Add parameter")));
    return event->findElement(name);
}

MethodParameter* SMEventModel::insertParam(SMEventEntry* event, int position, const QString& name)
{
    if ((event == nullptr) || (event->findElement(name) != nullptr))
        return nullptr;

    MethodParameter param(0, name, QStringLiteral("bool"), QString(), event->inheritsDefault(position), nullptr);
    param.validate(getDataTypeModel().getCustomDataTypes());
    mFacade.getUndoStack().push(buildInsertCommand<MethodParameter, DocumentElem>(getNotifier(), *event, param, position, event->getId(), eDocElementKind::Event, QObject::tr("Insert parameter")));
    return event->findElement(name);
}

void SMEventModel::deleteParam(SMEventEntry* event, uint32_t paramId)
{
    if (event == nullptr)
        return;

    mFacade.getUndoStack().push(new TDocRemoveCommand<MethodParameter, DocumentElem>(getNotifier(), *event, paramId, eDocElementKind::Event, QObject::tr("Delete parameter")));
}

uint32_t SMEventModel::moveParam(SMEventEntry* event, uint32_t paramId, int delta)
{
    if ((event == nullptr) || (event->canSwapParam(paramId, delta) == false))
        return 0u;

    return docMoveElement<MethodParameter, DocumentElem>(mFacade.getUndoStack(), getNotifier(), *event, paramId, delta, event->getId(), eDocElementKind::Event, QObject::tr("Reorder parameters"));
}

void SMEventModel::setParamName(SMEventEntry* event, uint32_t paramId, const QString& name)
{
    if (event == nullptr)
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> QString { MethodParameter* p = event->findElement(paramId); return (p != nullptr ? p->getName() : QString()); };
    auto setter = [event, paramId](const QString& value) { MethodParameter* p = event->findElement(paramId); if (p != nullptr) p->setName(value); };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, name, QObject::tr("Rename parameter")));
}

void SMEventModel::setParamType(SMEventEntry* event, uint32_t paramId, const QString& typeName)
{
    if (event == nullptr)
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> QString { MethodParameter* p = event->findElement(paramId); return (p != nullptr ? p->getType() : QString()); };
    auto setter = [this, event, paramId](const QString& value) { MethodParameter* p = event->findElement(paramId); if (p != nullptr) { p->setType(value); p->validate(getDataTypeModel().getCustomDataTypes()); } };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, typeName, QObject::tr("Set parameter type")));
}

void SMEventModel::setParamDefault(SMEventEntry* event, uint32_t paramId, bool hasDefault, const QString& value)
{
    if (event == nullptr)
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> ParamDefaultState
    {
        MethodParameter* p = event->findElement(paramId);
        return (p != nullptr ? ParamDefaultState{ p->hasDefault(), p->getValue() } : ParamDefaultState{});
    };
    auto setter = [event, paramId](const ParamDefaultState& state)
    {
        MethodParameter* p = event->findElement(paramId);
        if (p != nullptr) { p->setDefault(state.hasDefault); p->setValue(state.hasDefault ? state.value : QString()); }
    };
    const ParamDefaultState next{ hasDefault, hasDefault ? value : QString() };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<ParamDefaultState>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, next, QObject::tr("Set parameter default")));
}

void SMEventModel::setParamDescription(SMEventEntry* event, uint32_t paramId, const QString& text)
{
    if (event == nullptr)
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> QString { MethodParameter* p = event->findElement(paramId); return (p != nullptr ? p->getDescription() : QString()); };
    auto setter = [event, paramId](const QString& value) { MethodParameter* p = event->findElement(paramId); if (p != nullptr) p->setDescription(value); };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, text, QObject::tr("Set parameter description")));
}

void SMEventModel::setParamDeprecated(SMEventEntry* event, uint32_t paramId, bool deprecated)
{
    if (event == nullptr)
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> DeprecationState
    {
        MethodParameter* p = event->findElement(paramId);
        return (p != nullptr ? DeprecationState{ p->getIsDeprecated(), p->getDeprecateHint() } : DeprecationState{});
    };
    auto setter = [event, paramId](const DeprecationState& value)
    {
        MethodParameter* p = event->findElement(paramId);
        if (p != nullptr) { p->setIsDeprecated(value.flag); p->setDeprecateHint(value.hint); }
    };
    MethodParameter* param = event->findElement(paramId);
    const DeprecationState next{ deprecated, (deprecated && (param != nullptr)) ? param->getDeprecateHint() : QString() };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<DeprecationState>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, next, QObject::tr("Set parameter deprecated")));
}

void SMEventModel::setParamDeprecateHint(SMEventEntry* event, uint32_t paramId, const QString& hint)
{
    if (event == nullptr)
        return;

    MethodParameter* param = event->findElement(paramId);
    if ((param == nullptr) || (param->getIsDeprecated() == false) || (hint == param->getDeprecateHint()))
        return;

    const uint32_t ownerId = event->getId();
    auto getter = [event, paramId]() -> QString { MethodParameter* p = event->findElement(paramId); return (p != nullptr ? p->getDeprecateHint() : QString()); };
    auto setter = [event, paramId](const QString& value) { MethodParameter* p = event->findElement(paramId); if (p != nullptr) p->setDeprecateHint(value); };
    mFacade.getUndoStack().push(new TDocSetPropertyCommand<QString>(getNotifier(), ownerId, eDocElementKind::Event, getter, setter, hint, QObject::tr("Set parameter deprecation hint")));
}

const SMEventData& SMEventModel::events() const
{
    return mFacade.getData().getEvents();
}

SMEventData& SMEventModel::events()
{
    return mFacade.getData().getEvents();
}
