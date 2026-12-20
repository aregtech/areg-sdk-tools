#ifndef LUSAN_MODEL_LOG_IELOGROWCONDITION_HPP
#define LUSAN_MODEL_LOG_IELOGROWCONDITION_HPP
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
 *  \file        lusan/model/log/IELogRowCondition.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, a condition an extension sets on the rows of a log table.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "areg/logging/areg_log.h"

#include <QString>

#include <cstdint>

/**
 * \class   IELogRowCondition
 * \brief   A condition an extension sets on the rows of a log table. A row is drawn only if it
 *          passes the filters of the window and every condition. A row the search brings back
 *          is drawn whatever the conditions say. The window shows a condition as a filter chip,
 *          and dropping the chip or every filter removes the condition.
 **/
class IELogRowCondition
{
public:
    IELogRowCondition() = default;

    virtual ~IELogRowCondition() = default;

    /**
     * \brief   Returns true if the row is drawn.
     * \param   entry   The log entry of the row.
     * \param   rowId   The database id of the row, or 0 if the row has no id in the file.
     **/
    virtual bool acceptsLogRow(const areg::LogEntry& entry, uint32_t rowId) const = 0;

    /**
     * \brief   Returns the short text of the filter chip.
     **/
    virtual QString conditionLabel() const = 0;

    /**
     * \brief   Returns the tooltip of the filter chip.
     **/
    virtual QString conditionHint() const
    {
        return QString();
    }

private:
    IELogRowCondition(const IELogRowCondition&) = delete;
    IELogRowCondition& operator = (const IELogRowCondition&) = delete;
};

#endif  // LUSAN_MODEL_LOG_IELOGROWCONDITION_HPP
