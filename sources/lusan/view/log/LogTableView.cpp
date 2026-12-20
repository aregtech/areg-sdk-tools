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
 *  \file        lusan/view/log/LogTableView.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the table that draws the log rows.
 *
 ************************************************************************/

#include "lusan/view/log/LogTableView.hpp"
#include "lusan/model/log/IELogColumn.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"

#include <QAbstractProxyModel>
#include <QHeaderView>
#include <QHelpEvent>
#include <QItemSelectionModel>
#include <QMouseEvent>
#include <QPainter>
#include <QPaintEvent>
#include <QScrollBar>
#include <QToolTip>

LogTableView::LogTableView(QWidget* parent /*= nullptr*/)
    : QTableView    (parent)
    , mRowLines     ( )
    , mLinesColumn  (-1)
{
}

void LogTableView::scrollTo(const QModelIndex& index, ScrollHint hint /*= EnsureVisible*/)
{
    QScrollBar* bar{ horizontalScrollBar() };
    const int position{ bar != nullptr ? bar->value() : 0 };

    // Lays out the rows the model has just added, so the scroll range is current.
    executeDelayedItemsLayout();
    QTableView::scrollTo(index, hint);
    if ((bar != nullptr) && (bar->value() != position))
    {
        bar->setValue(position);
    }
}

void LogTableView::setModel(QAbstractItemModel* model)
{
    const QItemSelectionModel* before{ selectionModel() };
    QTableView::setModel(model);
    if (selectionModel() != before)
    {
        emit signalModelChanged();
    }
}

void LogTableView::addRowLines(IELogRowLines* lines)
{
    if ((lines != nullptr) && (mRowLines.contains(lines) == false))
    {
        mRowLines.append(lines);
        refreshRowLines();
    }
}

void LogTableView::removeRowLines(IELogRowLines* lines)
{
    if (mRowLines.removeAll(lines) > 0)
    {
        refreshRowLines();
    }
}

void LogTableView::refreshRowLines()
{
    viewport()->update();
    emit signalRowLinesChanged();
}

QStringList LogTableView::rowLinesText(uint32_t rowId) const
{
    QStringList result;
    for (const IELogRowLines* lines : mRowLines)
    {
        result.append(lines->rowLinesText(rowId));
    }

    return result;
}

void LogTableView::setRowLinesColumn(int logical)
{
    if (mLinesColumn != logical)
    {
        mLinesColumn = logical;
        viewport()->update();
    }
}

int LogTableView::rowLinesHeight(int row) const
{
    if (mRowLines.isEmpty())
        return 0;

    const uint32_t rowId{ rowIdAt(row) };
    if (rowId == 0u)
        return 0;

    const int width{ _linesTextWidth() };
    int result{ 0 };
    for (const IELogRowLines* lines : mRowLines)
    {
        result += qMax(0, lines->rowLinesHeight(rowId, width));
    }

    return result;
}

int LogTableView::shownLinesHeight(int row) const
{
    const int wanted{ rowLinesHeight(row) };
    if (wanted <= 0)
        return 0;

    const int room{ rowHeight(row) - verticalHeader()->minimumSectionSize() };
    return qBound(0, wanted, room);
}

uint32_t LogTableView::rowIdAt(int row) const
{
    const QAbstractItemModel* data{ model() };
    if ((data == nullptr) || (row < 0) || (row >= data->rowCount(rootIndex())))
        return 0u;

    return data->index(row, 0, rootIndex()).data(LoggingModelBase::RowIdRole).toUInt();
}

int LogTableView::rowOfId(uint32_t rowId) const
{
    QList<const QAbstractProxyModel*> proxies;
    const QAbstractItemModel* data{ model() };
    for (const QAbstractProxyModel* proxy = qobject_cast<const QAbstractProxyModel*>(data); proxy != nullptr; proxy = qobject_cast<const QAbstractProxyModel*>(data))
    {
        proxies.prepend(proxy);
        data = proxy->sourceModel();
    }

    const LoggingModelBase* logs{ qobject_cast<const LoggingModelBase*>(data) };
    const int source{ (logs != nullptr) && (rowId != 0u) ? logs->findRowOfId(rowId) : -1 };
    if (source < 0)
        return -1;

    QModelIndex index{ logs->index(source, 0) };
    for (const QAbstractProxyModel* proxy : proxies)
    {
        index = proxy->mapFromSource(index);
    }

    return (index.isValid() ? index.row() : -1);
}

void LogTableView::paintEvent(QPaintEvent* event)
{
    QTableView::paintEvent(event);
    if (mRowLines.isEmpty() || (model() == nullptr))
        return;

    const QRect dirty{ event->rect() };
    const int rows{ model()->rowCount(rootIndex()) };
    int row{ rowAt(dirty.top()) };
    if (row < 0)
        return;

    QPainter painter(viewport());
    const int width{ _linesTextWidth() };
    for ( ; (row < rows) && (rowViewportPosition(row) <= dirty.bottom()); ++row)
    {
        const int shown{ isRowHidden(row) ? 0 : shownLinesHeight(row) };
        if (shown <= 0)
            continue;

        const uint32_t rowId{ rowIdAt(row) };
        const IELogRowLines::sArea whole{ _linesArea(row, shown) };
        const int end{ whole.rect.bottom() + 1 };
        int top{ whole.rect.top() };
        for (const IELogRowLines* lines : mRowLines)
        {
            const int height{ qMin(qMax(0, lines->rowLinesHeight(rowId, width)), end - top) };
            if (height <= 0)
                continue;

            IELogRowLines::sArea area{ whole };
            area.rect.setTop(top);
            area.rect.setHeight(height);
            painter.save();
            painter.setClipRect(area.rect.intersected(dirty));
            lines->paintRowLines(painter, rowId, area);
            painter.restore();
            top += height;
        }
    }
}

void LogTableView::mousePressEvent(QMouseEvent* event)
{
    QTableView::mousePressEvent(event);
    if (event->button() != Qt::MouseButton::LeftButton)
        return;

    const QPoint pos{ event->position().toPoint() };
    if (mRowLines.isEmpty() == false)
    {
        uint32_t rowId{ 0u };
        IELogRowLines::sArea area;
        IELogRowLines* lines{ _linesAt(pos, rowId, area) };
        if (lines != nullptr)
        {
            if (lines->rowLinesPressed(rowId, pos, area))
            {
                viewport()->update(area.rect);
            }

            return;
        }
    }

    _pressColumnCell(pos);
}

void LogTableView::_pressColumnCell(const QPoint& pos)
{
    if (LoggingModelBase::extensionColumnCount() == 0)
        return;

    const QModelIndex index{ indexAt(pos) };
    const QModelIndex source{ LoggingModelBase::toLogModelIndex(index) };
    const LoggingModelBase* model{ qobject_cast<const LoggingModelBase*>(source.model()) };
    IELogColumn* column{ model != nullptr ? LoggingModelBase::getExtensionColumn(model->fromIndexToColumn(source.column())) : nullptr };
    if (column == nullptr)
        return;

    QRect cell{ visualRect(index) };
    cell.setHeight(cell.height() - shownLinesHeight(index.row()));
    if (cell.contains(pos) && column->cellPressed(*model, source.row(), model->getRowId(source.row()), pos, cell))
    {
        viewport()->update(cell);
    }
}

void LogTableView::mouseDoubleClickEvent(QMouseEvent* event)
{
    if ((event->button() == Qt::MouseButton::LeftButton) && (mRowLines.isEmpty() == false))
    {
        const QPoint pos{ event->position().toPoint() };
        uint32_t rowId{ 0u };
        IELogRowLines::sArea area;
        IELogRowLines* lines{ _linesAt(pos, rowId, area) };
        if ((lines != nullptr) && lines->rowLinesDoubleClicked(rowId, pos, area))
        {
            event->accept();
            viewport()->update(area.rect);
            return;
        }
    }

    QTableView::mouseDoubleClickEvent(event);
}

bool LogTableView::viewportEvent(QEvent* event)
{
    if ((event->type() == QEvent::Type::ToolTip) && (mRowLines.isEmpty() == false))
    {
        const QHelpEvent* help{ static_cast<const QHelpEvent*>(event) };
        uint32_t rowId{ 0u };
        IELogRowLines::sArea area;
        const IELogRowLines* lines{ _linesAt(help->pos(), rowId, area) };
        if (lines != nullptr)
        {
            const QString tip{ lines->rowLinesToolTip(rowId, help->pos(), area) };
            if (tip.isEmpty())
            {
                QToolTip::hideText();
            }
            else
            {
                QToolTip::showText(help->globalPos(), tip, viewport(), area.rect);
            }

            return true;
        }
    }

    return QTableView::viewportEvent(event);
}

void LogTableView::populateLinesMenu(QMenu& menu, const QPoint& pos)
{
    if (mRowLines.isEmpty())
        return;

    uint32_t rowId{ 0u };
    IELogRowLines::sArea area;
    IELogRowLines* lines{ _linesAt(pos, rowId, area) };
    if (lines != nullptr)
    {
        lines->populateRowLinesMenu(menu, rowId, pos, area);
    }
}

IELogRowLines* LogTableView::_linesAt(const QPoint& pos, uint32_t& rowId, IELogRowLines::sArea& area) const
{
    const int row{ rowAt(pos.y()) };
    const int shown{ row >= 0 ? shownLinesHeight(row) : 0 };
    if (shown <= 0)
        return nullptr;

    const IELogRowLines::sArea whole{ _linesArea(row, shown) };
    if (whole.rect.contains(pos) == false)
        return nullptr;

    rowId = rowIdAt(row);
    const int width{ _linesTextWidth() };
    const int end{ whole.rect.bottom() + 1 };
    int top{ whole.rect.top() };
    for (IELogRowLines* lines : mRowLines)
    {
        const int height{ qMin(qMax(0, lines->rowLinesHeight(rowId, width)), end - top) };
        if ((height > 0) && (pos.y() < top + height))
        {
            area = whole;
            area.rect.setTop(top);
            area.rect.setHeight(height);
            return lines;
        }

        top += qMax(0, height);
    }

    return nullptr;
}

IELogRowLines::sArea LogTableView::_linesArea(int row, int height) const
{
    const int left{ -horizontalOffset() };
    const int bottom{ rowViewportPosition(row) + rowHeight(row) };
    const bool aligned{ (mLinesColumn >= 0) && (isColumnHidden(mLinesColumn) == false) };
    const QItemSelectionModel* selection{ selectionModel() };

    IELogRowLines::sArea area;
    area.rect       = QRect(left, bottom - height, horizontalHeader()->length(), height);
    area.textLeft   = aligned ? columnViewportPosition(mLinesColumn) : left;
    area.selected   = (selection != nullptr) && selection->isRowSelected(row, rootIndex());
    return area;
}

int LogTableView::_linesTextWidth() const
{
    const QHeaderView* header{ horizontalHeader() };
    const bool aligned{ (mLinesColumn >= 0) && (isColumnHidden(mLinesColumn) == false) };
    const int left{ aligned ? header->sectionPosition(mLinesColumn) : 0 };
    return qMax(0, header->length() - left);
}
