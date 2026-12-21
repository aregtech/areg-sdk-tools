#ifndef LUSAN_VIEW_COMMON_MDIAREA_HPP
#define LUSAN_VIEW_COMMON_MDIAREA_HPP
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
 *  \file        lusan/view/common/MdiArea.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, MDI Area.
 *
 ************************************************************************/

#include <QList>
#include <QMdiArea>
#include <QPointer>
#include <QWidget>

class QEvent;
class QMdiSubWindow;
class QResizeEvent;

/**
 * \brief   The editor area the document windows live in.
 *
 *          Takes its background from the active palette and re-takes it whenever the
 *          palette changes, so the area follows a theme switch. Remembers the order the
 *          windows were activated in: closing the active window activates the one active
 *          before it, closing any other window keeps the active one.
 *
 *          Its minimum height is the tallest minimum of its windows plus the tab bar of the
 *          windows, so a layout that respects it keeps the page tabs of every window in sight.
 **/
class MdiArea : public QMdiArea
{
    Q_OBJECT
public:
    MdiArea(QWidget * parent = nullptr);

    /**
     * \brief   Returns the size the tallest window needs, with the tab bar of the windows and
     *          the frame of the area added.
     **/
    virtual QSize minimumSizeHint(void) const override;

signals:
    /**
     * \brief   Triggered once per pass of the event loop after the minimum size, the size or
     *          the style of the area may have changed.
     **/
    void signalMinimumChanged(void);

protected:
    /**
     * \brief   Re-takes the background brush when the palette changes.
     **/
    virtual void changeEvent(QEvent* event) override;

    /**
     * \brief   Activates the most recently activated remaining window when a window is removed.
     **/
    virtual bool viewportEvent(QEvent* event) override;

    /**
     * \brief   Announces the new size, so the minimum of the place holding the area is checked.
     **/
    virtual void resizeEvent(QResizeEvent* event) override;

private:
    //!< Reads the background brush out of the palette in force.
    inline void applyThemeBackground(void);

    //!< Moves the activated window to the end of the activation order.
    void onSubWindowActivated(QMdiSubWindow* window);

    //!< Triggers signalMinimumChanged on the next pass of the event loop, once.
    void queueMinimumCheck(void);

private:
    QList<QPointer<QMdiSubWindow>>  mActivationOrder;   //!< Windows from the least to the most recently activated.
    bool                            mMinimumQueued;     //!< True while signalMinimumChanged is queued.
};

#endif // LUSAN_VIEW_COMMON_MDIAREA_HPP
