#ifndef LUSAN_MODEL_LOG_IELOGCHILDROWS_HPP
#define LUSAN_MODEL_LOG_IELOGCHILDROWS_HPP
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
 *  \file        lusan/model/log/IELogChildRows.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the rows an extension places under a log row.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "areg/logging/areg_log.h"

#include <QColor>
#include <QIcon>
#include <QList>
#include <QString>

#include <cstdint>

/**
 * \class   IELogChildRows
 * \brief   The rows an extension places under a log row. The log model shows them as the
 *          children of the row: a filter shows them exactly when it shows the row, and the
 *          table draws each of them right under it. The priority column shows the type of a
 *          child row, the timestamp column its time and the message column its text.
 *          After its rows changed, the extension calls `LoggingModelBase::refreshChildRows()`.
 **/
class IELogChildRows
{
public:
    //!< One row under a log row.
    struct sChildRow
    {
        uint32_t            id          { 0u };     //!< The id of the row, not 0, unique for the extension.
        areg::LogPriority   priority    { areg::LogPriority::PrioNotset };  //!< The priority of the row.
        TIME64              time        { 0 };      //!< The time of the row, or 0 for none.
        QString             type        { };        //!< The text of the priority column.
        QString             text        { };        //!< The text of the message column.
        QString             toolTip     { };        //!< The tooltip of every cell of the row.
        QString             accessibleText  { };    //!< The text a screen reader says for the priority and message cells, or empty for their text.
        QIcon               icon        { };        //!< The icon of the priority column, may be null.
        QColor              color       { };        //!< The text colour of the priority column, may be invalid.
        QColor              background  { };        //!< The background of the row, may be invalid.
    };

    IELogChildRows() = default;

    virtual ~IELogChildRows() = default;

    /**
     * \brief   Returns the database ids of the log rows that have rows of the extension.
     **/
    virtual QList<uint32_t> parentRows() const = 0;

    /**
     * \brief   Returns the number of rows the extension places under the log row.
     * \param   rowId   The database id of the log row.
     **/
    virtual int childRowCount(uint32_t rowId) const = 0;

    /**
     * \brief   Returns one row the extension places under the log row.
     * \param   rowId   The database id of the log row.
     * \param   index   The place of the row under the log row, from 0.
     **/
    virtual sChildRow childRow(uint32_t rowId, int index) const = 0;

    /**
     * \brief   Returns the text a copy writes for one row the extension places under the log
     *          row, or an empty string to copy the text of its cells.
     * \param   rowId   The database id of the log row.
     * \param   index   The place of the row under the log row, from 0.
     **/
    virtual QString childRowCopyText(uint32_t /*rowId*/, int /*index*/) const
    {
        return QString();
    }

private:
    IELogChildRows(const IELogChildRows&) = delete;
    IELogChildRows& operator = (const IELogChildRows&) = delete;
};

#endif  // LUSAN_MODEL_LOG_IELOGCHILDROWS_HPP
