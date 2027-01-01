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
 *  \file        lusan/view/common/LogValueCheck.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the check box that says if the values of an element are logged.
 *
 ************************************************************************/

#include "lusan/view/common/LogValueCheck.hpp"

#include <QLabel>
#include <QSignalBlocker>

LogValueCheck::LogValueCheck(QWidget* parent /*= nullptr*/)
    : QCheckBox (tr("Log values:"), parent)
    , mHint     (new QLabel(parent))
{
    setLayoutDirection(Qt::RightToLeft);
    mHint->setWordWrap(true);
    mHint->setTextFormat(Qt::PlainText);
    showNothing();
}

void LogValueCheck::showState(bool isLogged, bool hasValues)
{
    const QSignalBlocker blocker(this);
    setChecked(isLogged);
    setEnabled(hasValues);
    mHint->setEnabled(hasValues);
    if (hasValues == false)
    {
        mHint->setText(tr("There are no parameters to log."));
    }
    else if (isLogged)
    {
        mHint->setText(tr("Written to the logs in builds with values."));
    }
    else
    {
        mHint->setText(tr("Never written. The logs show < value hidden >."));
    }
}

void LogValueCheck::showNothing(void)
{
    const QSignalBlocker blocker(this);
    setChecked(false);
    setEnabled(false);
    mHint->clear();
}
