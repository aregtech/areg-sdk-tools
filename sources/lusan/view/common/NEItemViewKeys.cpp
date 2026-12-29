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
 *  \file        lusan/view/common/NEItemViewKeys.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the keys of the lists and trees.
 *
 ************************************************************************/

#include "lusan/view/common/NEItemViewKeys.hpp"

#include <QAbstractItemView>
#include <QKeyEvent>

namespace
{
    //!< Handles the keys before the view does, because macOS gives Enter and F2 another meaning.
    class ItemViewKeys : public QObject
    {
    public:
        explicit ItemViewKeys(QAbstractItemView& view)
            : QObject   (&view)
            , mView     (view)
        {
            view.installEventFilter(this);
        }

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            // Without the focus the key comes from an open editor inside the view.
            const QModelIndex current{ mView.currentIndex() };
            if ((event->type() != QEvent::KeyPress) || (mView.hasFocus() == false) || (current.isValid() == false))
                return QObject::eventFilter(watched, event);

            const QKeyEvent* key{ static_cast<const QKeyEvent*>(event) };
            if ((key->modifiers() & ~Qt::KeypadModifier) != Qt::NoModifier)
                return QObject::eventFilter(watched, event);

            if ((key->key() == Qt::Key_Return) || (key->key() == Qt::Key_Enter))
            {
                // The parent still gets the key, as it does from a view.
                event->ignore();
                emit mView.activated(current);
                return true;
            }

            if ((key->key() == Qt::Key_F2) && mView.editTriggers().testFlag(QAbstractItemView::EditKeyPressed)
                && current.flags().testFlag(Qt::ItemIsEditable))
            {
                event->accept();
                mView.edit(current);
                return true;
            }

            return QObject::eventFilter(watched, event);
        }

    private:
        QAbstractItemView&  mView;  //!< The view with the keys.
    };
}

void NEItemViewKeys::install(QAbstractItemView& view)
{
    new ItemViewKeys(view);
}
