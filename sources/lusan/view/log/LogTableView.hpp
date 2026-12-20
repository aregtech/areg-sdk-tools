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
#include "lusan/view/log/IELogRowLines.hpp"

#include <QList>
#include <QStringList>
#include <QTableView>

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
 *
 *          Extensions may draw lines under a row. The row keeps its own content in its upper
 *          part, and the table draws the lines in the part below it, across all columns.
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
// Lines under a row
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Adds lines that are drawn under the rows. Lines added later are drawn lower.
     *          The table does not own them. Adding the same lines twice does nothing.
     * \param   lines   The lines to add.
     **/
    void addRowLines(IELogRowLines* lines);

    /**
     * \brief   Removes lines added by addRowLines().
     * \param   lines   The lines to remove.
     **/
    void removeRowLines(IELogRowLines* lines);

    /**
     * \brief   Draws the lines again and sends signalRowLinesChanged(), so the owner of the table
     *          measures the rows again. Called when the lines under the rows change.
     **/
    void refreshRowLines();

    /**
     * \brief   Returns the text of all lines under the row, in the order they are drawn.
     * \param   rowId   The database id of the row.
     **/
    QStringList rowLinesText(uint32_t rowId) const;

    /**
     * \brief   Returns true if any lines were added.
     **/
    inline bool hasRowLines() const;

    /**
     * \brief   Returns the added lines, in the order they were added.
     **/
    inline const QList<IELogRowLines*>& rowLines() const;

    /**
     * \brief   Sets the column whose left edge the lines align their text to.
     * \param   logical     The logical index of the column, or -1 for the left edge of the table.
     **/
    void setRowLinesColumn(int logical);

    /**
     * \brief   Returns the height of all lines the extensions want under the row.
     * \param   row     The row of the table.
     **/
    int rowLinesHeight(int row) const;

    /**
     * \brief   Returns the height of the lines drawn under the row now: the wanted height, cut
     *          to what the row height leaves free, so the lines never cover the row content.
     * \param   row     The row of the table.
     **/
    int shownLinesHeight(int row) const;

    /**
     * \brief   Returns the database id of the row, or 0 if it has none.
     * \param   row     The row of the table.
     **/
    uint32_t rowIdAt(int row) const;

    /**
     * \brief   Returns the row of the table that shows the database row, or -1 if the table
     *          does not show it.
     * \param   rowId   The database id of the row.
     **/
    int rowOfId(uint32_t rowId) const;

    /**
     * \brief   Lets the lines under the position add entries to the menu of the row.
     * \param   menu    The menu of the row.
     * \param   pos     The position the menu is opened at, in viewport coordinates.
     **/
    void populateLinesMenu(QMenu& menu, const QPoint& pos);

//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:
    /**
     * \brief   Sent when lines were added or removed, or when their content changed. The rows
     *          on screen must be measured again.
     **/
    void signalRowLinesChanged();

    /**
     * \brief   Sent after the table took another model and made a new selection model for it.
     **/
    void signalModelChanged();

//////////////////////////////////////////////////////////////////////////
// Protected overrides
//////////////////////////////////////////////////////////////////////////
protected:
    virtual void paintEvent(QPaintEvent* event) override;

    virtual void mousePressEvent(QMouseEvent* event) override;

    virtual void mouseDoubleClickEvent(QMouseEvent* event) override;

    virtual bool viewportEvent(QEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Hidden members
//////////////////////////////////////////////////////////////////////////
private:
    /**
     * \brief   Passes a press on the cell of an extension column to the column.
     * \param   pos     The mouse position, in viewport coordinates.
     **/
    void _pressColumnCell(const QPoint& pos);

    /**
     * \brief   Finds the lines under the position.
     * \param   pos         The position, in viewport coordinates.
     * \param[out] rowId    The database id of the row.
     * \param[out] area     The place of the found lines.
     * \return  Returns the found lines, or nullptr if the position is not on lines.
     **/
    IELogRowLines* _linesAt(const QPoint& pos, uint32_t& rowId, IELogRowLines::sArea& area) const;

    /**
     * \brief   Returns the place of the lines under the row, which take the given height.
     **/
    IELogRowLines::sArea _linesArea(int row, int height) const;

    /**
     * \brief   Returns the width from the left edge of the text column to the right edge of the last column.
     **/
    int _linesTextWidth() const;

private:
    QList<IELogRowLines*>   mRowLines;      //!< The lines drawn under the rows, in the order they were added.
    int                     mLinesColumn;   //!< The logical index of the column the lines align their text to.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    LogTableView(const LogTableView& /*src*/) = delete;
    LogTableView& operator = (const LogTableView& /*src*/) = delete;
};

//////////////////////////////////////////////////////////////////////////
// LogTableView inline methods
//////////////////////////////////////////////////////////////////////////

inline bool LogTableView::hasRowLines() const
{
    return (mRowLines.isEmpty() == false);
}

inline const QList<IELogRowLines*>& LogTableView::rowLines() const
{
    return mRowLines;
}

#endif  // LUSAN_VIEW_LOG_LOGTABLEVIEW_HPP
