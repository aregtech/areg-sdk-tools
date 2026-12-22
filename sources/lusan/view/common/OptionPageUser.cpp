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
 *  \file        lusan/view/common/OptionPageUser.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the user settings page.
 *
 ************************************************************************/

#include "lusan/view/common/OptionPageUser.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/data/common/OptionsManager.hpp"

#include <QFormLayout>
#include <QLineEdit>
#include <QVBoxLayout>

OptionPageUser::OptionPageUser(QDialog* parent)
    : OptionPageBase(parent)
    , mUserName     (nullptr)
{
    setupWidgets();
}

void OptionPageUser::setupWidgets(void)
{
    setSizePolicy(QSizePolicy::Policy::Expanding, QSizePolicy::Policy::Expanding);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->setSpacing(6);

    QFormLayout* form{ addSection(tr("Author")) };

    mUserName = new QLineEdit(this);
    mUserName->setObjectName(QStringLiteral("userName"));
    mUserName->setPlaceholderText(tr("Optional"));
    mUserName->setMaxLength(NELusanCommon::PersonNameBytes);
    mUserName->setClearButtonEnabled(true);
    mUserName->setMinimumWidth(280);
    mUserName->setText(LusanApplication::getOptions().getUserName());
    form->addRow(tr("Your &name:"), mUserName);

    addHint(tr("Written as the author into every document you change and save, so everyone who opens "
               "the document sees it. Leave it empty to save documents without a name. You can change "
               "it at any time; a document keeps the names it was saved with."));

    layout->addStretch(1);

    connect(mUserName, &QLineEdit::textEdited, this, [this](const QString& text) {
        setDataModified(NELusanCommon::toPersonName(text) != LusanApplication::getOptions().getUserName());
    });
}

void OptionPageUser::applyChanges(void)
{
    if (isDataModified())
    {
        OptionsManager& options{ LusanApplication::getOptions() };
        options.setUserName(mUserName->text());
        options.writeOptions();
        mUserName->setText(options.getUserName());
    }

    OptionPageBase::applyChanges();
}
