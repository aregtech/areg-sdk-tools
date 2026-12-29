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
 *  \file        lusan/view/common/NEItemViewKeys.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the keys of the lists and trees.
 *
 ************************************************************************/
#ifndef LUSAN_VIEW_COMMON_NEITEMVIEWKEYS_HPP
#define LUSAN_VIEW_COMMON_NEITEMVIEWKEYS_HPP

class QAbstractItemView;

namespace NEItemViewKeys
{
    /**
     * \brief   Makes a list or a tree react to its keys in the same way on every system: Enter
     *          activates the current entry, F2 edits it if the view starts an editor by key.
     * \param   view    The list or the tree. Connect to its signal `activated`.
     **/
    void install(QAbstractItemView& view);
}

#endif  // LUSAN_VIEW_COMMON_NEITEMVIEWKEYS_HPP
