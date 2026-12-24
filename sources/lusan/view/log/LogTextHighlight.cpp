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
 *  \file        lusan/view/log/LogTextHighlight.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Styling class to highlight search elements.
 *
 ************************************************************************/

#include "lusan/view/log/LogTextHighlight.hpp"

#include "lusan/common/NELogPalette.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/model/log/IELogColumn.hpp"
#include "lusan/model/log/LogFlatRowsModel.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogViewerFilter.hpp"

#include "areg/logging/LoggingDefs.hpp"

#include <QApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPalette>
#include <QFontMetrics>
#include <QTextLayout>
#include <QTextLine>
#include <QTextOption>
#include <QList>

LogTextHighlight::LogTextHighlight(const LogSearchModel::sFoundPos& foundPos, QObject* parent /*= nullptr*/)
    : QStyledItemDelegate(parent)
    , mFoundPos(foundPos)
    , mMarkEnter(NELusanCommon::iconScopeEnter(QSize(LogTextHighlight::MarkSide, LogTextHighlight::MarkSide)))
    , mMarkExit (NELusanCommon::iconScopeExit (QSize(LogTextHighlight::MarkSide, LogTextHighlight::MarkSide)))
    , mElideLeft(0)
    , mWordWrap (false)
    , mMaxLines (4)
    , mSourceColor( )
    , mRowMarker  ( )
{
}

int LogTextHighlight::wrappedHeight(const QString& text, const QFontMetrics& metrics, int width, int maxLines)
{
    const int line{ metrics.lineSpacing() };
    const int air { 4 };
    if (text.isEmpty() || (width <= 0))
        return line + air;

    const QRect box{ metrics.boundingRect(QRect(0, 0, width, 0), Qt::TextFlag::TextWordWrap, text) };
    const int lines{ qBound(1, (box.height() + (line / 2)) / qMax(1, line), qMax(1, maxLines)) };
    return (lines * line) + air;
}

void LogTextHighlight::initStyleOption(QStyleOptionViewItem* option, const QModelIndex& index) const
{
    QStyledItemDelegate::initStyleOption(option, index);

    const int column{ index.column() };
    if ((column >= 0) && (column < 32) && (((mElideLeft >> column) & 1u) != 0u))
    {
        option->textElideMode = Qt::TextElideMode::ElideLeft;
    }

    // A wrapped cell reads from its top edge. Centring it would move the first line down as
    // soon as the row grows, and the eye would lose the column it was following.
    if (mWordWrap && ((option->features & QStyleOptionViewItem::ViewItemFeature::WrapText) != 0))
    {
        option->displayAlignment = (option->displayAlignment & ~Qt::AlignmentFlag::AlignVertical_Mask)
                                 | Qt::AlignmentFlag::AlignTop;
    }
}

void LogTextHighlight::paint(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    bool isMessage{ false };
    const sRowMarks* marks{ _rowMarksOf(index, isMessage) };
    if ((marks != nullptr) && marks->row.isValid())
    {
        painter->fillRect(option.rect, NELogPalette::withOpacity(marks->row, NELogPalette::eLogOpacity::OpacityTint));
    }

    const QColor color{ _sourceColorOf(index) };
    if (color.isValid() == false)
    {
        _paintCell(painter, option, index);
        return;
    }

    // The text starts after the edge, so the edge never covers it.
    QStyleOptionViewItem cell{ option };
    cell.rect.setLeft(option.rect.left() + LogTextHighlight::SourceEdge);
    painter->fillRect(option.rect, NELogPalette::withOpacity(color, NELogPalette::eLogOpacity::OpacityTint));
    _paintCell(painter, cell, index);
    painter->fillRect(QRect(option.rect.topLeft(), QSize(LogTextHighlight::SourceEdge, option.rect.height())), color);
}

QColor LogTextHighlight::_sourceColorOf(const QModelIndex& index) const
{
    if (mSourceColor == nullptr)
        return QColor();

    const QModelIndex source{ LoggingModelBase::toLogModelIndex(index) };
    const LoggingModelBase* model{ LoggingModelBase::isChildRow(source) ? nullptr : qobject_cast<const LoggingModelBase*>(source.model()) };
    const LoggingModelBase::eColumn column{ model != nullptr ? model->fromIndexToColumn(source.column()) : LoggingModelBase::eColumn::LogColumnInvalid };
    if ((column != LoggingModelBase::eColumn::LogColumnSource) && (column != LoggingModelBase::eColumn::LogColumnSourceId))
        return QColor();

    const areg::LogEntry* entry{ model->getLogData(static_cast<uint32_t>(source.row())) };
    return (entry != nullptr ? mSourceColor(entry->logCookie) : QColor());
}

const LogTextHighlight::sRowMarks* LogTextHighlight::_rowMarksOf(const QModelIndex& index, bool& isMessage) const
{
    isMessage = false;
    if (mRowMarker == nullptr)
        return nullptr;

    const QModelIndex source{ LoggingModelBase::toLogModelIndex(index) };
    const LoggingModelBase* model{ LoggingModelBase::isChildRow(source) ? nullptr : qobject_cast<const LoggingModelBase*>(source.model()) };
    const areg::LogEntry* entry{ model != nullptr ? model->getLogData(static_cast<uint32_t>(source.row())) : nullptr };
    if (entry == nullptr)
        return nullptr;

    isMessage = (model->fromIndexToColumn(source.column()) == LoggingModelBase::eColumn::LogColumnMessage);
    return &mRowMarker(*entry);
}

void LogTextHighlight::_paintCell(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    _paintAnalyzed(painter, option, index);
    _paintRevealed(painter, option, index);
    _paintPriorityRail(painter, option, index);
    if (_paintMarkerFlag(painter, option, index) == false)
    {
        _paintScopeMark(painter, option, index);
    }

    _paintDayChange(painter, option, index);
    if (_paintColumnCell(painter, option, index))
        return;

    const QStyleOptionViewItem& cell{ option };
    const int foundColumn = static_cast<int>(mFoundPos.colFound);
    int child{ -1 };
    const int row{ LogTextHighlight::searchRowOf(index, child) };
    const bool isHit{ (static_cast<int>(mFoundPos.rowFound) == row) && (mFoundPos.childFound == child) &&
                      ((foundColumn < 0) || (foundColumn == index.column())) &&
                      (mFoundPos.posStart >= 0) && (mFoundPos.posEnd > mFoundPos.posStart) };

    bool isMessage{ false };
    const sRowMarks* marks{ _rowMarksOf(index, isMessage) };
    if (isMessage && (marks != nullptr) && (marks->text.isEmpty() == false))
    {
        QList<QTextLayout::FormatRange> ranges{ marks->text };
        if (isHit)
        {
            // A later range is drawn over an earlier one.
            QTextLayout::FormatRange hit;
            hit.start  = mFoundPos.posStart;
            hit.length = mFoundPos.posEnd - mFoundPos.posStart;
            hit.format.setBackground(NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHit));
            hit.format.setForeground(NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHitText));
            ranges.append(hit);
        }

        _paintMarkedText(painter, option, index, ranges);
        return;
    }

    if (isHit == false)
    {
        QStyledItemDelegate::paint(painter, cell, index);
        return;
    }
    
    const int start{ mFoundPos.posStart };
    const int end{ mFoundPos.posEnd };
    const QString cellText{ index.data(Qt::DisplayRole).toString() };
    painter->save();

    QTextLayout layout(cellText, option.font);
    QTextOption shape;
    shape.setWrapMode(mWordWrap ? QTextOption::WrapMode::WrapAtWordBoundaryOrAnywhere
                                : QTextOption::WrapMode::NoWrap);
    layout.setTextOption(shape);

    QTextLayout::FormatRange highlightRange;
    highlightRange.start = start;
    highlightRange.length = end - start;
    highlightRange.format.setBackground(NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHit));
    highlightRange.format.setForeground(NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkSearchHitText));
    layout.setFormats(QList<QTextLayout::FormatRange>{ highlightRange });

    const int room{ cell.rect.width() - 4 };
    qreal used{ 0.0 };
    layout.beginLayout();
    for (QTextLine line = layout.createLine(); line.isValid(); line = layout.createLine())
    {
        line.setLineWidth(room);
        line.setPosition(QPointF(0.0, used));
        used += line.height();
        if ((mWordWrap == false) || (used + line.height() > cell.rect.height()))
            break;
    }

    layout.endLayout();
    painter->setFont(cell.font);

    // One line sits in the middle of the row, a wrapped block starts at the top of it.
    const qreal top{ mWordWrap ? static_cast<qreal>(cell.rect.top() + 1)
                               : cell.rect.top() + ((cell.rect.height() - used) / 2.0) + 1.0 };
    layout.draw(painter, QPointF(cell.rect.left() + 2, top));
    painter->restore();
}

void LogTextHighlight::_paintMarkedText(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index, const QList<QTextLayout::FormatRange>& marks) const
{
    QStyleOptionViewItem ground{ option };
    initStyleOption(&ground, index);
    const QStyle* style{ ground.widget != nullptr ? ground.widget->style() : QApplication::style() };
    const int margin{ style->pixelMetric(QStyle::PixelMetric::PM_FocusFrameHMargin, nullptr, ground.widget) + 1 };
    const QRect box{ style->subElementRect(QStyle::SubElement::SE_ItemViewItemText, &ground, ground.widget).adjusted(margin, 0, -margin, 0) };

    // A line break keeps its place in the text, so the marks still fit.
    QString text{ ground.text };
    text.replace(QChar('\n'), QChar(QChar::SpecialCharacter::LineSeparator));
    ground.text.clear();
    ground.features &= ~QStyleOptionViewItem::ViewItemFeature::HasDisplay;
    style->drawControl(QStyle::ControlElement::CE_ItemViewItem, &ground, painter, ground.widget);

    // The lines are broken by the rules of the table: between words, as many as the cell has room for.
    const bool isCentred{ (ground.displayAlignment & Qt::AlignmentFlag::AlignVCenter) != 0 };
    QTextOption shape;
    shape.setWrapMode(mWordWrap ? QTextOption::WrapMode::WordWrap : QTextOption::WrapMode::ManualWrap);
    QTextLayout lines(text, ground.font);
    lines.setTextOption(shape);
    qreal used{ 0.0 };
    int last{ -1 };
    lines.beginLayout();
    for (QTextLine line = lines.createLine(); line.isValid(); line = lines.createLine())
    {
        line.setLineWidth(box.width());
        line.setPosition(QPointF(0.0, used));
        used += line.height();
        if (isCentred && (used + line.height() > box.height()))
        {
            last = (lines.createLine().isValid() ? line.lineNumber() : -1);
            break;
        }
    }

    lines.endLayout();
    const int top{ QStyle::alignedRect(Qt::LayoutDirection::LeftToRight, ground.displayAlignment, lines.boundingRect().size().toSize(), box).top() };
    const QChar separator(QChar::SpecialCharacter::LineSeparator);
    QString result;
    QList<QTextLayout::FormatRange> ranges;
    for (int i = 0; i < lines.lineCount(); ++i)
    {
        const QTextLine line{ lines.lineAt(i) };
        const qreal bottom{ top + line.y() + line.height() };
        const bool isTooWide{ line.naturalTextWidth() > box.width() };

        // A next line that shows less than its half is left out.
        const bool isLast{ (i == last) || ((isTooWide == false) && (i + 1 < lines.lineCount()) &&
                                           (static_cast<int>(bottom + (lines.lineAt(i + 1).height() / 2)) > box.top() + box.height())) };
        QString part{ text.mid(line.textStart(), line.textLength()) };
        int shown{ static_cast<int>(part.length()) };
        if (isTooWide || isLast)
        {
            const QChar ellipsis(0x2026);
            if (isLast)
            {
                part.chop(part.endsWith(separator) ? 1 : 0);
                part += ellipsis;
            }

            part  = ground.fontMetrics.elidedText(part, Qt::TextElideMode::ElideRight, box.width());
            shown = static_cast<int>(part.length()) - (part.endsWith(ellipsis) ? 1 : 0);
        }

        for (const QTextLayout::FormatRange& mark : marks)
        {
            const int from{ qMax(mark.start - line.textStart(), 0) };
            const int to  { qMin(mark.start + mark.length - line.textStart(), shown) };
            if (from < to)
            {
                ranges.append(mark);
                ranges.last().start  = static_cast<int>(result.length()) + from;
                ranges.last().length = to - from;
            }
        }

        result += part;
        if ((isTooWide || isLast) && (i + 1 < lines.lineCount()) && (result.endsWith(separator) == false))
        {
            result += separator;
        }

        if ((bottom >= box.bottom()) || (i == last))
            break;
    }

    // The table breaks the shortened text into lines once more, which can move a line.
    QTextLayout drawn(result, ground.font);
    drawn.setTextOption(shape);
    drawn.setFormats(ranges);
    used = 0.0;
    drawn.beginLayout();
    for (QTextLine line = drawn.createLine(); line.isValid(); line = drawn.createLine())
    {
        line.setLineWidth(box.width());
        line.setPosition(QPointF(0.0, used));
        used += line.height();
    }

    drawn.endLayout();
    const bool isSelected{ (ground.state & QStyle::StateFlag::State_Selected) != 0 };
    painter->save();
    painter->setClipRect(option.rect, Qt::ClipOperation::IntersectClip);
    painter->setPen(ground.palette.color(isSelected ? QPalette::ColorRole::HighlightedText : QPalette::ColorRole::Text));
    drawn.draw(painter, QPointF(box.left(), top));
    painter->restore();
}

int LogTextHighlight::searchRowOf(const QModelIndex& index, int& child)
{
    child = -1;
    const LogFlatRowsModel* flat{ qobject_cast<const LogFlatRowsModel*>(index.model()) };
    if (flat == nullptr)
        return index.row();

    if (flat->isChildRow(index.row()))
    {
        child = flat->mapToSource(flat->index(index.row(), 0)).row();
    }

    return flat->toSourceRow(index.row());
}

int LogTextHighlight::filterRowOf(const QModelIndex& index)
{
    const LogFlatRowsModel* flat{ qobject_cast<const LogFlatRowsModel*>(index.model()) };
    if (flat == nullptr)
        return index.row();

    return (flat->isChildRow(index.row()) ? -1 : flat->toSourceRow(index.row()));
}

bool LogTextHighlight::_paintColumnCell(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (LoggingModelBase::extensionColumnCount() == 0)
        return false;

    const QModelIndex source{ LoggingModelBase::toLogModelIndex(index) };
    if (LoggingModelBase::isChildRow(source))
        return false;

    const LoggingModelBase* model{ qobject_cast<const LoggingModelBase*>(source.model()) };
    const IELogColumn* column{ model != nullptr ? LoggingModelBase::getExtensionColumn(model->fromIndexToColumn(source.column())) : nullptr };
    if ((column == nullptr) || (column->paintsCells() == false))
        return false;

    // The table draws the ground and the selection, the column draws what stands on it.
    QStyleOptionViewItem ground{ option };
    initStyleOption(&ground, index);
    ground.text.clear();
    ground.icon = QIcon();
    ground.features &= ~(QStyleOptionViewItem::ViewItemFeature::HasDisplay | QStyleOptionViewItem::ViewItemFeature::HasDecoration);
    const QStyle* style{ ground.widget != nullptr ? ground.widget->style() : QApplication::style() };
    style->drawControl(QStyle::ControlElement::CE_ItemViewItem, &ground, painter, ground.widget);

    painter->save();
    painter->setClipRect(option.rect, Qt::ClipOperation::IntersectClip);
    column->paintCell(*painter, ground, *model, source.row(), model->getRowId(source.row()));
    painter->restore();
    return true;
}

void LogTextHighlight::_paintRevealed(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (index.data(LogViewerFilter::RevealedRole).toBool() == false)
        return;

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect(option.rect, NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkRevealedRow));

    // The gutter mark rides on the leading column, beside the priority rail, so the row is
    // told apart even where the message is scrolled out of sight.
    if (index.column() == 0)
    {
        const int edge{ 2 };
        painter->fillRect(QRect(option.rect.left(), option.rect.top(), edge, option.rect.height())
                         , NELogPalette::markColor(NELogPalette::eLogMarkRole::MarkRevealedEdge));
    }

    painter->restore();
}

void LogTextHighlight::_paintAnalyzed(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (index.data(LoggingModelBase::AnalyzedRole).toBool() == false)
        return;

    const QColor accent{ QApplication::palette().color(QPalette::ColorRole::Highlight) };

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect(option.rect, NELogPalette::withOpacity(accent, NELogPalette::eLogOpacity::OpacityTint));

    // The edge rides on the leading column only, so the whole call reads as one block
    // with a single line down its side rather than a box around every row.
    if (index.column() == 0)
    {
        painter->fillRect( QRect(option.rect.left(), option.rect.top(), LogTextHighlight::AnalyzedEdge, option.rect.height())
                         , accent);
    }

    painter->restore();
}

void LogTextHighlight::_paintDayChange(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (index.data(LoggingModelBase::DayChangeRole).toBool() == false)
        return;

    const QColor ink{ QApplication::palette().color(QPalette::ColorRole::WindowText) };

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect( QRect(option.rect.left(), option.rect.top(), option.rect.width(), 1)
                     , NELogPalette::withOpacity(ink, NELogPalette::eLogOpacity::OpacityHover));
    painter->restore();
}

void LogTextHighlight::_paintScopeMark(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (index.column() != 0)
        return;

    const QVariant entryData{ index.data(Qt::UserRole) };
    const areg::LogEntry* entry{ entryData.value<const areg::LogEntry*>() };
    if (entry == nullptr)
        return;

    const bool enters{ entry->logMsgType == areg::LogMessageType::ScopeEnter };
    if ((enters == false) && (entry->logMsgType != areg::LogMessageType::ScopeExit))
        return;

    const int side{ qMin(LogTextHighlight::MarkSide, option.rect.height() - 2) };
    if (side <= 0)
        return;

    const QRect box( option.rect.left() + LogTextHighlight::MarkLeft
                   , option.rect.top() + ((option.rect.height() - side) / 2)
                   , side
                   , side);

    painter->save();
    (enters ? mMarkEnter : mMarkExit).paint(painter, box);
    painter->restore();
}

bool LogTextHighlight::_paintMarkerFlag(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    if (index.column() != 0)
        return false;

    const QVariant level{ index.data(LoggingModelBase::MarkerRole) };
    if (level.isValid() == false)
        return false;

    const int side{ qMin(LogTextHighlight::MarkSide, option.rect.height() - 2) };
    if (side <= 0)
        return false;

    const QRectF box( option.rect.left() + LogTextHighlight::MarkLeft
                    , option.rect.top() + ((option.rect.height() - side) / 2)
                    , side
                    , side);
    const QColor color{ NELogPalette::markerColor(static_cast<areg::LogPriority>(level.toInt())) };

    // A pole on the left and a pennant that takes the upper part of the box.
    QPainterPath pennant;
    pennant.moveTo(box.left() + 1.5, box.top());
    pennant.lineTo(box.right(), box.top() + side * 0.3);
    pennant.lineTo(box.left() + 1.5, box.top() + side * 0.6);
    pennant.closeSubpath();

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);
    painter->fillRect(QRectF(box.left(), box.top(), 1.5, side), color);
    painter->fillPath(pennant, color);
    painter->restore();
    return true;
}

void LogTextHighlight::_paintPriorityRail(QPainter* painter, const QStyleOptionViewItem& option, const QModelIndex& index) const
{
    // The rail rides on the leading column, so it survives every column being hidden
    // except the message, and it stays visible when the row is selected.
    if (index.column() != 0)
        return;

    const QVariant entryData{ index.data(Qt::UserRole) };
    const areg::LogEntry* entry{ entryData.value<const areg::LogEntry*>() };
    if (entry == nullptr)
        return;

    const QColor rail{ NELogPalette::railColor(NELogPalette::roleOf(*entry)) };
    if (rail.alpha() == 0)
        return;

    // Error is drawn heavier than Warning, so the two are told apart with the colour removed.
    const bool heavy{ (entry->logMessagePrio == areg::LogPriority::PrioError) ||
                      (entry->logMessagePrio == areg::LogPriority::PrioFatal) };
    const int width { heavy ? 4 : 3 };
    const int inset { 2 };

    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, false);
    painter->fillRect(QRect(option.rect.left() + inset, option.rect.top() + 1, width, option.rect.height() - 2), rail);
    painter->restore();
}
