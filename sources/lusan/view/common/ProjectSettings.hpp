#ifndef LUSAN_VIEW_COMMON_PROJECTSETTINGS_HPP
#define LUSAN_VIEW_COMMON_PROJECTSETTINGS_HPP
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
 *  \file        lusan/view/common/ProjectSettings.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Tamas Csillag
 *  \brief       Lusan application, options dialog.
 *
 ************************************************************************/

#include "lusan/common/NELusanCommon.hpp"
#include <QDialog>
#include <QList>
#include <QStackedWidget>
#include <QStringListModel>

/************************************************************************
 * Dependencies 
 ************************************************************************/
class QAbstractButton;
class OptionPageBase;
class OptionPageDisplay;
class OptionPageUser;
class OptionPageProjectDirs;
class OptionPageLogging;
class OptionPageWorkspace;
class MdiMainWindow;
class QDialogButtonBox;
class QListView;
class QScrollArea;

//////////////////////////////////////////////////////////////////////////
// ProjectSettings class declaration
//////////////////////////////////////////////////////////////////////////

/**
 * \brief   The ProjectSettings class is a dialog to set the project settings.
 **/
class ProjectSettings : public QDialog
{
    Q_OBJECT
    
//////////////////////////////////////////////////////////////////////////
// Internal constants and types
//////////////////////////////////////////////////////////////////////////
public:

    //!< The enumeration of the option pages.
    enum class eOptionPage : int
    {
          PageUndefined     = -1//!< Undefined page, used for error checking
        , PageWorkspace     = 0 //!< Page for workspace settings
        , PageProjectDirs       //!< Page for project directories settings
        , PageLogging           //!< Page for logging settings
        , PageDisplay           //!< Page for the settings that change how values are written
        , PageUser              //!< Page for the settings of the person using the application

        , PageCount             //!< Total number of pages
    };

//////////////////////////////////////////////////////////////////////////
// Constructors / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit ProjectSettings(MdiMainWindow *parent);
    virtual ~ProjectSettings();
    
//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Returns the pointer to project settings widget.
     **/
    inline OptionPageProjectDirs * getSettingProjectDirs();

    /**
     * \brief   Returns the pointer to workspace settings widget.
     **/
    inline OptionPageWorkspace* getSettingWorkspace();

    /**
     * \brief   Returns the pointer to log settings widget.
     **/
    inline OptionPageLogging* getSettingLog();

    /**
     * \brief   Returns the pointer to display settings widget.
     **/
    inline OptionPageDisplay* getSettingDisplay();

    /**
     * \brief   Returns the pointer to user settings widget.
     **/
    inline OptionPageUser* getSettingUser();

    /**
     * \brief   Activates the page in the settings dialog.
     * \param   page    The page to activate.
     **/
    void activatePage(eOptionPage page);
    
//////////////////////////////////////////////////////////////////////////
// Slots
//////////////////////////////////////////////////////////////////////////
private slots:

    /**
     * \brief   Slot triggered when the selection of the settings list changed.
     * \param   index   The index of the selected item.
     **/
    void onSettingsListSelectionChanged(QModelIndex const&);

    /**
     * \brief   Slot triggered when the user clicked on the button.
     * \param   button  The clicked button.
     **/
    void onButtonClicked(QAbstractButton*);

    /**
     * \brief   Slot, triggered when OK button in the button box is clicked.
     **/
    void onAcceptClicked();
    
//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    /**
     * \brief   Gives the dialog room for its largest page when it is shown the first time.
     **/
    void showEvent(QShowEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Hidden calls
//////////////////////////////////////////////////////////////////////////
private:
    /**
     * \brief   Initializes the dialog.
     **/
    void setupDialog();
    /**
     * \brief   Initializes the signals.
     **/
    void connectSignals() const;
    /**
     * \brief   Add settings data.
     **/
    void addSettings();
    /**
     * \brief   Select the setting.
     * \param   index   The index of the setting.
     **/
    void selectSetting(int index) const;

    /**
     * \brief   Activates certain option page by given index.
     **/
    void selectPage(int index) const;

//////////////////////////////////////////////////////////////////////////
// Hidden member variables
//////////////////////////////////////////////////////////////////////////
private:
    QDialogButtonBox*       mButtonBox;                     //!< The buttons of the dialog.
    QListView*              mSettingsList;                  //!< The list of the pages.
    QScrollArea*            mPageArea;                      //!< Scrolls the pages on a small screen.
    QStackedWidget*         mSettingsStackedWidget;         //!< The stacked widget to show the settings.
    bool                    mIsSized;                       //!< True once the dialog got its first size.
    MdiMainWindow*          mMainWindow;                    //!< The main window of the application.
    QStringListModel        mModel;                         //!< The model of the settings list.
    OptionPageProjectDirs*  mOptionProjectDirs;             //!< The directory settings.
    OptionPageWorkspace*    mOptionPageWorkspace;           //!< The workspace settings.
    OptionPageLogging*      mOptionPageLogging;             //!< The log settings.
    OptionPageDisplay*      mOptionPageDisplay;             //!< The display settings.
    OptionPageUser*         mOptionPageUser;                //!< The user settings.
    QList<OptionPageBase*>  mExtensionPages;                //!< The pages added by the extensions, listed after the others.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    AREG_NOCOPY_NOMOVE(ProjectSettings);
};

//////////////////////////////////////////////////////////////////////////
// ProjectSettings inline methods
//////////////////////////////////////////////////////////////////////////

inline OptionPageProjectDirs * ProjectSettings::getSettingProjectDirs()
{
    return mOptionProjectDirs;
}

inline OptionPageWorkspace * ProjectSettings::getSettingWorkspace()
{
    return mOptionPageWorkspace;
}

inline OptionPageLogging * ProjectSettings::getSettingLog()
{
    return mOptionPageLogging;
}

inline OptionPageDisplay * ProjectSettings::getSettingDisplay()
{
    return mOptionPageDisplay;
}

inline OptionPageUser * ProjectSettings::getSettingUser()
{
    return mOptionPageUser;
}

#endif // LUSAN_VIEW_COMMON_PROJECTSETTINGS_HPP
