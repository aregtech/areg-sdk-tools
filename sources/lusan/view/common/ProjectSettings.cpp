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
#include "lusan/view/common/OptionPageProjectDirs.hpp"
#include "lusan/view/common/OptionPageWorkspace.hpp"
#include "lusan/view/common/OptionPageLogging.hpp"
#include "lusan/view/common/OptionPageDisplay.hpp"
#include "lusan/view/common/OptionPageUser.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/ext/LusanExtensions.hpp"

#include <QAbstractButton>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QListView>
#include <QScreen>
#include <QScrollArea>
#include <QShowEvent>
#include <QVBoxLayout>
#include <QtGlobal>

#include <algorithm>


ProjectSettings::ProjectSettings(MdiMainWindow* parent)
    : QDialog(parent)
    , mButtonBox            (nullptr)
    , mSettingsList         (nullptr)
    , mPageArea             (nullptr)
    , mSettingsStackedWidget(new QStackedWidget(this))
    , mIsSized              (false)
    , mMainWindow           (parent)
    , mModel                (this)
    , mOptionProjectDirs    (new OptionPageProjectDirs(this))
    , mOptionPageWorkspace  (new OptionPageWorkspace(this))
    , mOptionPageLogging    (new OptionPageLogging(this))
    , mOptionPageDisplay    (new OptionPageDisplay(this))
    , mOptionPageUser       (new OptionPageUser(this))
    , mExtensionPages       ( )
{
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

    setWindowTitle(tr("Options"));

    mButtonBox = new QDialogButtonBox(QDialogButtonBox::StandardButton::Ok | QDialogButtonBox::StandardButton::Cancel | QDialogButtonBox::StandardButton::Apply, this);
    mButtonBox->setObjectName(QStringLiteral("buttonBox"));
    mButtonBox->setLayoutDirection(Qt::LayoutDirection::RightToLeft);

    QGroupBox* group = new QGroupBox(tr("Options:"), this);
    mSettingsList = new QListView(group);
    mSettingsList->setObjectName(QStringLiteral("settingsList"));
    mSettingsList->setSizePolicy(QSizePolicy::Policy::Preferred, QSizePolicy::Policy::Preferred);
    mSettingsList->setToolTip(tr("List of available options"));
    mSettingsList->setSizeAdjustPolicy(QAbstractScrollArea::SizeAdjustPolicy::AdjustToContents);
    mSettingsList->setEditTriggers(QAbstractItemView::EditTrigger::NoEditTriggers);
    mSettingsList->setSpacing(5);
    mSettingsList->setSelectionRectVisible(true);
    mSettingsList->setModel(&mModel);

    QVBoxLayout* groupLayout = new QVBoxLayout(group);
    // The themes keep a fixed height for the title of the group, so a large text needs more room.
    groupLayout->setContentsMargins(5, 5 + qMax(0, group->fontMetrics().height() - 20), 5, 5);
    groupLayout->addWidget(mSettingsList);

    mPageArea = new QScrollArea(this);
    mPageArea->setFrameShape(QFrame::Shape::NoFrame);
    mPageArea->setWidgetResizable(true);
    mPageArea->setFocusPolicy(Qt::FocusPolicy::NoFocus);
    mPageArea->setWidget(mSettingsStackedWidget);

    QHBoxLayout* pages = new QHBoxLayout();
    pages->addWidget(group, 1);
    pages->addWidget(mPageArea, 4);

    QHBoxLayout* buttons = new QHBoxLayout();
    buttons->addStretch(1);
    buttons->addWidget(mButtonBox);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 8);
    layout->addLayout(pages, 1);
    layout->addLayout(buttons);

    selectPage(0);
}

void ProjectSettings::showEvent(QShowEvent* event)
{
    if (mIsSized == false)
    {
        mIsSized = true;

        // The list of the pages takes a fifth of the width.
        const QSize page{ mSettingsStackedWidget->sizeHint() };
        const QMargins margins{ layout()->contentsMargins() };

        // On a small screen the pages scroll and keep the full height of their fields.
        mSettingsStackedWidget->setMinimumHeight(page.height());
        const QSize around{ margins.left() + margins.right() + layout()->spacing()
                          , margins.top() + margins.bottom() + layout()->spacing() + mButtonBox->sizeHint().height() };
        const QSize wanted{ QSize((page.width() * 5) / 4, page.height()) + around };
        resize(wanted.expandedTo(QSize(835, 500)).boundedTo(screen()->availableSize() - QSize(40, 80)));
    }

    QDialog::showEvent(event);
}

void ProjectSettings::connectSignals() const
{
    connect(mSettingsList       , &QAbstractItemView::clicked, this, &ProjectSettings::onSettingsListSelectionChanged);
    connect(mButtonBox          , &QDialogButtonBox::clicked , this, &ProjectSettings::onButtonClicked);
    connect(mButtonBox          , &QDialogButtonBox::rejected, this, &QDialog::reject);
    connect(mButtonBox          , &QDialogButtonBox::accepted, this, &ProjectSettings::onAcceptClicked);
    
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
    QDialogButtonBox::ButtonRole const role = mButtonBox->buttonRole(button);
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
    mSettingsList->setCurrentIndex(mModel.index(index));
}
