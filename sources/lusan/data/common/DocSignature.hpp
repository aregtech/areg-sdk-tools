#ifndef LUSAN_DATA_COMMON_DOCSIGNATURE_HPP
#define LUSAN_DATA_COMMON_DOCSIGNATURE_HPP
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
 *  \file        lusan/data/common/DocSignature.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the number that names the content of a document in the logs.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QByteArray>
#include <QString>

class ServiceInterfaceData;
class StateMachineData;

/**
 * \class   DocSignature
 * \brief   Calculates the signature of a service interface and of a state machine. The code
 *          generator calculates the same number.
 *
 *          The signature is the CRC-32C of a text with one line per declaration. The first line
 *          names the document, the other lines are sorted, so the order in the document does not
 *          matter. Descriptions, versions, IDs, default values, guards and operations are not
 *          part of the text.
 **/
class DocSignature
{
public:
    /**
     * \brief   Returns the signature of the document: 8 upper case hex digits.
     **/
    static QString of(const ServiceInterfaceData& document);
    static QString of(const StateMachineData& document);

    /**
     * \brief   Returns the text that is signed.
     **/
    static QByteArray textOf(const ServiceInterfaceData& document);
    static QByteArray textOf(const StateMachineData& document);

private:
    DocSignature(void) = delete;
};

#endif  // LUSAN_DATA_COMMON_DOCSIGNATURE_HPP
