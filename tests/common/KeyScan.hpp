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
 *  \copyright   (c) 2023-2027 Aregtech (Artak Avetyan).
 *  \file        tests/common/KeyScan.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Finds the keys that more than one command of a window owns. Qt runs none of
 *               the commands of such a key.
 *
 ************************************************************************/
#ifndef LUSAN_TESTS_COMMON_KEYSCAN_HPP
#define LUSAN_TESTS_COMMON_KEYSCAN_HPP

#include <QAbstractButton>
#include <QAction>
#include <QKeyEvent>
#include <QKeySequence>
#include <QMap>
#include <QShortcut>
#include <QStringList>
#include <QWidget>

namespace LusanTest
{
    //!< Returns the commands by their key: those of the whole window, or those of a focused part.
    inline QMap<QString, QStringList> commandsByKey(const QWidget& root, bool ofWindow)
    {
        QMap<QString, QStringList> result;
        const auto isAsked = [ofWindow](Qt::ShortcutContext context) {
                return ofWindow == ((context == Qt::WindowShortcut) || (context == Qt::ApplicationShortcut));
            };

        for (const QAction* action : root.findChildren<QAction*>())
        {
            if (isAsked(action->shortcutContext()) && (action->associatedObjects().isEmpty() == false))
            {
                for (const QKeySequence& key : action->shortcuts())
                {
                    result[key.toString()].append(action->text().remove(QChar('&')));
                }
            }
        }

        for (const QShortcut* shortcut : root.findChildren<QShortcut*>())
        {
            if (isAsked(shortcut->context()))
            {
                result[shortcut->key().toString()].append(QStringLiteral("shortcut of ") + QString::fromLatin1(shortcut->parent()->metaObject()->className()));
            }
        }

        for (const QAbstractButton* button : root.findChildren<QAbstractButton*>())
        {
            // The key of an underlined letter is not a command key.
            const QKeySequence key{ button->shortcut() };
            if (ofWindow && button->isVisible() && (key.isEmpty() == false) && (key != QKeySequence::mnemonic(button->text())))
            {
                result[key.toString()].append(QStringLiteral("button ") + button->toolTip());
            }
        }

        return result;
    }

    //!< Returns one line for each key that several commands of the window own.
    inline QStringList sharedKeys(const QWidget& window)
    {
        QStringList result;
        const QMap<QString, QStringList> commands{ commandsByKey(window, true) };
        for (auto it = commands.cbegin(); it != commands.cend(); ++it)
        {
            if (it.value().size() > 1)
            {
                result.append(it.key() + QStringLiteral(": ") + it.value().join(QStringLiteral(", ")));
            }
        }

        return result;
    }

    //!< Returns the keys of a panel that an enabled command of the window owns too.
    inline QStringList overlappingKeys(const QWidget& window, const QWidget& panel)
    {
        QStringList result;
        const QMap<QString, QStringList> ofPanel{ commandsByKey(panel, false) };
        for (const QAction* action : window.findChildren<QAction*>())
        {
            if (action->isEnabled() && (action->shortcutContext() == Qt::WindowShortcut) && (action->associatedObjects().isEmpty() == false))
            {
                for (const QKeySequence& key : action->shortcuts())
                {
                    if (ofPanel.contains(key.toString()))
                    {
                        result.append(key.toString() + QStringLiteral(": ") + action->text());
                    }
                }
            }
        }

        return result;
    }

    /**
     * \brief   Offers a key to the focused widget the way Qt does, and presses it.
     * \return  True if the widget or a panel around it keeps the key from the commands of the window.
     **/
    inline bool pressKey(QWidget& focused, Qt::Key key, Qt::KeyboardModifiers modifiers)
    {
        QKeyEvent ask(QEvent::ShortcutOverride, key, modifiers);
        ask.ignore();
        QCoreApplication::sendEvent(&focused, &ask);
        if (ask.isAccepted())
        {
            QKeyEvent press(QEvent::KeyPress, key, modifiers);
            QCoreApplication::sendEvent(&focused, &press);
        }

        QCoreApplication::processEvents();
        return ask.isAccepted();
    }
}

#endif  // LUSAN_TESTS_COMMON_KEYSCAN_HPP
