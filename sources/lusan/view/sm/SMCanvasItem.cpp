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
 *  \file        lusan/view/sm/SMCanvasItem.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM design canvas item base.
 *
 ************************************************************************/

#include "lusan/view/sm/SMCanvasItem.hpp"

#include "lusan/view/sm/NESMDesign.hpp"
#include "lusan/view/sm/SMScene.hpp"

#include <QGraphicsSceneMouseEvent>

SMCanvasItem::SMCanvasItem(uint32_t elementId, QGraphicsItem* parent /*= nullptr*/)
    : QGraphicsItem (parent)
    , mElementId    (elementId)
    , mConnHighlight(eConnHighlight::None)
    , mRunInfo      ( )
{
    setFlag(QGraphicsItem::ItemSendsGeometryChanges, true);
}

void SMCanvasItem::setConnHighlight(eConnHighlight highlight)
{
    if (highlight != mConnHighlight)
    {
        mConnHighlight = highlight;
        update();
    }
}

void SMCanvasItem::setRunInfo(const sRunInfo& info)
{
    if ((info == mRunInfo) == false)
    {
        // The frame and the texts lie outside the box.
        prepareGeometryChange();
        mRunInfo = info;
        update();
    }
}

bool SMCanvasItem::isViewOnly() const
{
    const SMScene* canvas = qobject_cast<const SMScene*>(scene());
    return (canvas != nullptr) && canvas->isViewOnly();
}

double SMCanvasItem::runOpacity() const
{
    switch (mRunInfo.state)
    {
    case eRunState::Idle:       return NESMDesign::RunIdleOpacity;
    case eRunState::Unreached:  return NESMDesign::RunUnreachedOpacity;
    default:                    return 1.0;
    }
}

void SMCanvasItem::updateFromModel()
{
}

void SMCanvasItem::finishInlineEdit()
{
}

SMCanvasItem::~SMCanvasItem()
{
    SMScene* canvas = qobject_cast<SMScene*>(scene());
    if (canvas != nullptr)
    {
        canvas->unregisterCanvasItem(*this);
    }
}

void SMCanvasItem::mousePressEvent(QGraphicsSceneMouseEvent* event)
{
    SMScene* canvas = qobject_cast<SMScene*>(scene());
    if ((canvas != nullptr) && (event->button() == Qt::LeftButton) && flags().testFlag(QGraphicsItem::ItemIsMovable))
    {
        canvas->setDragLeader(*this);
    }

    QGraphicsItem::mousePressEvent(event);
}

QVariant SMCanvasItem::itemChange(GraphicsItemChange change, const QVariant& value)
{
    switch (change)
    {
    case QGraphicsItem::ItemPositionChange:
    {
        SMScene* canvas = qobject_cast<SMScene*>(scene());
        if ((canvas != nullptr) && canvas->isInteractiveSnap())
        {
            return canvas->snapDragPosition(*this, value.toPointF());
        }

        break;
    }

    case QGraphicsItem::ItemSceneChange:
    {
        SMScene* canvas = qobject_cast<SMScene*>(scene());
        if (canvas != nullptr)
        {
            canvas->unregisterCanvasItem(*this);
        }

        break;
    }

    case QGraphicsItem::ItemSceneHasChanged:
    {
        SMScene* canvas = qobject_cast<SMScene*>(scene());
        if (canvas != nullptr)
        {
            canvas->registerCanvasItem(*this);
        }

        break;
    }

    default:
        break;
    }

    return QGraphicsItem::itemChange(change, value);
}
