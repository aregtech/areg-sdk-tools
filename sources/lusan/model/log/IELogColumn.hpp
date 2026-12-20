#ifndef LUSAN_MODEL_LOG_IELOGCOLUMN_HPP
#define LUSAN_MODEL_LOG_IELOGCOLUMN_HPP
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
 *  \file        lusan/model/log/IELogColumn.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, a column an extension adds to the log tables.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/model/log/LoggingModelBase.hpp"

#include <QPoint>
#include <QRect>
#include <QString>
#include <QVariant>

#include <cstdint>

class QPainter;
class QStyleOptionViewItem;

/**
 * \class   IELogColumn
 * \brief   A column an extension adds to the log tables. The column is offered, shown, moved,
 *          hidden and saved like the columns of the application, and it cannot be filtered.
 *          A row is named by its row in the log model and by its database id. Every method
 *          is called on the GUI thread.
 **/
class IELogColumn
{
public:
    IELogColumn() = default;

    virtual ~IELogColumn() = default;

    /**
     * \brief   Returns the stored name of the column. The saved layout of the tables is keyed
     *          by it, so it is ASCII, unique, never translated and never changed.
     **/
    virtual QString columnKey() const = 0;

    /**
     * \brief   Returns the text of the column header. It may be a symbol.
     **/
    virtual QString columnTitle() const = 0;

    /**
     * \brief   Returns the name of the column in the column lists and menus, and in the
     *          tooltip of its header.
     **/
    virtual QString columnName() const
    {
        return columnTitle();
    }

    /**
     * \brief   Returns the width of the column in pixels when it is first shown.
     **/
    virtual int columnWidth() const = 0;

    /**
     * \brief   Returns true if the column is shown in a table that has no saved layout.
     **/
    virtual bool isShownByDefault() const
    {
        return true;
    }

    /**
     * \brief   Returns the column this column is placed after when it is shown. The rail
     *          places it first, and it always stays before the message.
     **/
    virtual LoggingModelBase::eColumn placedAfter() const
    {
        return LoggingModelBase::eColumn::LogColumnRail;
    }

    /**
     * \brief   Returns the data of a cell for the role. An invalid value for the background,
     *          the text colour or the alignment keeps what the row has in the other columns.
     * \param   model   The log model of the table.
     * \param   row     The row in the log model.
     * \param   rowId   The database id of the row.
     * \param   role    The item data role.
     **/
    virtual QVariant cellData(const LoggingModelBase& model, int row, uint32_t rowId, int role) const = 0;

    /**
     * \brief   Returns true if the column draws its cells itself with `paintCell`.
     **/
    virtual bool paintsCells() const
    {
        return false;
    }

    /**
     * \brief   Draws the content of a cell, over the background the table has already drawn.
     *          Called only if `paintsCells` returns true.
     * \param   painter The painter of the table viewport.
     * \param   option  The cell, its state and its colours.
     * \param   model   The log model of the table.
     * \param   row     The row in the log model.
     * \param   rowId   The database id of the row.
     **/
    virtual void paintCell(QPainter& /*painter*/, const QStyleOptionViewItem& /*option*/
                          , const LoggingModelBase& /*model*/, int /*row*/, uint32_t /*rowId*/) const
    {
    }

    /**
     * \brief   Called when the left mouse button is pressed on a cell, after the table has
     *          selected the row.
     * \param   model   The log model of the table.
     * \param   row     The row in the log model.
     * \param   rowId   The database id of the row.
     * \param   pos     The mouse position, in viewport coordinates.
     * \param   cell    The cell, in viewport coordinates.
     * \return  Returns true if the cell changed and must be drawn again.
     **/
    virtual bool cellPressed(const LoggingModelBase& /*model*/, int /*row*/, uint32_t /*rowId*/
                            , const QPoint& /*pos*/, const QRect& /*cell*/)
    {
        return false;
    }

private:
    IELogColumn(const IELogColumn& /*src*/) = delete;
    IELogColumn& operator = (const IELogColumn& /*src*/) = delete;
};

#endif  // LUSAN_MODEL_LOG_IELOGCOLUMN_HPP
