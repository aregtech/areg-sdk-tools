#ifndef LUSAN_VIEW_COMMON_LOGVALUECHECK_HPP
#define LUSAN_VIEW_COMMON_LOGVALUECHECK_HPP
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
 *  \file        lusan/view/common/LogValueCheck.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the check box that says if the values of an element are logged.
 *
 ************************************************************************/

#include <QCheckBox>

class QLabel;

/**
 * \class   LogValueCheck
 * \brief   The "Log values:" row of a details form: the check box is the label of the row, and the
 *          text beside it says what the current state means for the logs.
 **/
class LogValueCheck : public QCheckBox
{
    Q_OBJECT

public:
    explicit LogValueCheck(QWidget* parent = nullptr);

    //!< The text to put beside the check box.
    inline QLabel* ctrlHint(void) const;

    /**
     * \brief   Shows the state of the selected element. The signal of the check box is not sent.
     * \param   isLogged    True if the values may be written to the logs.
     * \param   hasValues   True if the element has values at the moment.
     **/
    void showState(bool isLogged, bool hasValues);

    //!< Shows that nothing is selected.
    void showNothing(void);

private:
    QLabel* mHint;  //!< Says what the state means.
};

//////////////////////////////////////////////////////////////////////////
// LogValueCheck inline methods
//////////////////////////////////////////////////////////////////////////

inline QLabel* LogValueCheck::ctrlHint(void) const
{
    return mHint;
}

#endif  // LUSAN_VIEW_COMMON_LOGVALUECHECK_HPP
