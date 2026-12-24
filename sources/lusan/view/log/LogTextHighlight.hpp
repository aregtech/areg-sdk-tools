#ifndef LUSAN_VIEW_LOG_LOGTEXTHIGHLIGHT_HPP
#define LUSAN_VIEW_LOG_LOGTEXTHIGHLIGHT_HPP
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
 *  \file        lusan/view/log/LogTextHighlight.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Styling class to highlight search elements.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QStyledItemDelegate>
#include "lusan/model/log/LogSearchModel.hpp"
#include "areg/base/areg_global.h"

#include <QColor>
#include <QIcon>
#include <QList>
#include <QTextLayout>

#include <functional>

/************************************************************************
 * Dependencies
 ************************************************************************/
namespace areg
{
    struct LogEntry;
}

class QFontMetrics;
class QPainter;
class QStyleOptionViewItem;
class QModelIndex;

/**
 * \brief   LogTextHighlight class is a custom item delegate that highlights the search results in the log viewer.
 **/
class LogTextHighlight : public QStyledItemDelegate
{
//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    //!< The zone the delegate owns at the leading end of a row. It is the width of the rail
    //!< column, so the rail and the scope marks never reach a cell that carries text.
    static constexpr int    GutterWidth { 18 };

    //!< Where the scope mark starts inside the gutter, clear of the rail.
    static constexpr int    MarkLeft    {  6 };

    //!< The largest a scope mark is drawn. A short row draws it smaller.
    static constexpr int    MarkSide    { 11 };

    //!< The width of the edge that marks a row the Scope Analyzer currently holds.
    static constexpr int    AnalyzedEdge{ 2 };

    //!< The width of the edge in the colour of the process, in the columns that name the process.
    static constexpr int    SourceEdge  { 4 };

    //!< Returns the colour of a process, or an invalid colour for a process without one.
    using SourceColor = std::function<QColor(ITEM_ID)>;

    //!< How the row of a log is marked.
    struct sRowMarks
    {
        QList<QTextLayout::FormatRange> text;   //!< The marked parts of the message, sorted and without overlaps.
        QColor                          row;    //!< The colour the whole row is tinted with, or an invalid colour.
    };

    //!< Returns the marks of a log. Called for each cell that is drawn, so it must be fast.
    using RowMarker = std::function<const sRowMarks&(const areg::LogEntry&)>;

    LogTextHighlight(const LogSearchModel::sFoundPos& foundPos, QObject* parent = nullptr);
    virtual ~LogTextHighlight() = default;

//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Names the columns whose text is cut at its left end when the column is too
     *          narrow. A clock reading loses its meaning from the left, not from the right.
     * \param   mask    One bit per logical column of the table.
     **/
    inline void setElideLeftColumns(quint32 mask);

    /**
     * \brief   Says whether a long message is broken over several lines, and how many lines
     *          it may take before the rest of it is cut.
     * \param   wrap        True to break a long message over several lines.
     * \param   maxLines    The most lines one row may take.
     **/
    inline void setWordWrap(bool wrap, int maxLines);

    /**
     * \brief   Returns true when a long message is broken over several lines.
     **/
    inline bool isWordWrap(void) const;

    /**
     * \brief   Sets the colours of the processes. The columns that name the process are tinted and
     *          get an edge in its colour. An empty function draws no colours.
     **/
    inline void setSourceColor(const LogTextHighlight::SourceColor& colorOf);

    /**
     * \brief   Sets the marks of the rows. The marked parts of the message are drawn in their own
     *          colours, and a hit of the search is drawn over them. An empty function marks nothing.
     **/
    inline void setRowMarker(const LogTextHighlight::RowMarker& marksOf);

    /**
     * \brief   Returns the height a cell needs to hold its text, in the width it is given.
     * \param   text        The text of the cell.
     * \param   metrics     The metrics of the face the table draws in.
     * \param   width       The width the cell has for its text.
     * \param   maxLines    The most lines the answer may count.
     * \return  The height in pixels, the air of one row included.
     **/
    static int wrappedHeight(const QString& text, const QFontMetrics& metrics, int width, int maxLines);

    /**
     * \brief   Returns the row of the filter a table cell shows, the row the search counts in.
     *          A child row of a log row answers -1.
     **/
    static int filterRowOf(const QModelIndex& index);

    /**
     * \brief   Returns the place of a table cell in the filter, the place the search counts in.
     * \param   index   The cell of the table.
     * \param   child   On output, the child row of the cell under its log row, or -1 on a log row.
     * \return  The row of the filter of the log row, the log row of a child row included.
     **/
    static int searchRowOf(const QModelIndex& index, int& child);

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    void paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const override;

    /**
     * \brief   Fills the drawing options of one cell, and cuts the columns that were named
     *          at their left end.
     **/
    void initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const override;

private:

    /**
     * brief   Draws the priority rail on the leading edge of the row.
     **/
    void _paintPriorityRail(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * brief   Draws the background and the gutter mark of a row the filters hide and the
     *         search brought back.
     **/
    void _paintRevealed(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * brief   Draws the scope enter or exit mark of the row in the gutter, beside the rail.
     **/
    void _paintScopeMark(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * \brief   Draws a flag in the gutter of a row that has markers, in the colour of the most
     *          severe one. Returns true if the flag was drawn; it takes the place of a scope mark.
     **/
    bool _paintMarkerFlag(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * brief   Draws the tint and the leading edge of a row that belongs to the call the
     *         Scope Analyzer currently holds.
     **/
    void _paintAnalyzed(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * brief   Draws the line that opens a calendar day, along the top edge of the row.
     **/
    void _paintDayChange(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * \brief   Returns the colour of the process if the cell names one, or an invalid colour.
     **/
    QColor _sourceColorOf(const QModelIndex& index) const;

    /**
     * \brief   Draws the text of a cell with marked parts, on the ground the table gives the cell.
     * \param   marks   The marked parts, sorted and without overlaps.
     **/
    void _paintMarkedText(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index, const QList<QTextLayout::FormatRange>& marks) const;

    /**
     * \brief   Returns the marks of the log a cell belongs to, or nullptr.
     * \param   isMessage   Set to true if the cell shows the message.
     **/
    const sRowMarks* _rowMarksOf(const QModelIndex& index, bool& isMessage) const;

    /**
     * \brief   Draws the content of one cell in the given place.
     **/
    void _paintCell(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

    /**
     * \brief   Draws the cell of an extension column that draws its cells itself.
     * \return  Returns false if the cell is not such a cell and nothing was drawn.
     **/
    bool _paintColumnCell(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    const LogSearchModel::sFoundPos& mFoundPos;
    QIcon                            mMarkEnter;    //!< The mark of a row that enters a scope.
    QIcon                            mMarkExit;     //!< The mark of a row that leaves a scope.
    quint32                          mElideLeft;    //!< The columns whose text is cut at its left end.
    bool                             mWordWrap;     //!< True while a long message is broken over several lines.
    int                              mMaxLines;     //!< The most lines one row may take while wrapping.
    SourceColor                      mSourceColor;  //!< The colours of the processes, or empty.
    RowMarker                        mRowMarker;    //!< The marks of the rows, or empty.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
    AREG_NOCOPY_NOMOVE(LogTextHighlight);
};

//////////////////////////////////////////////////////////////////////////
// LogTextHighlight inline methods
//////////////////////////////////////////////////////////////////////////

inline void LogTextHighlight::setElideLeftColumns(quint32 mask)
{
    mElideLeft = mask;
}

inline void LogTextHighlight::setWordWrap(bool wrap, int maxLines)
{
    mWordWrap = wrap;
    mMaxLines = qMax(1, maxLines);
}

inline void LogTextHighlight::setSourceColor(const LogTextHighlight::SourceColor& colorOf)
{
    mSourceColor = colorOf;
}

inline void LogTextHighlight::setRowMarker(const LogTextHighlight::RowMarker& marksOf)
{
    mRowMarker = marksOf;
}

inline bool LogTextHighlight::isWordWrap(void) const
{
    return mWordWrap;
}

#endif  // LUSAN_VIEW_LOG_LOGTEXTHIGHLIGHT_HPP
