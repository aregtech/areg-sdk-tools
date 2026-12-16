#ifndef LUSAN_APPLICATION_NEAPPEDITION_HPP
#define LUSAN_APPLICATION_NEAPPEDITION_HPP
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
 *  \file        lusan/app/NEAppEdition.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the edition the build reports about itself.
 *
 ************************************************************************/

#include <QString>

/**
 * \namespace   NEAppEdition
 * \brief       The edition name of the running build, set when the application is configured.
 **/
namespace NEAppEdition
{
    /**
     * \brief   Returns the edition name of the running build.
     **/
    QString edition(void);

    /**
     * \brief   Returns the application name followed by the edition, for a window title or an
     *          About box.
     * \param   appName     The application name to prefix.
     **/
    QString nameWithEdition(const QString& appName);

    /**
     * \brief   Returns the version of the application, or an empty string if the build did not
     *          set it.
     **/
    QString version(void);

    /**
     * \brief   Returns the name of the license the application is distributed under.
     **/
    QString license(void);

    /**
     * \brief   Returns the copyright notice for display: the copyright sign, the years joined
     *          by an en dash, and the holder.
     **/
    QString copyright(void);

    /**
     * \brief   Returns the address of the product website.
     **/
    QString homepage(void);

    /**
     * \brief   Returns the address of the user documentation, or an empty string if this edition has none.
     **/
    QString documentationUrl(void);

    /**
     * \brief   Returns the address of the guide for the first start, or an empty string if this edition has none.
     **/
    QString gettingStartedUrl(void);

    /**
     * \brief   Returns the address of the release notes, or an empty string if this edition has none.
     **/
    QString releaseNotesUrl(void);

    /**
     * \brief   Returns the address of the form to report an issue, or an empty string if this edition has none.
     **/
    QString issuesUrl(void);

    /**
     * \brief   Returns the revision of the Lusan sources the build was configured from, or an
     *          empty string if it is not known.
     **/
    QString sourceRevision(void);

    /**
     * \brief   Returns the version or the revision of the Areg SDK the build uses, or an empty
     *          string if it is not known.
     **/
    QString aregRevision(void);
}

#endif  // LUSAN_APPLICATION_NEAPPEDITION_HPP
