#ifndef LUSAN_VIEW_LOG_IELOGROWLINES_HPP
#define LUSAN_VIEW_LOG_IELOGROWLINES_HPP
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
 *  \file        lusan/view/log/IELogRowLines.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the lines an extension draws under a log row.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QPoint>
#include <QRect>
#include <QString>
#include <QStringList>

#include <cstdint>

class QMenu;
class QPainter;

/**
 * \class   IELogRowLines
 * \brief   Lines that an extension draws under a log row. The row grows by their height, the
 *          row keeps its own content in its upper part, and the lines take the part below it.
 *          A row is named by its database id. Every method is called on the GUI thread.
 **/
class IELogRowLines
{
public:
    /**
     * \brief   The place of the lines of one row in the table.
     **/
    struct sArea
    {
        QRect   rect        { };        //!< The lines, in viewport coordinates of the table.
        int     textLeft    { 0 };      //!< The left edge of the message column, in the same coordinates.
        bool    selected    { false };  //!< True if the row is selected.
    };

public:
    IELogRowLines() = default;

    virtual ~IELogRowLines() = default;

    /**
     * \brief   Returns the height in pixels of the lines under the row, or 0 if the row has none.
     * \param   rowId       The database id of the row.
     * \param   textWidth   The width from the left edge of the message column to the right edge
     *                      of the last column.
     **/
    virtual int rowLinesHeight(uint32_t rowId, int textWidth) const = 0;

    /**
     * \brief   Draws the lines of the row. The painter is clipped to the area.
     * \param   painter     The painter of the table viewport.
     * \param   rowId       The database id of the row.
     * \param   area        The place of the lines.
     **/
    virtual void paintRowLines(QPainter& painter, uint32_t rowId, const sArea& area) const = 0;

    /**
     * \brief   Called when the left mouse button is pressed on the lines, after the table has
     *          selected the row.
     * \param   rowId       The database id of the row.
     * \param   pos         The mouse position, in viewport coordinates.
     * \param   area        The place of the lines.
     * \return  Returns true if the lines changed and must be drawn again.
     **/
    virtual bool rowLinesPressed(uint32_t /*rowId*/, const QPoint& /*pos*/, const sArea& /*area*/)
    {
        return false;
    }

    /**
     * \brief   Called when the lines are double-clicked.
     * \param   rowId       The database id of the row.
     * \param   pos         The mouse position, in viewport coordinates.
     * \param   area        The place of the lines.
     * \return  Returns true if the double-click is used. Otherwise the table handles it as a
     *          double-click on the row.
     **/
    virtual bool rowLinesDoubleClicked(uint32_t /*rowId*/, const QPoint& /*pos*/, const sArea& /*area*/)
    {
        return false;
    }

    /**
     * \brief   Returns the tooltip of the lines at the position, or an empty string for none.
     * \param   rowId       The database id of the row.
     * \param   pos         The mouse position, in viewport coordinates.
     * \param   area        The place of the lines.
     **/
    virtual QString rowLinesToolTip(uint32_t /*rowId*/, const QPoint& /*pos*/, const sArea& /*area*/) const
    {
        return QString();
    }

    /**
     * \brief   Adds entries to the menu of the row when it is opened on the lines.
     * \param   menu        The menu of the row.
     * \param   rowId       The database id of the row.
     * \param   pos         The mouse position, in viewport coordinates.
     * \param   area        The place of the lines.
     **/
    virtual void populateRowLinesMenu(QMenu& /*menu*/, uint32_t /*rowId*/, const QPoint& /*pos*/, const sArea& /*area*/)
    {
    }

    /**
     * \brief   Returns the lines shown under the row as text, one entry per line. A copy of the
     *          row puts them under it, indented. Returns an empty list when none are shown.
     * \param   rowId       The database id of the row.
     **/
    virtual QStringList rowLinesText(uint32_t /*rowId*/) const
    {
        return QStringList();
    }

private:
    IELogRowLines(const IELogRowLines& /*src*/) = delete;
    IELogRowLines& operator = (const IELogRowLines& /*src*/) = delete;
};

#endif  // LUSAN_VIEW_LOG_IELOGROWLINES_HPP
