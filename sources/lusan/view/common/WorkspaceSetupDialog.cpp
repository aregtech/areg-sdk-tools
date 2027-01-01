/************************************************************************
 * This file is part of the Lusan project, an official component of the Areg SDK.
 * Lusan is a graphical user interface (GUI) tool designed to support the development,
 * debugging, and testing of applications built with the Areg Framework.
 *
 * Lusan is available as free and open-source software under the Apache version 2.0 License,
 * providing essential features for developers.
 *
 * For detailed licensing terms, please refer to the LICENSE file included
 * with this distribution or contact us at info[at]areg.tech.
 *
 * \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 * \file        lusan/view/common/WorkspaceSetupDialog.cpp
 * \ingroup     Lusan - GUI Tool for Areg SDK
 * \author      Artak Avetyan
 * \brief       Lusan application, the new workspace setup dialog.
 *
 ************************************************************************/

#include "lusan/view/common/WorkspaceSetupDialog.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/view/common/OptionPageProjectDirs.hpp"

#include <QDialogButtonBox>
#include <QVBoxLayout>

WorkspaceSetupDialog::WorkspaceSetupDialog()
    : QDialog           (nullptr)
    , mOptionProjectDirs(nullptr)
{
    // Opened before the main window on a first run, so it carries the theme itself.
    NEAppThemes::applyThemeToWindow(*this);
    setWindowTitle(tr("Setup New Workspace"));

    QDialogButtonBox* buttonBox = new QDialogButtonBox(QDialogButtonBox::StandardButton::Ok | QDialogButtonBox::StandardButton::Cancel, this);
    buttonBox->setObjectName(QStringLiteral("buttonBox"));
    mOptionProjectDirs = new OptionPageProjectDirs(this);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(5, 3, 5, 5);
    layout->addWidget(mOptionProjectDirs, 1);
    layout->addWidget(buttonBox);
    resize(sizeHint().expandedTo(QSize(561, 440)));

    connect(buttonBox, &QDialogButtonBox::accepted, this, &QDialog::accept);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &QDialog::reject);
}

void WorkspaceSetupDialog::applyDirectories()
{
    if (mOptionProjectDirs != nullptr)
    {
        mOptionProjectDirs->applyChanges();
    }
}
