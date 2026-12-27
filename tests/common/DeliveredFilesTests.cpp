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
 *  \file        tests/common/DeliveredFilesTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The files delivered with the application, and the copy of the initialization file
 *               when their folder cannot be written.
 *
 *  Self-contained (no external test framework), matching DTDocumentTests.cpp.
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "tests/common/UiTestEnv.hpp"

#include "areg/base/File.hpp"
#include "areglogger/db/LogSqliteDatabase.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QTemporaryDir>

#include <cstdio>

namespace
{
    int gChecks = 0;
    int gFailures = 0;

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", what);
        }
    }

    #define CHECK(cond)  check((cond), #cond)

    QByteArray contentOf(const QString& path)
    {
        QFile file(path);
        return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
    }

    bool writeFile(const QString& path, const QByteArray& content)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && (file.write(content) == content.size());
    }
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    LusanApplication app(argc, argv);
    QTemporaryDir dir;

    std::printf("[writable] the delivered file is used where it is\n");
    const QString delivered{ dir.filePath(QStringLiteral("app.init")) };
    const QString copy{ dir.filePath(QStringLiteral("profile/app.init")) };
    CHECK(writeFile(delivered, "one"));
    CHECK(NELusanCommon::getWritableInitFile(delivered, copy) == delivered);
    CHECK(QFile::exists(copy) == false);
    CHECK(QDir(dir.path()).entryList(QDir::Files) == QStringList{ QStringLiteral("app.init") });

    // The files compiled into the program stand for a folder nobody can write.
    std::printf("[read only] a copy in the profile is used, and follows the delivered file\n");
    QDirIterator all(QStringLiteral(":/"), QDir::Files, QDirIterator::Subdirectories);
    QString fixed;
    while (all.hasNext() && fixed.isEmpty())
    {
        const QString next{ all.next() };
        fixed = (contentOf(next).isEmpty() ? QString() : next);
    }

    CHECK(fixed.isEmpty() == false);
    CHECK(NELusanCommon::getWritableInitFile(fixed, copy) == copy);
    CHECK(contentOf(copy) == contentOf(fixed));
    CHECK(writeFile(copy, "old version"));
    CHECK(NELusanCommon::getWritableInitFile(fixed, copy) == copy);
    CHECK(contentOf(copy) == contentOf(fixed));

    std::printf("[no copy] without a place for the copy the delivered file is used\n");
    CHECK(NELusanCommon::getWritableInitFile(fixed, delivered + QStringLiteral("/below/a/file")) == fixed);

    std::printf("[delivered] the folder is the one of the executable\n");
    CHECK(NELusanCommon::getDeliveredPath(QStringLiteral("schema")) == QDir::cleanPath(QCoreApplication::applicationDirPath() + QStringLiteral("/schema")));
    CHECK(QDir::isAbsolutePath(NELusanCommon::getInitFile()));

    std::printf("[files] the existing files of the command line, and the ones the system asks for\n");
    const QString missing{ dir.filePath(QStringLiteral("missing.siml")) };
    CHECK(LusanApplication::filesToOpen({ delivered, dir.path(), missing, delivered, QStringLiteral("--option") }) == QStringList{ QFileInfo(delivered).absoluteFilePath() });
    CHECK(app.getPendingFiles().isEmpty());
    QFileOpenEvent open(copy);
    CHECK(QApplication::sendEvent(&app, &open) && (app.getPendingFiles() == QStringList{ copy }));

    std::printf("[letters] a folder with letters of any language is used, and no other folder is created\n");
    const QString name{ QStringLiteral("Pr") + QChar(0x00FC) + QStringLiteral("fung-") + QChar(0x0444) + QChar(0x65E5) };
    const QDir base(dir.filePath(QStringLiteral("letters")));
    CHECK(QDir().mkpath(base.filePath(name)));
    const QString inside{ base.filePath(name + QStringLiteral("/test.sqlog")) };
    CHECK(areg::File::has_dir(areg::String(base.filePath(name).toStdString().c_str())));
    CHECK(NELusanCommon::fixPath(inside) == inside);
    {
        areg::logger::LogSqliteDatabase database;
        CHECK(database.connect(areg::String(inside.toStdString().c_str()), areg::DatabaseRole::Recorder));
        database.disconnect();
    }

    CHECK(QFile::exists(inside));
    CHECK(areg::File::has_file(areg::String(NELusanCommon::toFrameworkPath(inside).c_str())));
    CHECK(base.entryList(QDir::Filter::AllEntries | QDir::Filter::NoDotAndDotDot) == QStringList{ name });

    // A new folder below it is created with the same letters.
    const QString below{ base.filePath(name + QChar('/') + name + QStringLiteral("/new.sqlog")) };
    {
        areg::logger::LogSqliteDatabase database;
        CHECK(database.connect(areg::String(below.toStdString().c_str()), areg::DatabaseRole::Recorder));
        database.disconnect();
    }

    CHECK(QFile::exists(below));
    CHECK(base.entryList(QDir::Filter::AllEntries | QDir::Filter::NoDotAndDotDot) == QStringList{ name });

    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
