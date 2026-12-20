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
 *  \file        tests/common/MenuTestEnv.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Opens the context menu of a table row and reads or chooses its entries the
 *               way a reader does. Header only.
 *
 ************************************************************************/
#ifndef LUSAN_TESTS_COMMON_MENUTESTENV_HPP
#define LUSAN_TESTS_COMMON_MENUTESTENV_HPP

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QKeyEvent>
#include <QList>
#include <QMenu>
#include <QString>
#include <QStringList>
#include <QTableView>
#include <QTimer>

#include <functional>

namespace LusanTest
{
    //!< Tells whether an entry is the one looked for.
    using MenuMatch = std::function<bool(const QAction&)>;

    //!< Returns true if the action is in a menu whose title starts with the given text.
    inline bool inMenu(const QAction& action, const QString& title)
    {
        for (const QObject* owner : action.associatedObjects())
        {
            const QMenu* menu{ qobject_cast<const QMenu*>(owner) };
            if ((menu != nullptr) && menu->title().startsWith(title))
                return true;
        }

        return false;
    }

    //!< Collects the entries that lead from the menu to the first entry that matches, that entry last.
    inline bool findMenuRoute(const QMenu& menu, const MenuMatch& match, QList<QAction*>& route)
    {
        for (QAction* action : menu.actions())
        {
            route.append(action);
            if (match(*action) || ((action->menu() != nullptr) && findMenuRoute(*action->menu(), match, route)))
                return true;

            route.removeLast();
        }

        return false;
    }

    //!< Opens the context menu of a row of the table, lets `look` read the menu, and closes it.
    inline void openRowMenu(QTableView& table, int row, const std::function<void(QMenu&)>& look)
    {
        QTimer::singleShot(0, &table, [&look]() {
                QMenu* menu{ qobject_cast<QMenu*>(QApplication::activePopupWidget()) };
                if (menu != nullptr)
                {
                    look(*menu);
                    if (menu->isVisible())
                        menu->close();
                }
            });

        const QPoint where{ table.visualRect(table.model()->index(row, 0)).center() };
        QContextMenuEvent ask(QContextMenuEvent::Reason::Mouse, where, table.viewport()->mapToGlobal(where));
        QApplication::sendEvent(table.viewport(), &ask);
        QApplication::processEvents();
    }

    //!< Returns the entries of the context menu of a row of the table, a separator as "|".
    inline QStringList rowMenuEntries(QTableView& table, int row)
    {
        QStringList entries;
        openRowMenu(table, row, [&entries](QMenu& menu) {
                for (const QAction* action : menu.actions())
                {
                    entries.append(action->isSeparator() ? QStringLiteral("|") : action->text());
                }
            });

        return entries;
    }

    //!< Opens the context menu of a row of the table and chooses the first entry that matches,
    //!< with the keys. `look` may read the menu first. Returns false if no entry matches.
    inline bool chooseInRowMenu(QTableView& table, int row, const MenuMatch& match, const std::function<void(const QMenu&)>& look = { })
    {
        bool chosen{ false };
        openRowMenu(table, row, [&chosen, &match, &look](QMenu& menu) {
                if (look)
                    look(menu);

                QList<QAction*> route;
                if (findMenuRoute(menu, match, route) == false)
                    return;

                QMenu* level{ &menu };
                for (int i = 0; (i < route.size()) && (level != nullptr); ++i)
                {
                    level->setActiveAction(route[i]);
                    QKeyEvent key(QEvent::Type::KeyPress, (i + 1 == route.size()) ? Qt::Key_Return : Qt::Key_Right, Qt::KeyboardModifier::NoModifier);
                    QApplication::sendEvent(level, &key);
                    QApplication::processEvents();
                    level = route[i]->menu();
                }

                chosen = true;
            });

        return chosen;
    }
}

#endif  // LUSAN_TESTS_COMMON_MENUTESTENV_HPP
