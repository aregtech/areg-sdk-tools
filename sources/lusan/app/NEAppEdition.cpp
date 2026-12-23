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
 *  \file        lusan/app/NEAppEdition.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the edition the build reports about itself.
 *
 ************************************************************************/

#include "lusan/app/NEAppEdition.hpp"

#ifndef LUSAN_EDITION
    #define LUSAN_EDITION   "Free"
#endif  // LUSAN_EDITION

#ifndef LUSAN_APP_VERSION
    #define LUSAN_APP_VERSION       ""
#endif  // LUSAN_APP_VERSION

#ifndef LUSAN_LICENSE
    #define LUSAN_LICENSE           "Apache License 2.0"
#endif  // LUSAN_LICENSE

#ifndef LUSAN_COPYRIGHT_YEARS
    #define LUSAN_COPYRIGHT_YEARS   "2023"
#endif  // LUSAN_COPYRIGHT_YEARS

#ifndef LUSAN_HOMEPAGE_URL
    #define LUSAN_HOMEPAGE_URL      "https://areg.tech"
#endif  // LUSAN_HOMEPAGE_URL

#ifndef LUSAN_DOCUMENTATION_URL
    #define LUSAN_DOCUMENTATION_URL   ""
#endif  // LUSAN_DOCUMENTATION_URL

#ifndef LUSAN_GETTING_STARTED_URL
    #define LUSAN_GETTING_STARTED_URL   ""
#endif  // LUSAN_GETTING_STARTED_URL

#ifndef LUSAN_RELEASE_NOTES_URL
    #define LUSAN_RELEASE_NOTES_URL   ""
#endif  // LUSAN_RELEASE_NOTES_URL

#ifndef LUSAN_ISSUES_URL
    #define LUSAN_ISSUES_URL   ""
#endif  // LUSAN_ISSUES_URL

#ifndef LUSAN_SOURCE_REVISION
    #define LUSAN_SOURCE_REVISION   ""
#endif  // LUSAN_SOURCE_REVISION

#ifndef LUSAN_AREG_REVISION
    #define LUSAN_AREG_REVISION     ""
#endif  // LUSAN_AREG_REVISION

QString NEAppEdition::edition(void)
{
    return QString::fromLatin1(LUSAN_EDITION);
}

QString NEAppEdition::nameWithEdition(const QString& appName)
{
    return appName + QStringLiteral(" ") + NEAppEdition::edition();
}

QString NEAppEdition::version(void)
{
    return QString::fromLatin1(LUSAN_APP_VERSION);
}

QString NEAppEdition::license(void)
{
    return QString::fromLatin1(LUSAN_LICENSE);
}

QString NEAppEdition::copyright(void)
{
    QString years{ QString::fromLatin1(LUSAN_COPYRIGHT_YEARS) };
    years.replace(QLatin1Char('-'), QChar(0x2013));
    return QString(QChar(0x00A9)) + QLatin1Char(' ') + years + QStringLiteral(" Artak Avetyan (Aregtech)");
}

QString NEAppEdition::homepage(void)
{
    return QString::fromLatin1(LUSAN_HOMEPAGE_URL);
}

QString NEAppEdition::documentationUrl(void)
{
    return QString::fromLatin1(LUSAN_DOCUMENTATION_URL);
}

QString NEAppEdition::gettingStartedUrl(void)
{
    return QString::fromLatin1(LUSAN_GETTING_STARTED_URL);
}

QString NEAppEdition::releaseNotesUrl(void)
{
    return QString::fromLatin1(LUSAN_RELEASE_NOTES_URL);
}

QString NEAppEdition::issuesUrl(void)
{
    return QString::fromLatin1(LUSAN_ISSUES_URL);
}

QString NEAppEdition::sourceRevision(void)
{
    return QString::fromLatin1(LUSAN_SOURCE_REVISION);
}

QString NEAppEdition::aregRevision(void)
{
    return QString::fromLatin1(LUSAN_AREG_REVISION);
}
