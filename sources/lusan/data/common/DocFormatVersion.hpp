#ifndef LUSAN_DATA_COMMON_DOCFORMATVERSION_HPP
#define LUSAN_DATA_COMMON_DOCFORMATVERSION_HPP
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
 *  \file        lusan/data/common/DocFormatVersion.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, checks the format version of a document that is opened.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/common/VersionNumber.hpp"

#include <QString>

class QXmlStreamReader;

/**
 * \class   DocFormatVersion
 * \brief   Decides whether this build can open a document, for all kinds of documents alike.
 *          A document of a newer format is refused: a save would leave out what this build
 *          does not know.
 **/
class DocFormatVersion
{
public:
    /**
     * \brief   Reads the format version of the root element the reader stands on. Raises an
     *          error in the reader if the version is not readable or newer than the supported one.
     * \param   xml         The reader, placed on the root element of the document.
     * \param   supported   The highest version this build reads.
     * \param   version     On output, the version of the document. A document without a version
     *                      has the supported one.
     * \return  Returns true if the document can be read.
     **/
    static bool read(QXmlStreamReader& xml, const VersionNumber& supported, VersionNumber& version);

    /**
     * \brief   Returns the reason why a document was not opened, or an empty text if the
     *          reader has no error. The text is ready to be shown to the user.
     **/
    static QString errorOf(const QXmlStreamReader& xml);

private:
    DocFormatVersion(void) = delete;
};

#endif  // LUSAN_DATA_COMMON_DOCFORMATVERSION_HPP
