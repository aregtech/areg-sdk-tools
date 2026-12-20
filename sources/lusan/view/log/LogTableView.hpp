#ifndef LUSAN_VIEW_LOG_LOGTABLEVIEW_HPP
#define LUSAN_VIEW_LOG_LOGTABLEVIEW_HPP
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
 *  \file        lusan/view/log/LogTableView.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the table that draws the log rows.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QTableView>

#include <cstdint>

//////////////////////////////////////////////////////////////////////////
// LogTableView class declaration
//////////////////////////////////////////////////////////////////////////

/**
 * \brief   The table of a log window. It behaves like a plain table except that it never
 *          scrolls sideways on its own: the reader moves the horizontal bar, nothing else.
 *
 *          The leading column carries the rail, which opens every row with its priority
 *          colour and its scope mark. Revealing a cell of a column that stands past the
 *          right edge would take the rail off the left edge, so a row is revealed by its
 *          height alone and the horizontal position is left where the reader put it.
 **/
class LogTableView : public QTableView
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit LogTableView(QWidget* parent = nullptr);

    virtual ~LogTableView(void) = default;

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Brings the row of the given index into view without moving the table sideways.
     *          Rows the model has just added are laid out first, so the move is not cut short.
     * \param   index   The index to reveal.
     * \param   hint    Where the row should stand once it is visible.
     **/
    virtual void scrollTo(const QModelIndex& index, ScrollHint hint = EnsureVisible) override;

    /**
     * \brief   Sets the model of the table. Sends signalModelChanged() when the table made a
     *          new selection model for it.
     * \param   model   The model to show, or nullptr.
     **/
    virtual void setModel(QAbstractItemModel* model) override;

//////////////////////////////////////////////////////////////////////////
// Rows
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Returns the database id of the log row, or 0 if it has none. A child row answers
     *          the id of its log row.
     * \param   row     The row of the table.
     **/
    uint32_t rowIdAt(int row) const;

    /**
     * \brief   Returns the id an extension gave the child row, or 0 if the row is a log row.
     * \param   row     The row of the table.
     **/
    uint32_t childIdAt(int row) const;

    /**
     * \brief   Returns the row of the table that shows the database row, or -1 if the table
     *          does not show it.
     * \param   rowId   The database id of the row.
     **/
    int rowOfId(uint32_t rowId) const;

//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:
    /**
     * \brief   Sent after the table took another model and made a new selection model for it.
     **/
    void signalModelChanged();

//////////////////////////////////////////////////////////////////////////
// Protected overrides
//////////////////////////////////////////////////////////////////////////
protected:
    virtual void mousePressEvent(QMouseEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Hidden members
//////////////////////////////////////////////////////////////////////////
private:
    /**
     * \brief   Passes a press on the cell of an extension column to the column.
     * \param   pos     The mouse position, in viewport coordinates.
     **/
    void _pressColumnCell(const QPoint& pos);

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    LogTableView(const LogTableView& /*src*/) = delete;
    LogTableView& operator = (const LogTableView& /*src*/) = delete;
};

#endif  // LUSAN_VIEW_LOG_LOGTABLEVIEW_HPP
