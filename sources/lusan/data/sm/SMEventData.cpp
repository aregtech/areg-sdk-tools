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
 *  \file        lusan/data/sm/SMEventData.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM events registry.
 *
 ************************************************************************/

#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/common/XmlSM.hpp"

#include <QXmlStreamReader>
#include <QXmlStreamWriter>

#include <algorithm>

namespace
{
    //!< Writes a `.fsml` `ParamList` for a method/event; the default value is carried as
    //!< the `Default` attribute (not the `.siml` `<Value>` child). Empty lists are omitted.
    void writeParamList(QXmlStreamWriter& xml, const MethodBase& method)
    {
        const QList<MethodParameter>& params = method.getElements();
        if (params.isEmpty())
            return;

        xml.writeStartElement(XmlSM::xmlSMElementParamList);
        for (const MethodParameter& param : params)
        {
            xml.writeStartElement(XmlSM::xmlSMElementParameter);
            xml.writeAttribute(XmlSM::xmlSMAttributeID, QString::number(param.getId()));
            xml.writeAttribute(XmlSM::xmlSMAttributeName, param.getName());
            xml.writeAttribute(XmlSM::xmlSMAttributeDataType, param.getType());
            if (param.hasDefault())
            {
                xml.writeAttribute(XmlSM::xmlSMAttributeDefault, param.getValue());
            }
            if (param.getIsDeprecated())
            {
                xml.writeAttribute(XmlSM::xmlSMAttributeIsDeprecated, XmlSM::xmlSMValueTrue);
                if (param.getDeprecateHint().isEmpty() == false)
                {
                    xml.writeTextElement(XmlSM::xmlSMElementDeprecateHint, param.getDeprecateHint());
                }
            }
            if (param.getDescription().isEmpty() == false)
            {
                xml.writeTextElement(XmlSM::xmlSMElementDescription, param.getDescription());
            }
            xml.writeEndElement();
        }

        xml.writeEndElement();
    }

    //!< Reads a `.fsml` `ParamList` (reader positioned on its start element) into \p method.
    void readParamList(QXmlStreamReader& xml, MethodBase& method)
    {
        while (!xml.atEnd() && !(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == XmlSM::xmlSMElementParamList))
        {
            if (xml.tokenType() == QXmlStreamReader::StartElement && xml.name() == XmlSM::xmlSMElementParameter)
            {
                MethodParameter param(&method);
                param.setParent(&method);   // MethodParameter's ctor does not forward the parent
                QXmlStreamAttributes attributes = xml.attributes();
                param.setId(attributes.value(XmlSM::xmlSMAttributeID).toUInt());
                param.setName(attributes.value(XmlSM::xmlSMAttributeName).toString());
                param.setType(attributes.value(XmlSM::xmlSMAttributeDataType).toString());
                if (attributes.hasAttribute(XmlSM::xmlSMAttributeDefault))
                {
                    param.setValue(attributes.value(XmlSM::xmlSMAttributeDefault).toString());
                    param.setDefault(true);
                }
                param.setIsDeprecated(attributes.hasAttribute(XmlSM::xmlSMAttributeIsDeprecated)
                    && (attributes.value(XmlSM::xmlSMAttributeIsDeprecated).toString().compare(XmlSM::xmlSMValueTrue, Qt::CaseInsensitive) == 0));

                while (!xml.atEnd() && !(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == XmlSM::xmlSMElementParameter))
                {
                    if (xml.tokenType() == QXmlStreamReader::StartElement)
                    {
                        if (xml.name() == XmlSM::xmlSMElementDeprecateHint)
                        {
                            param.setDeprecateHint(xml.readElementText());
                        }
                        else if (xml.name() == XmlSM::xmlSMElementDescription)
                        {
                            param.setDescription(xml.readElementText());
                        }
                    }

                    xml.readNext();
                }

                method.addElement(std::move(param), true);
            }

            xml.readNext();
        }
    }
}

//////////////////////////////////////////////////////////////////////////
// SMEventEntry implementation
//////////////////////////////////////////////////////////////////////////

SMEventEntry::SMEventEntry(ElementBase* parent /*= nullptr*/)
    : MethodBase    (parent)
    , mIsDeprecated (false)
    , mDeprecateHint( )
{
    // A guard reaches an event parameter by its ID, so the list must not renumber itself.
    setIdReordering(false);
}

SMEventEntry::SMEventEntry(uint32_t id, const QString& name, ElementBase* parent /*= nullptr*/)
    : MethodBase    (id, name, QString(), parent)
    , mIsDeprecated (false)
    , mDeprecateHint( )
{
    setIdReordering(false);
}

SMEventEntry::SMEventEntry(const SMEventEntry& src)
    : MethodBase    (src)
    , mIsDeprecated (src.mIsDeprecated)
    , mDeprecateHint(src.mDeprecateHint)
{
}

SMEventEntry::SMEventEntry(SMEventEntry&& src) noexcept
    : MethodBase    (std::move(src))
    , mIsDeprecated (src.mIsDeprecated)
    , mDeprecateHint(std::move(src.mDeprecateHint))
{
}

SMEventEntry& SMEventEntry::operator = (const SMEventEntry& other)
{
    if (this != &other)
    {
        MethodBase::operator = (other);
        mIsDeprecated  = other.mIsDeprecated;
        mDeprecateHint = other.mDeprecateHint;
    }

    return *this;
}

SMEventEntry& SMEventEntry::operator = (SMEventEntry&& other) noexcept
{
    if (this != &other)
    {
        MethodBase::operator = (std::move(other));
        mIsDeprecated  = other.mIsDeprecated;
        mDeprecateHint = std::move(other.mDeprecateHint);
    }

    return *this;
}

bool SMEventEntry::isValid() const
{
    return (getName().isEmpty() == false);
}

QIcon SMEventEntry::getIcon(ElementBase::eDisplay display) const
{
    return (display == ElementBase::eDisplay::DisplayName)
        ? NELusanCommon::iconEvent(NELusanCommon::SizeSmall)
        : QIcon();
}

QString SMEventEntry::getString(ElementBase::eDisplay display) const
{
    switch (display)
    {
    case ElementBase::eDisplay::DisplayName:
        return getName();
    case ElementBase::eDisplay::DisplayValue:
        return (getElementCount() > 0) ? QStringLiteral("%1 param(s)").arg(getElementCount()) : QString();
    default:
        return QString();
    }
}

bool SMEventEntry::readFromXml(QXmlStreamReader& xml)
{
    if (xml.name() != XmlSM::xmlSMElementEvent)
        return false;

    QXmlStreamAttributes attributes = xml.attributes();
    setId(attributes.value(XmlSM::xmlSMAttributeID).toUInt());
    setName(attributes.value(XmlSM::xmlSMAttributeName).toString());
    setDescription(QString());
    mIsDeprecated = attributes.hasAttribute(XmlSM::xmlSMAttributeIsDeprecated)
        && (attributes.value(XmlSM::xmlSMAttributeIsDeprecated).toString().compare(XmlSM::xmlSMValueTrue, Qt::CaseInsensitive) == 0);
    mDeprecateHint.clear();
    setLogValue(readLogValue(attributes));

    while (!xml.atEnd() && !(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == XmlSM::xmlSMElementEvent))
    {
        if (xml.tokenType() == QXmlStreamReader::StartElement)
        {
            if (xml.name() == XmlSM::xmlSMElementDeprecateHint)
            {
                mDeprecateHint = xml.readElementText();
            }
            else if (xml.name() == XmlSM::xmlSMElementDescription)
            {
                setDescription(xml.readElementText());
            }
            else if (xml.name() == XmlSM::xmlSMElementParamList)
            {
                readParamList(xml, *this);
            }
        }

        xml.readNext();
    }

    return true;
}

void SMEventEntry::writeToXml(QXmlStreamWriter& xml) const
{
    xml.writeStartElement(XmlSM::xmlSMElementEvent);
    xml.writeAttribute(XmlSM::xmlSMAttributeID, QString::number(getId()));
    xml.writeAttribute(XmlSM::xmlSMAttributeName, getName());
    writeLogValue(xml, getLogValue());
    if (mIsDeprecated)
    {
        xml.writeAttribute(XmlSM::xmlSMAttributeIsDeprecated, XmlSM::xmlSMValueTrue);
        writeTextElem(xml, XmlSM::xmlSMElementDeprecateHint, mDeprecateHint, true);
    }
    writeTextElem(xml, XmlSM::xmlSMElementDescription, getDescription(), true);
    writeParamList(xml, *this);
    xml.writeEndElement();
}

//////////////////////////////////////////////////////////////////////////
// SMEventData implementation
//////////////////////////////////////////////////////////////////////////

SMEventData::SMEventData(ElementBase* parent /*= nullptr*/)
    : TEDataContainer<SMEventEntry*, DocumentElem>(parent)
{
}

SMEventData::~SMEventData()
{
    removeAll();
}

bool SMEventData::isValid() const
{
    return true;
}

bool SMEventData::readFromXml(QXmlStreamReader& xml)
{
    if (xml.name() != XmlSM::xmlSMElementEventList)
        return false;

    while (!xml.atEnd() && !(xml.tokenType() == QXmlStreamReader::EndElement && xml.name() == XmlSM::xmlSMElementEventList))
    {
        if (xml.tokenType() == QXmlStreamReader::StartElement && xml.name() == XmlSM::xmlSMElementEvent)
        {
            SMEventEntry* entry = new SMEventEntry(this);
            if (entry->readFromXml(xml))
            {
                addElement(entry, true);
            }
            else
            {
                delete entry;
            }
        }

        xml.readNext();
    }

    return true;
}

void SMEventData::writeToXml(QXmlStreamWriter& xml) const
{
    if (getElements().isEmpty())
        return;

    xml.writeStartElement(XmlSM::xmlSMElementEventList);
    for (const SMEventEntry* entry : getElements())
    {
        entry->writeToXml(xml);
    }

    xml.writeEndElement();
}

SMEventEntry* SMEventData::createEvent(const QString& name)
{
    if (findEvent(name) != nullptr)
    {
        return nullptr;
    }

    SMEventEntry* entry = new SMEventEntry(getNextId(), name, this);
    addElement(entry, true);
    return entry;
}

SMEventEntry* SMEventData::findEvent(const QString& name) const
{
    SMEventEntry* const* found = findElement(name);
    return (found != nullptr) ? *found : nullptr;
}

SMEventEntry* SMEventData::findEvent(uint32_t id) const
{
    SMEventEntry* const* found = findElement(id);
    return (found != nullptr) ? *found : nullptr;
}

bool SMEventData::hasHiddenLogValue() const
{
    const QList<SMEventEntry*>& entries = getElements();
    return std::any_of(entries.cbegin(), entries.cend(), [](const SMEventEntry* entry) { return entry->getLogValue() == false; });
}

void SMEventData::removeAll()
{
    for (SMEventEntry* entry : getElements())
    {
        delete entry;
    }

    removeAllElements();
}
