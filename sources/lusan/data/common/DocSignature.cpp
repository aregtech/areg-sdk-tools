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
 *  \file        lusan/data/common/DocSignature.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the number that names the content of a document in the logs.
 *
 ************************************************************************/

#include "lusan/data/common/DocSignature.hpp"

#include "lusan/data/si/ServiceInterfaceData.hpp"
#include "lusan/data/sm/StateMachineData.hpp"

#include "areg/base/MathDefs.hpp"

#include <QHash>
#include <QStringList>

#include <algorithm>

namespace
{
    QString declaration(const MethodBase& method)
    {
        QStringList params;
        for (const MethodParameter& param : method.getElements())
        {
            params.append(param.getName() + QLatin1Char(':') + param.getType());
        }

        return method.getName() + QLatin1Char('(') + params.join(QLatin1Char(',')) + QLatin1Char(')');
    }

    void addAttributes(QList<QByteArray>& lines, const AttributeDataSection& attributes)
    {
        for (const AttributeEntry& attribute : attributes.getElements())
        {
            lines.append(QStringLiteral("attribute %1:%2").arg(attribute.getName(), attribute.getType()).toUtf8());
        }
    }

    void collectNames(QHash<uint32_t, QString>& names, const SMStateData& level)
    {
        for (const SMStateEntry* state : level.getElements())
        {
            names.insert(state->getId(), state->getName());
            if (state->hasNestedStates())
            {
                collectNames(names, *state->getNestedStates());
            }
        }
    }

    void addStates(QList<QByteArray>& lines, const QHash<uint32_t, QString>& names, const SMStateData& level, const QString& parent)
    {
        for (const SMStateEntry* state : level.getElements())
        {
            const QString& name = state->getName();
            const QString kind  = QString::fromLatin1(SMStateEntry::toString(state->getKind()));
            lines.append(QString(QStringLiteral("state ") + parent + QLatin1Char('/') + name + QLatin1Char(':') + kind + QLatin1Char(':') + state->getSubmachine()).toUtf8());

            for (const SMTransitionEntry* entry : state->getTransitions().getElements())
            {
                // Nothing fires an initial transition, whatever the document says.
                const QString stimulus = entry->isInitial() ? QStringLiteral(":")
                                       : QString::fromLatin1(SMTransitionEntry::toString(entry->getStimulusKind())) + QLatin1Char(':') + entry->getStimulus();
                lines.append(QString(QStringLiteral("transition ") + name + QLatin1Char(':') + QString::fromLatin1(SMTransitionEntry::toString(entry->getKind()))
                                     + QLatin1Char(':') + stimulus + QStringLiteral("->") + names.value(entry->getToId())).toUtf8());
            }

            if (state->hasNestedStates())
            {
                addStates(lines, names, *state->getNestedStates(), name);
            }
        }
    }

    QByteArray join(const QString& head, QList<QByteArray>& lines)
    {
        std::sort(lines.begin(), lines.end());
        QByteArray result = head.toUtf8() + '\n';
        for (const QByteArray& line : lines)
        {
            result += line + '\n';
        }

        return result;
    }

    QString signatureOf(const QByteArray& text)
    {
        const uint32_t crc = areg::crc32_calculate(reinterpret_cast<const uint8_t*>(text.constData()), static_cast<int32_t>(text.size()));
        return QStringLiteral("%1").arg(crc, 8, 16, QLatin1Char('0')).toUpper();
    }
}

QString DocSignature::of(const ServiceInterfaceData& document)
{
    return signatureOf(textOf(document));
}

QString DocSignature::of(const StateMachineData& document)
{
    return signatureOf(textOf(document));
}

QByteArray DocSignature::textOf(const ServiceInterfaceData& document)
{
    QList<QByteArray> lines;
    addAttributes(lines, document.getAttributeData());
    for (const MethodEntry* method : document.getMethodData().getElements())
    {
        QString line = method->getType().toLower() + QLatin1Char(' ') + declaration(*method);
        if (method->hasReply())
        {
            line += QStringLiteral("->") + method->getReply();
        }

        lines.append(line.toUtf8());
    }

    return join(QStringLiteral("service ") + document.getOverviewData().getName(), lines);
}

QByteArray DocSignature::textOf(const StateMachineData& document)
{
    QList<QByteArray> lines;
    addAttributes(lines, document.getAttributes());
    for (const SMEventEntry* event : document.getEvents().getElements())
    {
        lines.append(QString(QStringLiteral("event ") + declaration(*event)).toUtf8());
    }

    for (const SMTimerEntry& timer : document.getTimers().getElements())
    {
        lines.append(QString(QStringLiteral("timer ") + timer.getName()).toUtf8());
    }

    for (const MethodEntry* method : document.getMethods().getElements())
    {
        if (method->getKind() == NEMethod::SmTrigger)
        {
            lines.append(QString(QStringLiteral("trigger ") + declaration(*method)).toUtf8());
        }
    }

    QHash<uint32_t, QString> names;
    collectNames(names, document.getStates());
    addStates(lines, names, document.getStates(), QString());
    return join(QStringLiteral("machine ") + document.getOverview().getName(), lines);
}
