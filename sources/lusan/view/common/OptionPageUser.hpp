#ifndef LUSAN_VIEW_COMMON_OPTIONPAGEUSER_HPP
#define LUSAN_VIEW_COMMON_OPTIONPAGEUSER_HPP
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
 *  \file        lusan/view/common/OptionPageUser.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the user settings page.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/view/common/OptionPageBase.hpp"

class QDialog;
class QLineEdit;

/**
 * \brief   The settings that belong to the person using the application: the name written as
 *          the author of the documents the person saves.
 **/
class OptionPageUser : public OptionPageBase
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Constructors / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit OptionPageUser(QDialog* parent);

    virtual ~OptionPageUser(void) = default;

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Writes the name into the options file.
     **/
    void applyChanges(void) override;

//////////////////////////////////////////////////////////////////////////
// Hidden calls
//////////////////////////////////////////////////////////////////////////
private:

    //!< Builds the controls of the page.
    void setupWidgets(void);

//////////////////////////////////////////////////////////////////////////
// Hidden member variables
//////////////////////////////////////////////////////////////////////////
private:
    QLineEdit*  mUserName;  //!< The name of the user, empty for none.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls
//////////////////////////////////////////////////////////////////////////
private:
    OptionPageUser(void) = delete;
    AREG_NOCOPY_NOMOVE(OptionPageUser);
};

#endif  // LUSAN_VIEW_COMMON_OPTIONPAGEUSER_HPP
