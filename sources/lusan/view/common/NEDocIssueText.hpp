#ifndef LUSAN_VIEW_COMMON_NEDOCISSUETEXT_HPP
#define LUSAN_VIEW_COMMON_NEDOCISSUETEXT_HPP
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
 *  \file        lusan/view/common/NEDocIssueText.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the words and icons that show a validation finding.
 *
 ************************************************************************/


#include "lusan/model/common/DocIssue.hpp"

#include <QIcon>
#include <QString>

class IEDocumentModel;

/**
 * \brief   The words and icons every results view shows a validation finding with.
 **/
namespace NEDocIssueText
{
    //!< The severity as a word.
    QString severityWord(DocIssue::eSeverity severity);

    //!< The icon of the severity.
    QIcon severityIcon(DocIssue::eSeverity severity);

    /**
     * \brief   Names the element a finding blames: the location the check gave, else the name the
     *          document gives the element, else the kind of the element.
     **/
    QString where(const IEDocumentModel& document, const DocIssue& issue);

    /**
     * \brief   What to change to resolve the findings of a check, or an empty string.
     * \param   rule    The id of the check as the finding carries it.
     **/
    QString advice(int rule);
}

#endif  // LUSAN_VIEW_COMMON_NEDOCISSUETEXT_HPP
