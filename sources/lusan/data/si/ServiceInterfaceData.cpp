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
 *  \file        lusan/data/si/ServiceInterfaceData.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Service Interface Data.
 *
 ************************************************************************/

#include "lusan/data/si/ServiceInterfaceData.hpp"

#include "lusan/data/dt/DataTypeImportResolver.hpp"

#include "lusan/common/DocElementTable.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/common/XmlSI.hpp"
#include "lusan/data/common/DocFormatVersion.hpp"

#include <QFile>
#include <QFileInfo>

ServiceInterfaceData::ServiceInterfaceData(const QString& filePath /*= QString()*/)
    : ElementBase   (MINIMUM_ID, nullptr)
    , mFilePath     ( )
    , mXmlVersion   ( )
    , mOverviewData (this)
    , mDataTypeData (this)
    , mAttributeData(NEAttribute::ServiceInterface, this)
    , mMethodData   (NEMethod::serviceInterface(), this)
    , mConstantData (this)
    , mIncludeData  (this)
    , mOpenSuccess  (false)
{
    if (filePath.isEmpty() || (readFromFile(filePath) == false))
    {
        mOverviewData.setId(getNextId());
    }
}

bool ServiceInterfaceData::readFromFile(const QString& filePath)
{
    mOpenSuccess = false;
    mOpenError.clear();
    mFilePath.clear();
    mUnknownElements.clear();
    mUnknownAttributes.clear();
    QFile file(filePath);
    if (file.open(QIODevice::ReadOnly))
    {
        mFilePath = filePath;
        // A fallback only: an interface that declares no name of its own is called after its file.
        mOverviewData.setName(NELusanCommon::toDocumentName(QFileInfo(filePath).completeBaseName()));


        const QByteArray content = file.readAll();
        QXmlStreamReader xml(content);
        while (!xml.atEnd() && !xml.hasError())
        {
            if (xml.readNextStartElement())
            {
                if ((readFromXml(xml) == false) && (xml.hasError() == false))
                {
                    xml.raiseError(tr("Invalid XML format"));
                }
            }
        }

        file.close();

        mOpenError = DocFormatVersion::errorOf(xml);
        if (xml.hasError() == false)
        {
            mOpenSuccess = true;
            mUnknownElements = DocUnknownScan::scan(DocElementTable::eDocument::ServiceInterface, content);
            // Before anything is resolved: a declaration may name a type an included data type
            // document brings in, and that type has to be in the registry by then.
            DataTypeImportResolver::refresh(mDataTypeData, mFilePath, mIncludeData);
            mOverviewData.validate(mDataTypeData);
            mDataTypeData.validate(mDataTypeData);
            mAttributeData.validate(mDataTypeData);
            mMethodData.validate(mDataTypeData);
            mConstantData.validate(mDataTypeData.getResolutionTypes());
        }
    }
    else
    {
        mOpenError = file.errorString();
    }

    return mOpenSuccess;
}

bool ServiceInterfaceData::writeToFile(const QString& filePath /*= ""*/)
{
    QString path = filePath.isEmpty() ? mFilePath : filePath;
    if (!path.isEmpty())
    {
        QByteArray buffer;
        {
            QXmlStreamWriter xml(&buffer);
            xml.setAutoFormatting(true);
            xml.writeStartDocument("1.0", true);
            writeToXml(xml);
        }

        QFile file(path);
        if (file.open(QFile::WriteOnly | QFile::Text))
        {
            // A save under another name moves the document; what an include resolves against and
            // what the file-name check compares with both read this.
            mFilePath = path;
            const bool written = (file.write(buffer) == buffer.size());
            file.close();
            return written;
        }
    }

    return false;
}

bool ServiceInterfaceData::readFromXml(QXmlStreamReader& xml)
{
    if (xml.name() == XmlSI::xmlSIElementServiceInterface)
    {
        if (DocFormatVersion::read(xml, VersionNumber(XML_FORMAT_DEFAULT), mXmlVersion) == false)
            return false;

        const QXmlStreamAttributes attributes = xml.attributes();
        for (const QXmlStreamAttribute& attr : attributes)
        {
            if (attr.name() != XmlSI::xmlSIAttributeFormatVersion)
            {
                mUnknownAttributes.push_back({ QString(XmlSI::xmlSIElementServiceInterface), attr.name().toString() });
            }
        }

        while (xml.readNextStartElement())
        {
            if (xml.name() == XmlSI::xmlSIElementOverview)
            {
                mOverviewData.readFromXml(xml);
            }
            else if (xml.name() == XmlSI::xmlSIElementDataTypeList)
            {
                mDataTypeData.readFromXml(xml);
            }
            else if (xml.name() == XmlSI::xmlSIElementAttributeList)
            {
                mAttributeData.readFromXml(xml);
            }
            else if (xml.name() == XmlSI::xmlSIElementMethodList)
            {
                mMethodData.readFromXml(xml);
            }
            else if (xml.name() == XmlSI::xmlSIElementConstantList)
            {
                mConstantData.readFromXml(xml);
            }
            else if (xml.name() == XmlSI::xmlSIElementIncludeList)
            {
                mIncludeData.readFromXml(xml);
            }
            else
            {
                xml.skipCurrentElement();
            }
        }

        return true;
    }

    return false;
}

QString ServiceInterfaceData::getFileFormatVersion() const
{
    // The lowest version that carries the content, so an older editor can still open the file.
    const bool hasHidden = mAttributeData.hasHiddenLogValue() || mMethodData.hasHiddenLogValue();
    return QString::fromLatin1(hasHidden ? XML_VERRSION_120 : XML_VERRSION_110);
}

void ServiceInterfaceData::writeToXml(QXmlStreamWriter& xml) const
{
    xml.writeStartElement(XmlSI::xmlSIElementServiceInterface);
    xml.writeAttribute(XmlSI::xmlSIAttributeFormatVersion, getFileFormatVersion());

    mOverviewData.writeToXml(xml);
    mDataTypeData.writeToXml(xml);
    mAttributeData.writeToXml(xml);
    mMethodData.writeToXml(xml);
    mConstantData.writeToXml(xml);
    mIncludeData.writeToXml(xml);

    xml.writeEndElement();
}
