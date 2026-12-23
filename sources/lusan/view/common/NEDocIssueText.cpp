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
 *  \file        lusan/view/common/NEDocIssueText.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the words and icons that show a validation finding.
 *
 ************************************************************************/


#include "lusan/view/common/NEDocIssueText.hpp"

#include "lusan/model/common/DocRuleChecks.hpp"
#include "lusan/model/common/DocRules.hpp"
#include "lusan/model/common/IEDocumentModel.hpp"

#include <QApplication>
#include <QObject>
#include <QStyle>

namespace
{
    using eSev = DocIssue::eSeverity;

    //!< The band a reported id was written in, which the rule text is keyed by along with the number.
    DocRules::eBand bandOf(int ruleId)
    {
        if (ruleId >= DocRuleChecks::INFORMATION_RULE_BASE)
            return DocRules::BandInformation;
        else if (ruleId >= DocRuleChecks::WARNING_RULE_BASE)
            return DocRules::BandWarning;
        else
            return DocRules::BandError;
    }

    //!< A short, human-readable label for the owning page of a finding, used when the document
    //!< itself has nothing finer to say about the element.
    QString kindLabel(eDocElementKind kind)
    {
        switch (kind)
        {
        case eDocElementKind::State:      return QObject::tr("State");
        case eDocElementKind::Transition: return QObject::tr("Transition");
        case eDocElementKind::Condition:  return QObject::tr("Condition");
        case eDocElementKind::Operation:  return QObject::tr("Operation");
        case eDocElementKind::Method:     return QObject::tr("Method");
        case eDocElementKind::Event:      return QObject::tr("Event");
        case eDocElementKind::Timer:      return QObject::tr("Timer");
        case eDocElementKind::Attribute:  return QObject::tr("Attribute");
        case eDocElementKind::Constant:   return QObject::tr("Constant");
        case eDocElementKind::DataType:   return QObject::tr("Data type");
        case eDocElementKind::Include:    return QObject::tr("Include");
        case eDocElementKind::Import:     return QObject::tr("Import");
        case eDocElementKind::Overview:   return QObject::tr("Overview");
        default:                          return QObject::tr("Document");
        }
    }
}

QString NEDocIssueText::severityWord(DocIssue::eSeverity severity)
{
    switch (severity)
    {
    case eSev::Error:   return QObject::tr("Error");
    case eSev::Warning: return QObject::tr("Warning");
    default:            return QObject::tr("Info");
    }
}

QIcon NEDocIssueText::severityIcon(DocIssue::eSeverity severity)
{
    // A standard icon per severity: the row conveys severity by icon and word, not color alone.
    QStyle::StandardPixmap pixmap = QStyle::SP_MessageBoxInformation;
    if (severity == eSev::Error)        pixmap = QStyle::SP_MessageBoxCritical;
    else if (severity == eSev::Warning) pixmap = QStyle::SP_MessageBoxWarning;
    return QApplication::style()->standardIcon(pixmap);
}

QString NEDocIssueText::where(const IEDocumentModel& document, const DocIssue& issue)
{
    if (issue.location.isEmpty() == false)
    {
        return issue.location;
    }

    const QString described{ issue.elementId != 0 ? document.describeElement(issue.elementId, issue.kind) : QString() };
    return described.isEmpty() ? kindLabel(issue.kind) : described;
}

QString NEDocIssueText::advice(int rule)
{
    return QString::fromUtf8(DocRules::fixOf(DocRuleChecks::bareRule(rule), bandOf(rule)));
}
