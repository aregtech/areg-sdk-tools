#ifndef LUSAN_VIEW_SM_SMGUARDSTATUSLINE_HPP
#define LUSAN_VIEW_SM_SMGUARDSTATUSLINE_HPP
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
 *  \file        lusan/view/sm/SMGuardStatusLine.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM guard status line + provenance chips.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QWidget>

#include "lusan/view/sm/NEGuardStyle.hpp"

#include <QString>
#include <QStringList>

/************************************************************************
 * Dependencies
 ************************************************************************/
class QLabel;

/**
 * \class   SMGuardStatusLine
 * \brief   The status line under the field and the provenance chip row:
 *          a severity word + type verdict + the `generated:` C++ preview (middle-elided, full
 *          text on tooltip), and a `uses handler: X, Y` chip. The generated segment is the
 *          verbatim \ref SMGuardCodegenPreview output the caller passes -- the status line
 *          never re-derives it, so it is byte-exact with the generator output.
 *          \ref previewText exposes that exact string for tests.
 **/
class SMGuardStatusLine : public QWidget
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constructor
//////////////////////////////////////////////////////////////////////////
public:
    //!< \p name is the object name of the verdict label, so two lines of one panel stay apart.
    explicit SMGuardStatusLine(QWidget* parent = nullptr, const QString& name = QStringLiteral("smGuardStatus"));

//////////////////////////////////////////////////////////////////////////
// Operations
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Shows the status: a severity word/icon, a verdict phrase, the (optional)
     *          generated preview, and the handler chips. An empty verdict hides the widget
     *          (quiet).
     * \param   details     The tooltip of the line. Without it the tooltip is the whole verdict.
     **/
    void setStatus(  NEGuardStyle::eSeverity severity
                   , const QString& verdict
                   , const QString& generatedPreview
                   , const QStringList& handlerChips
                   , const QString& details = QString());

    //!< Hides the status line (empty guard).
    void clearStatus();

    /**
     * \brief   Attaches (or clears) a clickable recovery suggestion to the verdict, rendered as a
     *          trailing `  ->  <label>` hyperlink -- the did-you-mean affordance, with no extra
     *          height and no strip. An empty \p fixId removes any suggestion. Clicking the link
     *          emits \ref suggestionActivated so the container can route it to the field's applyFix.
     **/
    void setSuggestion(const QString& fixId, const QString& payload, const QString& label);

    //!< The exact generated-preview string currently shown (for tests).
    inline const QString& previewText() const;

signals:
    //!< The recovery link was clicked; carries the fix id and payload for the field's applyFix.
    void suggestionActivated(const QString& fixId, const QString& payload);

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    void resizeEvent(QResizeEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:
    void updateLabel();

    /**
     * \brief   The verdict cut to the width the label currently HAS (the full sentence stays in
     *          the tooltip), so a long diagnostic never asks the hosting panel to grow.
     * \param   severityWord    The `err` / `warn` key already claiming room on the same line.
     **/
    QString elidedVerdict(const QString& severityWord) const;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    QLabel*                 mStatus;    //!< The severity + verdict + generated preview line.
    QLabel*                 mChips;     //!< The `uses handler:` chip row.
    NEGuardStyle::eSeverity mSeverity;  //!< The current severity.
    QString                 mVerdict;   //!< The current verdict phrase.
    QString                 mDetails;   //!< The tooltip text, or empty for the whole verdict.
    QString                 mPreview;   //!< The exact generated preview string.
    QString                 mSugFixId;  //!< The recovery suggestion's fix id (empty = none).
    QString                 mSugPayload;//!< The recovery suggestion's payload (the suggested name).
    QString                 mSugLabel;  //!< The recovery link's visible caption.
    QString                 mHtml;      //!< The last rendered markup; re-set only when it changes.
};

//////////////////////////////////////////////////////////////////////////
// Inline methods
//////////////////////////////////////////////////////////////////////////

inline const QString& SMGuardStatusLine::previewText() const
{
    return mPreview;
}

#endif  // LUSAN_VIEW_SM_SMGUARDSTATUSLINE_HPP
