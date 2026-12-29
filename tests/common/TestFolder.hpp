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
 *  \file        tests/common/TestFolder.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The folder a test program writes its files to. Header only.
 *
 ************************************************************************/
#ifndef LUSAN_TESTS_COMMON_TESTFOLDER_HPP
#define LUSAN_TESTS_COMMON_TESTFOLDER_HPP

#include <QString>
#include <QTemporaryDir>

namespace LusanTest
{
    /**
     * \brief   Returns the folder for the files of this run of the test program. Every run has
     *          its own folder, so programs that run at the same time do not share a file.
     *          The folder is removed when the program ends.
     **/
    inline QString testFolder(void)
    {
        static const QTemporaryDir _folder;
        return _folder.path();
    }
}

#endif  // LUSAN_TESTS_COMMON_TESTFOLDER_HPP
