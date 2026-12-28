#ifndef LUSAN_EXT_LUSANEXTENSIONS_HPP
#define LUSAN_EXT_LUSANEXTENSIONS_HPP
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
 *  \file        lusan/ext/LusanExtensions.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan extensions, the registry of the extensions of the application.
 *
 ************************************************************************/

#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/ext/NELusanExt.hpp"

#include <QList>
#include <QString>
#include <QStringList>

class IELusanExtension;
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
 * \class   LusanExtensions
 * \brief   The registry of the extensions. The application calls it at every anchor, and it
 *          forwards the call to each initialized extension in the order of their priority.
 *          With no extension registered every call does nothing.
 **/
class LusanExtensions
{
public:
    /**
     * \brief   Registers an extension at static initialization. Used by LUSAN_REGISTER_EXTENSION.
     **/
    class Registrar
    {
    public:
        explicit Registrar(IELusanExtension& extension);
    };

public:
    /**
     * \brief   Adds an extension to the registry. Adding the same object twice has no effect.
     * \param   extension   The extension. It must stay alive while it is registered.
     **/
    static void registerExtension(IELusanExtension& extension);

    /**
     * \brief   Removes an extension from the registry. An initialized extension is shut down first.
     * \param   extension   The extension to remove.
     **/
    static void unregisterExtension(IELusanExtension& extension);

    /**
     * \brief   Returns true if the extension is in the registry, initialized or not.
     **/
    static bool isRegistered(const IELusanExtension& extension);

    /**
     * \brief   Returns true if at least one extension is initialized and takes part.
     **/
    static bool hasExtensions();

    /**
     * \brief   Initializes every registered extension that is not initialized yet, in the
     *          order of their priority. An extension that fails takes no part afterwards.
     * \param   app     The application object.
     **/
    static void initialize(LusanApplication& app);

    /**
     * \brief   Shuts down the initialized extensions in reverse order.
     **/
    static void shutdown();

    /**
     * \brief   Lets every extension add entries to a menu at the anchor.
     **/
    static void populateMenu(NELusanExt::eAnchor anchor, QMenu& menu, MdiMainWindow& mainWindow);

    /**
     * \brief   Lets every extension add buttons to a toolbar at the anchor.
     **/
    static void populateToolBar(NELusanExt::eAnchor anchor, QToolBar& toolBar, MdiMainWindow& mainWindow);

    /**
     * \brief   Lets every extension add widgets to the status bar at the anchor.
     **/
    static void populateStatusBar(NELusanExt::eAnchor anchor, QStatusBar& statusBar, MdiMainWindow& mainWindow);

    /**
     * \brief   Tells every extension that a log window was created.
     **/
    static void attachLogViewer(LogViewerBase& viewer, MdiMainWindow& mainWindow);

    /**
     * \brief   Lets every extension add entries to the menu of a log row.
     **/
    static void populateLogRowMenu(QMenu& menu, const NELusanExt::sLogRow& row);

    /**
     * \brief   Lets every extension add entries to the menu of the state machine diagram.
     **/
    static void populateCanvasMenu(QMenu& menu, const NELusanExt::sCanvasPlace& place);

    /**
     * \brief   Returns the first filter panel an extension gives the Duration column, or nullptr.
     * \param   parent  The widget that becomes the parent of the panel.
     **/
    static LogFilterBase* createDurationFilter(QWidget& parent);

    /**
     * \brief   Returns the first test an extension gives for the text of the Duration filter, or
     *          an empty function.
     * \param   text    The text of the filter.
     **/
    static NELusanExt::LogTest durationFilterTest(const QString& text);

    /**
     * \brief   Returns the settings pages of every extension, in the order of the extensions.
     * \param   dialog  The settings dialog that becomes the parent of the pages.
     **/
    static QList<NELusanExt::sOptionPage> optionPages(QDialog& dialog);

    /**
     * \brief   Returns true if an extension shows the markers of a log file itself.
     **/
    static bool showsLogMarkers();

    /**
     * \brief   Returns the Output Window pages of every extension, in the order of the extensions.
     * \param   dock        The content of the Output Window that becomes the parent of the pages.
     * \param   mainWindow  The main window that holds the Output Window.
     **/
    static QList<NELusanExt::sOutputPage> outputPages(OutputDock& dock, MdiMainWindow& mainWindow);

    /**
     * \brief   Returns the style sheet rules of every extension for the theme, one block per
     *          extension, separated by a new line. Empty if no extension adds any.
     **/
    static QString themeOverlay(OptionsManager::eAppTheme theme);

    /**
     * \brief   Returns the first non-empty edition text of the extensions, or an empty string.
     **/
    static QString editionInfo();

    /**
     * \brief   Returns the About box lines of every extension, in priority order.
     **/
    static QStringList aboutDetails();

    /**
     * \brief   Saves the state of every extension, each in the settings group "ext.<name>".
     **/
    static void saveSessionState(QSettings& settings);

    /**
     * \brief   Restores the state of every extension from its settings group "ext.<name>".
     **/
    static void restoreSessionState(QSettings& settings);

    /**
     * \brief   Returns the settings group of an extension with the given name.
     **/
    static QString settingsGroup(const QString& name);

private:
    LusanExtensions() = delete;
};

/**
 * \brief   Registers an extension object of static storage. Use it once in a source file, after
 *          the definition of the object.
 **/
#define LUSAN_REGISTER_EXTENSION(extension)                                                     \
    static const LusanExtensions::Registrar _lusanExtensionRegistrar{ (extension) }

#endif  // LUSAN_EXT_LUSANEXTENSIONS_HPP
