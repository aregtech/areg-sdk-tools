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
#include <QItemSelectionModel>
#include <QList>
#include <QMouseEvent>
#include <QScrollBar>

LogTableView::LogTableView(QWidget* parent /*= nullptr*/)
    : QTableView    (parent)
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

uint32_t LogTableView::rowIdAt(int row) const
{
    const QAbstractItemModel* data{ model() };
    if ((data == nullptr) || (row < 0) || (row >= data->rowCount(rootIndex())))
        return 0u;

    return data->index(row, 0, rootIndex()).data(LoggingModelBase::RowIdRole).toUInt();
}

uint32_t LogTableView::childIdAt(int row) const
{
    const QAbstractItemModel* data{ model() };
    if ((data == nullptr) || (row < 0) || (row >= data->rowCount(rootIndex())))
        return 0u;

    return data->index(row, 0, rootIndex()).data(LoggingModelBase::ChildIdRole).toUInt();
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

void LogTableView::mousePressEvent(QMouseEvent* event)
{
    QTableView::mousePressEvent(event);
    if (event->button() == Qt::MouseButton::LeftButton)
    {
        _pressColumnCell(event->position().toPoint());
    }
}

void LogTableView::_pressColumnCell(const QPoint& pos)
{
    if (LoggingModelBase::extensionColumnCount() == 0)
        return;

    const QModelIndex index{ indexAt(pos) };
    const QModelIndex source{ LoggingModelBase::toLogModelIndex(index) };
    const LoggingModelBase* model{ qobject_cast<const LoggingModelBase*>(source.model()) };
    IELogColumn* column{ (model != nullptr) && (LoggingModelBase::isChildRow(source) == false) ? LoggingModelBase::getExtensionColumn(model->fromIndexToColumn(source.column())) : nullptr };
    if (column == nullptr)
        return;

    const QRect cell{ visualRect(index) };
    if (cell.contains(pos) && column->cellPressed(*model, source.row(), model->getRowId(source.row()), pos, cell))
    {
        viewport()->update(cell);
    }
}
