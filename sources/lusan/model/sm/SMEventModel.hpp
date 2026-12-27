#ifndef LUSAN_MODEL_SM_SMEVENTMODEL_HPP
#define LUSAN_MODEL_SM_SMEVENTMODEL_HPP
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
 *  \copyright   © 2023-2026 Aregtech (Artak Avetyan).
 *  \file        lusan/model/sm/SMEventModel.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM Events page model.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/StateMachineData.hpp"

#include <QList>
#include <QString>
#include <cstdint>

/************************************************************************
 * Dependencies
 ************************************************************************/
class StateMachineModel;
class DataTypeModel;
class DocModelNotifier;

/**
 * \class   SMEventModel
 * \brief   The Events page model. Reads the live `EventList` section through the facade and
 *          routes every edit through an undo command, so the page never mutates
 *          `SMEventEntry`/`MethodParameter` directly.
 *
 *          `SMEventEntry` is stored by owning pointer in its section (address stable across
 *          container growth), so event-level commands may capture the `SMEventEntry*`
 *          directly. Its payload parameters (`MethodParameter`) are stored by value inside
 *          the event, so parameter-level commands identify a parameter by ID and re-resolve
 *          it inside the command's getter/setter — the same rule
 *          `DataTypeModel` follows for structure fields.
 **/
class SMEventModel
{
//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit SMEventModel(StateMachineModel& facade);

//////////////////////////////////////////////////////////////////////////
// Reads — events
//////////////////////////////////////////////////////////////////////////
public:
    const QList<SMEventEntry*>& getEvents() const;
    int getEventCount() const;

    SMEventEntry* findEvent(const QString& name) const;
    SMEventEntry* findEvent(uint32_t id) const;
    int findIndex(uint32_t id) const;
    int findIndex(const SMEventEntry* event) const;

    //!< The data types page model, so the parameter type editor can offer declared types.
    DataTypeModel& getDataTypeModel() const;
    DocModelNotifier& getNotifier() const;

    //!< The document root, for cross-registry queries (e.g. where-used on delete).
    const StateMachineData& getData() const;

    //!< The document-wide selection model, so where-used navigation can select a referencer.
    class SMSelectionModel& getSelectionModel() const;

    //!< Resolves a name in the document-wide stimulus name space so the page
    //!< can flag a collision as the user types, without waiting for commit.
    StateMachineData::StimulusRef findStimulus(const QString& name) const;

//////////////////////////////////////////////////////////////////////////
// Reads — payload parameters
//////////////////////////////////////////////////////////////////////////
public:
    const QList<MethodParameter>& getParams(const SMEventEntry* event) const;
    int getParamCount(const SMEventEntry* event) const;
    MethodParameter* findParam(const SMEventEntry* event, uint32_t paramId) const;
    MethodParameter* findParam(const SMEventEntry* event, const QString& name) const;
    int findParamIndex(const SMEventEntry* event, uint32_t paramId) const;

//////////////////////////////////////////////////////////////////////////
// Mutations — events
//////////////////////////////////////////////////////////////////////////
public:
    SMEventEntry* createEvent(const QString& name);
    SMEventEntry* insertEvent(int position, const QString& name);
    void deleteEvent(uint32_t id);
    /**
     * \brief   Moves the event or timer one position up or down and answers the ID it carries
     *          afterwards. A reorder leaves the moved element with the ID of the element it
     *          passed, so a caller keeps the selection on what moved by taking this answer.
     * \param   id      The ID of the entry to move.
     * \param   delta   -1 to move one position up, +1 to move one position down.
     * \return  The ID the moved event or timer carries afterwards, or 0 when nothing moved.
     **/
    uint32_t moveEvent(uint32_t id, int delta);

    void renameEvent(uint32_t id, const QString& newName);
    void setDescription(uint32_t id, const QString& text);
    //!< Sets the deprecated flag (and clears the hint when cleared) as one undo step.
    void setDeprecated(uint32_t id, bool deprecated);
    void setDeprecateHint(uint32_t id, const QString& hint);
    //!< Allows or forbids to write the values of one event to the logs.
    void setLogValue(uint32_t id, bool isLogged);
    //!< Does the same for every event that has values to log, as one undo step.
    void setLogValues(bool isLogged);

//////////////////////////////////////////////////////////////////////////
// Mutations — payload parameters
//////////////////////////////////////////////////////////////////////////
public:
    MethodParameter* createParam(SMEventEntry* event, const QString& name);
    MethodParameter* insertParam(SMEventEntry* event, int position, const QString& name);
    void deleteParam(SMEventEntry* event, uint32_t paramId);
    /**
     * \brief   Moves a parameter of the given event one position up or down and answers the ID it
     *          carries afterwards. Refuses a move that would put a parameter carrying a default
     *          value in front of one that carries none, the way C++ does.
     * \param   event   The event owning the parameter.
     * \param   paramId The ID of the parameter to move.
     * \param   delta   -1 to move one position up, +1 to move one position down.
     * \return  The ID the moved parameter carries afterwards, or 0 when nothing moved.
     **/
    uint32_t moveParam(SMEventEntry* event, uint32_t paramId, int delta);

    void setParamName(SMEventEntry* event, uint32_t paramId, const QString& name);
    //!< Sets the parameter's declared type by name — see DataTypeModel::setFieldType for
    //!< why name, not the resolved DataTypeBase*.
    void setParamType(SMEventEntry* event, uint32_t paramId, const QString& typeName);
    //!< Sets the optional default flag and its literal as one undo step (one user gesture).
    void setParamDefault(SMEventEntry* event, uint32_t paramId, bool hasDefault, const QString& value);
    void setParamDescription(SMEventEntry* event, uint32_t paramId, const QString& text);
    //!< Sets the parameter deprecated flag (and clears the hint when cleared) as one undo step.
    void setParamDeprecated(SMEventEntry* event, uint32_t paramId, bool deprecated);
    void setParamDeprecateHint(SMEventEntry* event, uint32_t paramId, const QString& hint);

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:
    const SMEventData& events() const;
    SMEventData& events();

    //!< Changes the mark of the given elements as one undo step.
    void pushLogValues(const QList<uint32_t>& ids, bool isLogged);

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    StateMachineModel&  mFacade;
};

#endif  // LUSAN_MODEL_SM_SMEVENTMODEL_HPP
