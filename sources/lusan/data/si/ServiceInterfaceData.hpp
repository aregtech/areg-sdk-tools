#ifndef LUSAN_DATA_SI_SERVICEINTERFACEDATA_HPP
#define LUSAN_DATA_SI_SERVICEINTERFACEDATA_HPP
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
 *  \file        lusan/data/si/ServiceInterfaceData.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Service Interface Data.
 *
 ************************************************************************/

#include "lusan/common/ElementBase.hpp"

#include "lusan/data/si/SIOverviewData.hpp"
#include "lusan/data/common/DataTypeDataSection.hpp"
#include "lusan/data/common/AttributeDataSection.hpp"
#include "lusan/data/common/MethodDataSection.hpp"
#include "lusan/data/common/ConstantDataSection.hpp"
#include "lusan/data/common/IncludeDataSection.hpp"
#include "lusan/model/common/DocUnknownScan.hpp"


/**
 * \class   ServiceInterfaceData
 * \brief   Represents the service interface data in the Lusan application.
 **/
class ServiceInterfaceData  : protected QObject
                            , public    ElementBase
{
//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
    
public:    
    static constexpr const char* const  XML_VERRSION_100    { "1.0.0" };            //!< The XML version attribute.
    static constexpr const char* const  XML_VERRSION_110    { "1.1.0" };            //!< The XML version attribute.
    static constexpr const char* const  XML_FORMAT_DEFAULT  { XML_VERRSION_110 };   //!< The XML format default version.
    
private:
    static constexpr const uint32_t     MINIMUM_ID          { 50u };                //!< The invalid ID value.

//////////////////////////////////////////////////////////////////////////
// Constructors / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Constructor with file path.
     * \param   filePath    The file path of the service interface data to load and initialize.
     **/
    ServiceInterfaceData(const QString& filePath = QString());

    /**
     * \brief   Destructor.
     **/
    virtual ~ServiceInterfaceData() = default;

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Returns the file format version.
     * \return  The file format version.
     **/
    inline QString getFileFormatVersion() const;

    /**
     * \brief   Reads data from a file.
     * \param   filePath    The file path to read the data.
     * \return  Returns true if the data was successfully read, false otherwise.
     **/
    bool readFromFile(const QString& filePath);

    /**
     * \brief   Writes data to a file.
     * \param   filePath    The file path to write the data.
     * \return  Returns true if the data was successfully written, false otherwise.
     **/
    bool writeToFile(const QString& filePath = "");

    /**
     * \brief   Reads data from an XML stream.
     * \param   xml     The XML stream reader.
     * \return  True if the data was successfully read, false otherwise.
     **/
    bool readFromXml(QXmlStreamReader& xml);

    /**
     * \brief   Writes data to an XML stream.
     * \param   xml     The XML stream writer.
     **/
    void writeToXml(QXmlStreamWriter& xml) const;

    /**
     * \brief   Returns the file path of the service interface data.
     * \return  The file path of the service interface data.
     **/
    inline const QString& getFilePath() const;

    /**
     * \brief   Gets the overview data.
     * \return  The overview data.
     **/
    inline const SIOverviewData& getOverviewData() const;
    inline SIOverviewData& getOverviewData();

    /**
     * \brief   Gets the data type data.
     * \return  The data type data.
     **/
    inline const DataTypeDataSection& getDataTypeData() const;
    inline DataTypeDataSection& getDataTypeData();

    /**
     * \brief   Gets the attribute data.
     * \return  The attribute data.
     **/
    inline const AttributeDataSection& getAttributeData() const;
    inline AttributeDataSection& getAttributeData();

    /**
     * \brief   Gets the method data.
     * \return  The method data.
     **/
    inline const MethodDataSection& getMethodData() const;
    inline MethodDataSection& getMethodData();

    /**
     * \brief   Gets the constant data.
     * \return  The constant data.
     **/
    inline const ConstantDataSection& getConstantData() const;
    inline ConstantDataSection& getConstantData();

    /**
     * \brief   Gets the include data.
     * \return  The include data.
     **/
    inline const IncludeDataSection& getIncludeData() const;
    inline IncludeDataSection& getIncludeData();

    /**
     * \brief   Returns true if the file was successfully opened.
     **/
    inline bool openSucceeded() const;

    /**
     * \brief   Returns the reason why the document was not opened. Empty if it was opened.
     **/
    inline const QString& getOpenError() const;

    /**
     * \brief   Returns the current document version.
     **/
    inline const VersionNumber& getCurrentDocumentVersion() const;

    /**
     * \brief   Every element of the opened document that the format does not define, in
     *          document order. Empty for a document written by this build.
     **/
    inline const QList<DocUnknownElement>& getUnknownElements() const;

    /**
     * \brief   Every attribute of the opened document that the format does not define, in
     *          document order. Empty for a document written by this build.
     **/
    inline const QList<DocUnknownAttribute>& getUnknownAttributes() const;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    QString         mFilePath;      //!< The file path of the service interface data.
    VersionNumber   mXmlVersion;    //!< The XML document data version.
    SIOverviewData  mOverviewData;  //!< The overview data.
    DataTypeDataSection  mDataTypeData;  //!< The data type data.
    AttributeDataSection mAttributeData; //!< The attribute data.
    MethodDataSection    mMethodData;    //!< The method data.
    ConstantDataSection  mConstantData;  //!< The constant data.
    IncludeDataSection mIncludeData; //!< The include data.
    bool            mOpenSuccess;   //!< File, indicating if opening file succeeded.
    QString         mOpenError;     //!< The reason why the file was not opened.

    //!< The blocks of the opened file this build could not place, dropped on the next save.
    QList<DocUnknownElement> mUnknownElements;

    //!< The root attributes of the opened file the format does not define, dropped on the next save.
    QList<DocUnknownAttribute> mUnknownAttributes;
};

//////////////////////////////////////////////////////////////////////////
// ServiceInterfaceData inline methods
//////////////////////////////////////////////////////////////////////////

inline QString ServiceInterfaceData::getFileFormatVersion() const
{
    return ServiceInterfaceData::XML_FORMAT_DEFAULT;
}

inline const QString& ServiceInterfaceData::getFilePath() const
{
    return mFilePath;
}

inline const SIOverviewData& ServiceInterfaceData::getOverviewData() const
{
    return mOverviewData;
}

inline SIOverviewData& ServiceInterfaceData::getOverviewData()
{
    return mOverviewData;
}

inline const DataTypeDataSection& ServiceInterfaceData::getDataTypeData() const
{
    return mDataTypeData;
}

inline DataTypeDataSection& ServiceInterfaceData::getDataTypeData()
{
    return mDataTypeData;
}

inline const AttributeDataSection& ServiceInterfaceData::getAttributeData() const
{
    return mAttributeData;
}

inline AttributeDataSection& ServiceInterfaceData::getAttributeData()
{
    return mAttributeData;
}

inline const MethodDataSection& ServiceInterfaceData::getMethodData() const
{
    return mMethodData;
}

inline MethodDataSection& ServiceInterfaceData::getMethodData()
{
    return mMethodData;
}

inline const ConstantDataSection& ServiceInterfaceData::getConstantData() const
{
    return mConstantData;
}

inline ConstantDataSection& ServiceInterfaceData::getConstantData()
{
    return mConstantData;
}

inline const IncludeDataSection& ServiceInterfaceData::getIncludeData() const
{
    return mIncludeData;
}

inline IncludeDataSection& ServiceInterfaceData::getIncludeData()
{
    return mIncludeData;
}

inline const QString& ServiceInterfaceData::getOpenError() const
{
    return mOpenError;
}

inline bool ServiceInterfaceData::openSucceeded() const
{
    return mOpenSuccess;
}

inline const VersionNumber& ServiceInterfaceData::getCurrentDocumentVersion() const
{
    return mXmlVersion;
}

inline const QList<DocUnknownElement>& ServiceInterfaceData::getUnknownElements() const
{
    return mUnknownElements;
}

inline const QList<DocUnknownAttribute>& ServiceInterfaceData::getUnknownAttributes() const
{
    return mUnknownAttributes;
}

#endif // LUSAN_DATA_SI_SERVICEINTERFACEDATA_HPP
