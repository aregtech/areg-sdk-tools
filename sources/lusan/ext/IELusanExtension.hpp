#ifndef LUSAN_EXT_IELUSANEXTENSION_HPP
#define LUSAN_EXT_IELUSANEXTENSION_HPP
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
 *  \file        lusan/ext/IELusanExtension.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan extensions, the interface of an extension of the application.
 *
 ************************************************************************/

#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/ext/NELusanExt.hpp"

#include <QList>
#include <QString>
#include <QStringList>

class IELogColumn;
class LogFilterBase;
class LogViewerBase;
class LusanApplication;
class MdiMainWindow;
class OutputDock;
class QDialog;
class QMenu;
class QSettings;
class QStatusBar;
class QToolBar;
class QWidget;

/**
 * \class   IELusanExtension
 * \brief   An extension of the application. It adds entries to the anchors of the main window,
 *          pages to the settings dialog and rules to the style sheet. Every method has an
 *          empty default, so an extension overrides only what it uses.
 *          An extension is registered once with LUSAN_REGISTER_EXTENSION.
 **/
class IELusanExtension
{
public:
    IELusanExtension() = default;

    virtual ~IELusanExtension() = default;

    /**
     * \brief   Returns the name of the extension. It also names the settings group of the
     *          extension, so it must be unique and must not change between versions.
     **/
    virtual QString name() const = 0;

    /**
     * \brief   Returns the order of the extension. Extensions with a lower value are called first.
     **/
    virtual int priority() const
    {
        return 0;
    }

    /**
     * \brief   Called once before the first window is created.
     * \param   app     The application object.
     * \return  Returns true if the extension takes part. If false, no other method is called.
     **/
    virtual bool initialize(LusanApplication& /*app*/)
    {
        return true;
    }

    /**
     * \brief   Called once after the last window is closed.
     **/
    virtual void shutdown()
    {
    }

    /**
     * \brief   Adds entries to a menu at the anchor. The entries are appended to the menu.
     * \param   anchor      The place in the main window.
     * \param   menu        The menu to add entries to.
     * \param   mainWindow  The main window that owns the menu.
     * \note    The Design menu is rebuilt each time it opens, and the actions parented to it are
     *          deleted with the next rebuild.
     **/
    virtual void populateMenu(NELusanExt::eAnchor /*anchor*/, QMenu& /*menu*/, MdiMainWindow& /*mainWindow*/)
    {
    }

    /**
     * \brief   Adds buttons to a toolbar at the anchor. The buttons are appended to the toolbar.
     * \param   anchor      The place in the main window.
     * \param   toolBar     The toolbar to add buttons to.
     * \param   mainWindow  The main window that owns the toolbar.
     **/
    virtual void populateToolBar(NELusanExt::eAnchor /*anchor*/, QToolBar& /*toolBar*/, MdiMainWindow& /*mainWindow*/)
    {
    }

    /**
     * \brief   Adds widgets to the status bar at the anchor.
     * \param   anchor      The place in the main window.
     * \param   statusBar   The status bar of the main window.
     * \param   mainWindow  The main window that owns the status bar.
     **/
    virtual void populateStatusBar(NELusanExt::eAnchor /*anchor*/, QStatusBar& /*statusBar*/, MdiMainWindow& /*mainWindow*/)
    {
    }

    /**
     * \brief   Called once for each log window, live or offline, right after it is created and
     *          before a log is opened in it. Objects made for the window should be its children,
     *          so they are destroyed with it.
     * \param   viewer      The log window.
     * \param   mainWindow  The main window that holds the log window.
     **/
    virtual void attachLogViewer(LogViewerBase& /*viewer*/, MdiMainWindow& /*mainWindow*/)
    {
    }

    /**
     * \brief   Adds entries to the menu of a log row, in a section after the entries that act on
     *          the row. The menu is built each time it opens.
     * \param   menu    The menu to add entries to.
     * \param   row     The row the menu is opened on.
     **/
    virtual void populateLogRowMenu(QMenu& /*menu*/, const NELusanExt::sLogRow& /*row*/)
    {
    }

    /**
     * \brief   Adds entries to the menu of the state machine diagram in the editor, in a section
     *          before the entries of the view. The menu is built each time it opens.
     * \param   menu    The menu to add entries to.
     * \param   place   The document and what the menu is opened on.
     **/
    virtual void populateCanvasMenu(QMenu& /*menu*/, const NELusanExt::sCanvasPlace& /*place*/)
    {
    }

    /**
     * \brief   Returns true if the extension shows the markers of a log file itself. The log
     *          windows then neither read the markers nor draw their own marks.
     **/
    virtual bool showsLogMarkers() const
    {
        return false;
    }

    /**
     * \brief   Returns the pages the extension adds to the Output Window, as tabs after the tabs
     *          of the application. Called once for each main window; a page is deleted with it.
     * \param   dock        The content of the Output Window. Every page must be created with it
     *                      as the parent.
     * \param   mainWindow  The main window that holds the Output Window.
     **/
    virtual QList<NELusanExt::sOutputPage> outputPages(OutputDock& /*dock*/, MdiMainWindow& /*mainWindow*/)
    {
        return QList<NELusanExt::sOutputPage>();
    }

    /**
     * \brief   Returns the columns the extension adds to the log tables. Called once, right
     *          after `initialize` returns true. The columns must live until `shutdown`.
     **/
    virtual QList<IELogColumn*> logColumns()
    {
        return QList<IELogColumn*>();
    }

    /**
     * \brief   Returns the filter panel of the Duration column, or nullptr to keep the panel of
     *          the application. Called once for each log table.
     * \param   parent  The widget the panel must be created with as the parent.
     **/
    virtual LogFilterBase* createDurationFilter(QWidget& /*parent*/)
    {
        return nullptr;
    }

    /**
     * \brief   Returns the test of the logs for the text of the Duration filter, or an empty
     *          function to let the application read the text as the shortest duration.
     * \param   text    The text of the filter, never empty.
     **/
    virtual NELusanExt::LogTest durationFilterTest(const QString& /*text*/) const
    {
        return NELusanExt::LogTest();
    }

    /**
     * \brief   Returns the pages the extension adds to the settings dialog. The pages are
     *          listed after the pages of the application.
     * \param   dialog  The settings dialog. Every page must be created with it as the parent.
     **/
    virtual QList<NELusanExt::sOptionPage> optionPages(QDialog& /*dialog*/)
    {
        return QList<NELusanExt::sOptionPage>();
    }

    /**
     * \brief   Returns the style sheet rules appended to the style sheet of the theme.
     * \param   theme   The theme being applied.
     **/
    virtual QString themeOverlay(OptionsManager::eAppTheme /*theme*/) const
    {
        return QString();
    }

    /**
     * \brief   Returns the product name with its edition, shown in the window title and in the
     *          About box. An empty string keeps the name of the application.
     **/
    virtual QString editionInfo() const
    {
        return QString();
    }

    /**
     * \brief   Returns the lines the About box shows below the build information, such as the
     *          version of the extension. Each line is plain text.
     **/
    virtual QStringList aboutDetails() const
    {
        return QStringList();
    }

    /**
     * \brief   Saves the state of the extension when the main window closes.
     * \param   settings    The application settings, already in the group of the extension.
     **/
    virtual void saveSessionState(QSettings& /*settings*/) const
    {
    }

    /**
     * \brief   Restores the state of the extension when the main window opens.
     * \param   settings    The application settings, already in the group of the extension.
     **/
    virtual void restoreSessionState(const QSettings& /*settings*/)
    {
    }

private:
    IELusanExtension(const IELusanExtension&) = delete;
    IELusanExtension& operator = (const IELusanExtension&) = delete;
};

#endif  // LUSAN_EXT_IELUSANEXTENSION_HPP
