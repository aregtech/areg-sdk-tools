#include "OptionPageBase.hpp"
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
 *  \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 *  \file        lusan/view/common/OptionPageBase.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, options page dialog base class.
 *
 ************************************************************************/

#include "lusan/view/common/OptionPageBase.hpp"

#include <QDialog>
#include <QFormLayout>
#include <QFrame>
#include <QLabel>
#include <QVBoxLayout>

OptionPageBase::OptionPageBase(QDialog* parent)
    : QWidget       (parent)
    , mDataModified (false)
    , mCanSave      (true)
{
}

void OptionPageBase::applyChanges()
{
    mDataModified   = false;
    mCanSave        = true;
}

void OptionPageBase::closingOptions(bool /*OKpressed*/)
{
    mDataModified = false;
}

void OptionPageBase::warnMessage()
{
}

void OptionPageBase::updateWorkspaceDirectories(const sWorkspaceDir & /*sources*/, const sWorkspaceDir& /*includes*/, const sWorkspaceDir& /*delivery*/, const sWorkspaceDir& /*logs*/)
{
}

QLabel* OptionPageBase::createTitle(const QString& title)
{
    QLabel* label = new QLabel(title, this);
    QFont face{ label->font() };
    face.setBold(true);
    face.setPointSizeF(face.pointSizeF() * 1.45);
    label->setFont(face);
    return label;
}

QFormLayout* OptionPageBase::addSection(const QString& title)
{
    QVBoxLayout* stack{ static_cast<QVBoxLayout *>(layout()) };

    QLabel* caption = new QLabel(title, this);
    QFont face{ caption->font() };
    face.setBold(true);
    caption->setFont(face);

    QFrame* rule = new QFrame(this);
    rule->setFrameShape(QFrame::Shape::HLine);
    rule->setFrameShadow(QFrame::Shadow::Plain);
    rule->setLineWidth(1);

    stack->addSpacing(6);
    stack->addWidget(caption, 0);
    stack->addWidget(rule, 0);

    QFormLayout* form = new QFormLayout();
    form->setContentsMargins(0, 6, 0, 0);
    form->setFieldGrowthPolicy(QFormLayout::FieldGrowthPolicy::FieldsStayAtSizeHint);
    form->setLabelAlignment(Qt::AlignmentFlag::AlignRight | Qt::AlignmentFlag::AlignVCenter);
    stack->addLayout(form);

    return form;
}

void OptionPageBase::addHint(const QString& text)
{
    QLabel* hint = new QLabel(text, this);
    hint->setWordWrap(true);
    hint->setEnabled(false);
    static_cast<QVBoxLayout *>(layout())->addWidget(hint, 0);
}
