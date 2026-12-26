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
 *  \file        lusan/data/common/DocFormatVersion.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, checks the format version of a document that is opened.
 *
 ************************************************************************/

#include "lusan/data/common/DocFormatVersion.hpp"

#include "lusan/common/XmlSI.hpp"
#include "lusan/model/common/DocRules.hpp"

#include <QCoreApplication>
#include <QXmlStreamReader>

namespace
{
    QString vtr(const char* text)
    {
        return QCoreApplication::translate("DocFormatVersion", text);
    }
}

bool DocFormatVersion::read(QXmlStreamReader& xml, const VersionNumber& supported, VersionNumber& version)
{
    // The attribute has the same name in every kind of document.
    const QString text{ xml.attributes().value(XmlSI::xmlSIAttributeFormatVersion).toString() };
    version = (text.isEmpty() ? supported : VersionNumber(text));
    if (version.isValid() == false)
    {
        xml.raiseError(vtr("The format version \"%1\" of the document is not a version number (error %2).").arg(text).arg(DocRules::RULE_FORMAT_VERSION));
        return false;
    }

    if (version.isCompatible(supported) == false)
    {
        xml.raiseError(vtr("The document has the format version %1, and this Lusan reads versions up to %2 (error %3).\n"
                           "Update Lusan to open it. The file was not changed.")
                            .arg(version.toString(), supported.toString()).arg(DocRules::RULE_FORMAT_VERSION));
        return false;
    }

    return true;
}

QString DocFormatVersion::errorOf(const QXmlStreamReader& xml)
{
    if (xml.hasError() == false)
        return QString();

    return (xml.error() == QXmlStreamReader::Error::CustomError ? xml.errorString()
                                                               : vtr("Line %1: %2").arg(xml.lineNumber()).arg(xml.errorString()));
}
