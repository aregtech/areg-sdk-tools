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
 *  \file        lusan/view/common/ProjectSettings.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Tamas Csillag
 *  \brief       Lusan application, options dialog.
 *
 ************************************************************************/

#include "lusan/view/common/ProjectSettings.hpp"
#include "ui/ui_ProjectSettings.h"
#include "lusan/view/common/OptionPageProjectDirs.hpp"
#include "lusan/view/common/OptionPageWorkspace.hpp"
#include "lusan/view/common/OptionPageLogging.hpp"
#include "lusan/view/common/OptionPageDisplay.hpp"
#include "lusan/view/common/OptionPageUser.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/ext/LusanExtensions.hpp"

#include <QAbstractItemView>
#include <algorithm>
#include <QtGlobal>
#include <QAbstractButton>


ProjectSettings::ProjectSettings(MdiMainWindow* parent)
    : QDialog(parent)
    , mUi(std::make_unique<Ui::ProjectSettingsDlg>())
    , mSettingsStackedWidget(std::make_unique<QStackedWidget>(this))
    , mMainWindow           (parent)
    , mModel                (this)
    , mOptionProjectDirs    (new OptionPageProjectDirs(this))
    , mOptionPageWorkspace  (new OptionPageWorkspace(this))
    , mOptionPageLogging    (new OptionPageLogging(this))
    , mOptionPageDisplay    (new OptionPageDisplay(this))
    , mOptionPageUser       (new OptionPageUser(this))
    , mExtensionPages       ( )
{
    mUi->setupUi(this);
    setupDialog();
    connectSignals();

    Q_ASSERT(mMainWindow != nullptr);
}

ProjectSettings::~ProjectSettings()
{
}

void ProjectSettings::activatePage(eOptionPage page)
{
    if (page == eOptionPage::PageUndefined)
        return;
    else if (page < eOptionPage::PageCount)
        selectPage(static_cast<int>(page));
    else
        Q_ASSERT_X(false, "Project Settings", "Invalid page index selected!");
}

void ProjectSettings::setupDialog()
{
    addSettings();

    mUi->horizontalLayout->setStretch(0, 1);
    mUi->horizontalLayout->addWidget(mSettingsStackedWidget.get(), 4);
    mUi->settingsList->setModel(&mModel);

    selectPage(0);
    setFixedSize(size());
}

void ProjectSettings::connectSignals() const
{
    connect(mUi->settingsList   , &QAbstractItemView::clicked, this, &ProjectSettings::onSettingsListSelectionChanged);
    connect(mUi->buttonBox      , &QDialogButtonBox::clicked , this, &ProjectSettings::onButtonClicked);
    disconnect(mUi->buttonBox   , &QDialogButtonBox::accepted, this, &QDialog::accept); // disable passing to QDialog
    connect(mUi->buttonBox      , &QDialogButtonBox::accepted, this, &ProjectSettings::onAcceptClicked);
    
    connect(mOptionProjectDirs  , &OptionPageProjectDirs::signalWorkspaceLocationsChanged, this
            , [this](const OptionPageBase::sWorkspaceDir & sources, const OptionPageBase::sWorkspaceDir& includes, const OptionPageBase::sWorkspaceDir& delivery, const OptionPageBase::sWorkspaceDir& logs) {
                static_cast<OptionPageBase *>(mOptionPageLogging  )->updateWorkspaceDirectories(sources, includes, delivery, logs);
                static_cast<OptionPageBase *>(mOptionPageWorkspace)->updateWorkspaceDirectories(sources, includes, delivery, logs);
    });
    connect(mOptionPageLogging  , &OptionPageLogging::signalWorkspaceLocationsChanged, this
            , [this](const OptionPageBase::sWorkspaceDir & sources, const OptionPageBase::sWorkspaceDir& includes, const OptionPageBase::sWorkspaceDir& delivery, const OptionPageBase::sWorkspaceDir& logs) {
                static_cast<OptionPageBase *>(mOptionProjectDirs  )->updateWorkspaceDirectories(sources, includes, delivery, logs);
                static_cast<OptionPageBase *>(mOptionPageWorkspace)->updateWorkspaceDirectories(sources, includes, delivery, logs);
    });
}

void ProjectSettings::onSettingsListSelectionChanged(QModelIndex const& index)
{
    selectSetting(index.row());
}

void ProjectSettings::selectSetting(int const index) const
{
    Q_ASSERT(index < mSettingsStackedWidget->count());

    mSettingsStackedWidget->setCurrentIndex(index);
}

void ProjectSettings::addSettings()
{
    mSettingsStackedWidget->addWidget(mOptionPageWorkspace);
    mSettingsStackedWidget->addWidget(mOptionProjectDirs);
    mSettingsStackedWidget->addWidget(mOptionPageLogging);
    mSettingsStackedWidget->addWidget(mOptionPageDisplay);
    mSettingsStackedWidget->addWidget(mOptionPageUser);

    QStringList settingsList;
    settingsList.append(tr("Workspaces"));
    settingsList.append(tr("Directories"));
    settingsList.append(tr("Log settings"));
    settingsList.append(tr("Display"));
    settingsList.append(tr("User"));

    const QList<NELusanExt::sOptionPage> pages{ LusanExtensions::optionPages(*this) };
    for (const NELusanExt::sOptionPage& entry : pages)
    {
        mSettingsStackedWidget->addWidget(entry.page);
        settingsList.append(entry.title);
        mExtensionPages.append(entry.page);
    }

    mModel.setStringList(settingsList);
}

void ProjectSettings::onButtonClicked(QAbstractButton* button)
{
    QDialogButtonBox::ButtonRole const role = mUi->buttonBox->buttonRole(button);
    if (QDialogButtonBox::ButtonRole::ApplyRole == role)
    {
        mOptionProjectDirs->applyChanges();
        mOptionPageWorkspace->applyChanges();
        mOptionPageLogging->applyChanges();
        mOptionPageDisplay->applyChanges();
        mOptionPageUser->applyChanges();
        for (OptionPageBase* page : mExtensionPages)
        {
            page->applyChanges();
        }

        emit mMainWindow->signalOptionsApplied();
    }
}

void ProjectSettings::onAcceptClicked()
{
    const bool extensionsAccept = std::all_of(mExtensionPages.begin(), mExtensionPages.end(), [](const OptionPageBase* page) {
        return page->canAcceptOptions();
    });

    if (mOptionProjectDirs->canAcceptOptions() && mOptionPageWorkspace->canAcceptOptions() && mOptionPageLogging->canAcceptOptions() && extensionsAccept)
    {
        mOptionProjectDirs->applyChanges();
        mOptionPageWorkspace->applyChanges();
        mOptionPageLogging->applyChanges();
        mOptionPageDisplay->applyChanges();
        mOptionPageUser->applyChanges();
        for (OptionPageBase* page : mExtensionPages)
        {
            page->applyChanges();
        }

        accept();
    }
    else        
    {
        if (mOptionProjectDirs->canAcceptOptions() == false)
        {
            mOptionProjectDirs->warnMessage();
        }
        
        if (mOptionPageWorkspace->canAcceptOptions() == false)
        {
            mOptionPageWorkspace->warnMessage();
        }
        
        if (mOptionPageLogging->canAcceptOptions() == false)
        {
            mOptionPageLogging->warnMessage();
        }

        for (OptionPageBase* page : mExtensionPages)
        {
            if (page->canAcceptOptions() == false)
            {
                page->warnMessage();
            }
        }
    }
}

void ProjectSettings::selectPage(int const index) const
{
    selectSetting(index);
    mUi->settingsList->setCurrentIndex(mModel.index(index));
}
