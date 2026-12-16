#ifndef LUSAN_MODEL_SM_SMOPERATIONVALIDATION_HPP
#define LUSAN_MODEL_SM_SMOPERATIONVALIDATION_HPP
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
 *  \file        lusan/model/sm/SMOperationValidation.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM operation argument-mapping validation (headless).
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/model/common/DocIssue.hpp"

#include <cstdint>

/************************************************************************
 * Dependencies
 ************************************************************************/
class MethodBase;
class SMArgumentEntry;
class StateMachineData;

/**
 * \class   SMOperationValidation
 * \brief   Headless checker for the operations of a state or a transition. The canvas keys its
 *          warning glyph off the worst severity, so a developer sees which transitions and states
 *          an edit of a declaration broke, without opening each Properties panel.
 *
 *          It is the operation-side counterpart of `SMGuardValidation`; the edge label and the
 *          state box tint combine both severities. The findings themselves come from
 *          \ref SMValidator, so the glyph and the results list never disagree.
 **/
class SMOperationValidation
{
//////////////////////////////////////////////////////////////////////////
// Types
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   The mapping findings of one argument list against one callee's formals: an
     *          argument naming no formal (an orphan), and a formal without a default that no
     *          argument binds. This is the smallest shared unit -- an operation's call and a
     *          guard's parameterized condition call are both checked by it, so "is this call
     *          mapped" has exactly one answer in the code base.
     **/
    static QList<DocIssue> argumentIssues( const MethodBase& callee
                                         , const QList<SMArgumentEntry>& args
                                         , uint32_t ownerId
                                         , eDocElementKind kind
                                         , const QString& location);

    /**
     * \brief   The worst severity of a transition's operation list. False when the
     *          list is clean, matching \ref SMGuardValidation::worstSeverity so the canvas
     *          asks both checkers the same way.
     **/
    static bool worstForTransition(const StateMachineData& data, uint32_t transitionId, DocIssue::eSeverity& worst);

    //!< The worst severity of a state's entry and exit lists.
    static bool worstForState(const StateMachineData& data, uint32_t stateId, DocIssue::eSeverity& worst);
};

#endif  // LUSAN_MODEL_SM_SMOPERATIONVALIDATION_HPP
