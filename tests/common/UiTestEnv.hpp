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
 *  \file        tests/common/UiTestEnv.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The environment a widget test runs in. Header only, so a target adds it
 *               by including it and nothing else.
 *
 ************************************************************************/
#ifndef LUSAN_TESTS_COMMON_UITESTENV_HPP
#define LUSAN_TESTS_COMMON_UITESTENV_HPP

#include <QApplication>
#include <QByteArray>
#include <QDir>
#include <QElapsedTimer>
#include <QFontMetrics>
#include <QImage>
#include <QSize>
#include <QString>
#include <QThread>
#include <QTimer>
#include <QWidget>

#include <cstdio>
#include <functional>

#ifdef Q_OS_WIN
    #include <crtdbg.h>
    #include <cstdlib>
#endif  // Q_OS_WIN

namespace LusanTest
{
    /**
     * \brief   Stops a failed assertion from waiting for a person.
     *
     *          A debug build answers a failed Q_ASSERT with a modal dialog. Nobody is
     *          there to close it in a headless run, so the harness hangs instead of
     *          reporting. This makes the process die at once and carry the failure out
     *          in its exit code.
     **/
    inline void silenceAbortDialog(void)
    {
#ifdef Q_OS_WIN
        _set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
        _CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
        _CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
        _CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);
#endif  // Q_OS_WIN
    }

    /**
     * \brief   Prepares the platform a widget test draws on. Call before QApplication.
     *
     *          Chooses the offscreen platform unless the caller named one, and gives that
     *          platform a font directory. The offscreen plugin carries no font database of
     *          its own on Windows: with nothing to read it draws every character as an
     *          empty box, and a saved picture cannot be read by anyone.
     *
     * \note    Call it before the QApplication is constructed. Afterwards the platform
     *          plugin is already chosen and the font database is already built.
     **/
    inline void prepareUiEnvironment(void)
    {
        if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        {
            qputenv("QT_QPA_PLATFORM", "offscreen");
        }

#ifdef Q_OS_WIN
        if (qEnvironmentVariableIsEmpty("QT_QPA_FONTDIR"))
        {
            const QString root{ qEnvironmentVariable("SystemRoot", QStringLiteral("C:/Windows")) };
            const QString fonts{ QDir::fromNativeSeparators(root) + QStringLiteral("/Fonts") };
            if (QDir(fonts).exists())
            {
                qputenv("QT_QPA_FONTDIR", fonts.toLocal8Bit());
            }
        }
#endif  // Q_OS_WIN

        silenceAbortDialog();
    }

    /**
     * \brief   Returns the size with room for the same content when the text is larger. The given
     *          size is meant for a text line of 16 units. A smaller text keeps the size.
     * \param   width   The width for the usual text.
     * \param   height  The height for the usual text.
     **/
    inline QSize roomFor(int width, int height)
    {
        const int line{ qMax(16, QFontMetrics(QApplication::font()).lineSpacing()) };
        return QSize((width * line) / 16, (height * line) / 16);
    }

    /**
     * \brief   Returns the picture of a widget where one pixel is one unit of the widget, on a screen
     *          of any scale. A place in the widget is the same place in the picture.
     * \param   widget  The widget to draw.
     **/
    inline QImage pictureOf(QWidget& widget)
    {
        // Applies the pending layout, as a grab does.
        (void)widget.grab(QRect(0, 0, 1, 1));
        QImage result(widget.size(), QImage::Format::Format_ARGB32_Premultiplied);
        result.fill(Qt::GlobalColor::transparent);
        widget.render(&result);
        return result;
    }

    //!< A wait this long is a hang, on a machine of any speed.
    constexpr int   HangMs  { 300000 };

    /**
     * \brief   Runs the event loop until the condition holds. The speed of the machine does not
     *          matter: the wait ends with the condition, and only a hang makes it fail.
     * \param   done    The condition to wait for.
     * \param   hangMs  The time after which the condition is taken as never coming.
     * \return  True if the condition holds.
     **/
    inline bool waitFor(const std::function<bool()>& done, int hangMs = HangMs)
    {
        QElapsedTimer timer;
        timer.start();
        while (done() == false)
        {
            if (timer.elapsed() > hangMs)
                return false;

            QApplication::processEvents(QEventLoop::AllEvents, 20);
            QThread::msleep(10);
        }

        return true;
    }

    /**
     * \brief   Lets the timers of the application that are due within the given time fire, and
     *          handles what they start. It waits for a timer of its own that is due after them, so
     *          the order of the timers decides and not the speed of the machine.
     * \param   ms      The longest delay of the timers to let fire, in milliseconds.
     **/
    inline void letPass(int ms)
    {
        bool passed{ false };
        QTimer last;
        last.setSingleShot(true);
        QObject::connect(&last, &QTimer::timeout, &last, [&passed]() { passed = true; });
        last.start(ms);
        while (passed == false)
        {
            QApplication::processEvents(QEventLoop::AllEvents, 20);
            QThread::msleep(1);
        }

        // On a busy machine several timers are overdue at once, and one may start the next.
        for (int round = 0; round < 5; ++round)
        {
            QApplication::sendPostedEvents();
            QApplication::processEvents();
        }
    }
}

#endif  // LUSAN_TESTS_COMMON_UITESTENV_HPP
