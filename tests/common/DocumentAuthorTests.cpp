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
 *  \file        tests/common/DocumentAuthorTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The authors of a document and the name of the user:
 *                 1. A name is kept on one line and cut at a whole character to 63 bytes.
 *                 2. The three document formats read and write the author list, in order,
 *                    without blank or repeated names, and write nothing when it is empty.
 *                 3. Saving a changed document adds the name of the user once, as an undo
 *                    step; saving it unchanged, or with no name set, adds nothing.
 *                 4. The Overview page lists the authors and edits them in undo steps.
 *                 5. The Options dialog opens the page it is asked for and keeps the name.
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/data/dt/DataTypeDocumentData.hpp"
#include "lusan/data/si/ServiceInterfaceData.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/common/IEDocumentModel.hpp"
#include "lusan/model/common/OverviewModel.hpp"
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/OptionPageUser.hpp"
#include "lusan/view/common/OverviewPage.hpp"
#include "lusan/view/common/ProjectSettings.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMdiArea>
#include <QMdiSubWindow>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QToolButton>
#include <QUndoStack>

#include <cstdio>

namespace
{
    int gChecks{ 0 };
    int gFailures{ 0 };

    void check(bool condition, const char* what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  FAIL %s\n", what);
        }
    }

    bool writeFile(const QString& path, const QByteArray& content)
    {
        QFile file(path);
        return file.open(QIODevice::WriteOnly) && (file.write(content) == content.size());
    }

    QByteArray readFile(const QString& path)
    {
        QFile file(path);
        return (file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray());
    }

    MdiChild* activeChild(QMdiArea& area)
    {
        QMdiSubWindow* sub{ area.activeSubWindow() };
        return (sub != nullptr ? qobject_cast<MdiChild*>(sub->widget()) : nullptr);
    }

    QString gPictures;  //!< The folder the pictures go to, empty for none.

    void picture(QWidget& widget, const QString& name)
    {
        if (gPictures.isEmpty() == false)
        {
            QDir().mkpath(gPictures);
            widget.grab().save(gPictures + QStringLiteral("/") + name + QStringLiteral(".png"));
        }
    }

    QStringList authorsOf(const QString& path)
    {
        ServiceInterfaceData data(path);
        return data.getOverviewData().getAuthors();
    }

    const QByteArray _serviceWithAuthors{
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<ServiceInterface FormatVersion=\"1.1.0\">\n"
        "    <Overview ID=\"1\" Name=\"Sample\" Version=\"1.0.0\" Category=\"Public\">\n"
        "        <Description>A sample.</Description>\n"
        "        <AuthorList>\n"
        "            <Author Name=\"  Mia \t Novak \"/>\n"
        "            <Author Name=\"Leo\"/>\n"
        "            <Author Name=\"   \"/>\n"
        "            <Author Name=\"Leo\"/>\n"
        "        </AuthorList>\n"
        "    </Overview>\n"
        "</ServiceInterface>\n" };

    const QByteArray _serviceWithoutAuthors{
        "<?xml version=\"1.0\" encoding=\"utf-8\"?>\n"
        "<ServiceInterface FormatVersion=\"1.1.0\">\n"
        "    <Overview ID=\"1\" Name=\"Sample\" Version=\"1.0.0\" Category=\"Public\">\n"
        "        <Description>A sample.</Description>\n"
        "    </Overview>\n"
        "</ServiceInterface>\n" };

    const QByteArray _dataTypesWithAuthors{
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
        "<DataTypeDocument FormatVersion=\"1.0.0\">\n"
        "    <Overview ID=\"1\" Name=\"Shared\" Version=\"1.0.0\">\n"
        "        <AuthorList><Author Name=\"Mia Novak\"/><Author Name=\"Leo\"/></AuthorList>\n"
        "        <Description>Shared types.</Description>\n"
        "    </Overview>\n"
        "</DataTypeDocument>\n" };
}

void testPersonName()
{
    std::printf("[name] one line with single spaces, at most 63 bytes of whole characters\n");

    check(NELusanCommon::toPersonName(QStringLiteral("  Mia \t Novak\n")) == QStringLiteral("Mia Novak"), "the name is kept on one line with single spaces");
    check(NELusanCommon::toPersonName(QString(100, QLatin1Char('a'))) == QString(63, QLatin1Char('a')), "a long name is cut to 63 bytes");

    const QString twoByte{ NELusanCommon::toPersonName(QString(40, QChar(0x00E9))) };
    check((twoByte == QString(31, QChar(0x00E9))) && (twoByte.toUtf8().size() == 62), "a name of 2-byte characters is cut to 31 whole characters, 62 bytes");

    QString emoji;
    for (int i = 0; i < 16; ++i)
    {
        emoji.append(QChar(0xD83D)).append(QChar(0xDE00));
    }

    const QString fourByte{ NELusanCommon::toPersonName(emoji) };
    check((fourByte.size() == 30) && (fourByte.toUtf8().size() == 60) && fourByte.back().isLowSurrogate(), "a name of 4-byte characters is cut to 15 whole characters, 60 bytes");
    check(NELusanCommon::toPersonName(QStringLiteral(" \t ")).isEmpty(), "a blank name is empty");
}

void testFiles(const QString& root)
{
    std::printf("[file] the author list is read and written in all three formats\n");

    const QString siml{ root + QStringLiteral("/Sample.siml") };
    check(writeFile(siml, _serviceWithAuthors), "the service interface is written");
    {
        ServiceInterfaceData data(siml);
        check(data.openSucceeded(), "the service interface opens");
        check(data.getOverviewData().getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") })
             , "names are cleaned, and the blank and the repeated one are left out");
        check(data.writeToFile(), "the service interface is saved");
    }

    const QByteArray saved{ readFile(siml) };
    check(saved.count("<AuthorList") == 1, "one author list is written");
    check(saved.indexOf("Name=\"Mia Novak\"") < saved.indexOf("Name=\"Leo\""), "the author is written before the co-author");
    check(saved.indexOf("<Description") < saved.indexOf("<AuthorList"), "the author list follows the description");
    check(authorsOf(siml) == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") }), "the names are read back in the same order");

    {
        ServiceInterfaceData data(siml);
        data.getOverviewData().setAuthors(QStringList());
        check(data.writeToFile(), "the service interface without authors is saved");
    }

    check(readFile(siml).contains("AuthorList") == false, "an empty author list writes nothing");

    const QString dtml{ root + QStringLiteral("/Shared.dtml") };
    check(writeFile(dtml, _dataTypesWithAuthors), "the data type document is written");
    {
        DataTypeDocumentData data(dtml);
        check(data.openSucceeded(), "the data type document opens");
        check(data.getOverviewData().getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") })
             , "the data type document reads its authors in any position of the overview");
        data.getOverviewData().addAuthor(QStringLiteral("Ann"));
        check(data.getOverviewData().addAuthor(QStringLiteral(" Ann ")) == false, "a name already listed is not added twice");
        check(data.writeToFile(), "the data type document is saved");
    }

    {
        DataTypeDocumentData data(dtml);
        check(data.getOverviewData().getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo"), QStringLiteral("Ann") })
             , "an added name is written at the end");
    }

    const QString fsml{ root + QStringLiteral("/Light.fsml") };
    check(QFile::copy(QStringLiteral(LUSAN_TEST_DATA_DIR "/TrafficLight.fsml"), fsml), "the state machine is copied");
    QFile::setPermissions(fsml, QFile::ReadOwner | QFile::WriteOwner);
    {
        StateMachineData data;
        check(data.readFromFile(fsml), "the state machine opens");
        check(data.getOverview().getAuthors().isEmpty(), "a document without authors names nobody");
        check(data.writeToFile(fsml), "the state machine is saved");
        check(readFile(fsml).contains("AuthorList") == false, "a state machine without authors writes no list");

        data.getOverview().setAuthors({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") });
        check(data.writeToFile(fsml), "the state machine with authors is saved");
    }

    {
        StateMachineData data;
        check(data.readFromFile(fsml) && (data.getOverview().getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") }))
             , "the state machine reads its authors back");
    }
}

void testSave(MdiMainWindow& window, QMdiArea& area, const QString& root)
{
    std::printf("[save] the name of the user is added when a changed document is saved\n");

    OptionsManager& options{ LusanApplication::getOptions() };
    options.setUserName(QStringLiteral("Mia Novak"));

    const QString siml{ root + QStringLiteral("/Saved.siml") };
    check(writeFile(siml, _serviceWithoutAuthors), "the service interface is written");
    check(window.openFile(siml), "the service interface opens in a window");
    MdiChild* child{ activeChild(area) };
    IEDocumentModel* model{ child != nullptr ? child->documentModel() : nullptr };
    check(model != nullptr, "the window edits the document");
    if (model == nullptr)
        return;

    OverviewModel overview(*model);
    check(child->save() && authorsOf(siml).isEmpty(), "a document saved unchanged gets no author");

    overview.setDescription(QStringLiteral("Changed once."));
    check(child->isModified(), "a change marks the document modified");
    check(child->save() && (authorsOf(siml) == QStringList({ QStringLiteral("Mia Novak") })), "saving a change adds the name of the user");
    check(model->getUndoStack().text(model->getUndoStack().index() - 1) == QStringLiteral("Add author"), "the name is added as an undo step");

    overview.setDescription(QStringLiteral("Changed twice."));
    check(child->save() && (authorsOf(siml) == QStringList({ QStringLiteral("Mia Novak") })), "a name already listed is not added again");

    options.setUserName(QStringLiteral("Leo"));
    overview.setDescription(QStringLiteral("Changed by Leo."));
    check(child->save() && (authorsOf(siml) == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") })), "another user becomes a co-author");

    options.setUserName(QString());
    overview.setDescription(QStringLiteral("Changed by nobody."));
    check(child->save() && (authorsOf(siml) == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo") })), "with no name set nothing is added");

    std::printf("[page] the Overview page lists the authors and edits them in undo steps\n");
    OverviewPage* page{ child->findChild<OverviewPage*>() };
    QListWidget* list{ child->findChild<QListWidget*>(QStringLiteral("overviewAuthors")) };
    QToolButton* add{ child->findChild<QToolButton*>(QStringLiteral("overviewAuthorAdd")) };
    QToolButton* remove{ child->findChild<QToolButton*>(QStringLiteral("overviewAuthorRemove")) };
    QToolButton* up{ child->findChild<QToolButton*>(QStringLiteral("overviewAuthorUp")) };
    check((page != nullptr) && (list != nullptr) && (add != nullptr) && (remove != nullptr) && (up != nullptr), "the page carries the author list and its buttons");
    check(child->findChild<QLabel*>(QStringLiteral("overviewAuthorsHint")) != nullptr, "the page says what the list means");
    if ((page == nullptr) || (list == nullptr) || (add == nullptr) || (remove == nullptr) || (up == nullptr))
        return;

    check((list->count() == 2) && (list->item(0)->text() == QStringLiteral("Mia Novak")) && (list->item(1)->text() == QStringLiteral("Leo")), "the list shows the stored names in order");

    add->click();
    QApplication::processEvents();
    QLineEdit* editor{ qobject_cast<QLineEdit*>(QApplication::focusWidget()) };
    check((editor != nullptr) && list->isAncestorOf(editor), "adding opens a new name for typing");
    if (editor != nullptr)
    {
        editor->setText(QStringLiteral("Ann"));
    }

    page->commitPendingEdits();
    QApplication::processEvents();
    check(overview.getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Leo"), QStringLiteral("Ann") }), "the typed name is added at the end");

    list->setCurrentRow(2);
    up->click();
    check(overview.getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Ann"), QStringLiteral("Leo") }), "a name moves up");

    list->setCurrentRow(0);
    remove->click();
    check(overview.getAuthors() == QStringList({ QStringLiteral("Ann"), QStringLiteral("Leo") }), "a name is removed");

    model->getUndoStack().undo();
    QApplication::processEvents();
    check((overview.getAuthors() == QStringList({ QStringLiteral("Mia Novak"), QStringLiteral("Ann"), QStringLiteral("Leo") })) && (list->count() == 3)
         , "undo brings the removed name back, and the list follows");

    add->click();
    QApplication::processEvents();
    page->commitPendingEdits();
    QApplication::processEvents();
    check((overview.getAuthors().size() == 3) && (list->count() == 3), "a new name left blank is dropped");
    picture(*page, QStringLiteral("overview-authors"));

    std::printf("[save] a state machine gets the name the same way\n");
    options.setUserName(QStringLiteral("Mia Novak"));
    const QString fsml{ root + QStringLiteral("/Machine.fsml") };
    check(QFile::copy(QStringLiteral(LUSAN_TEST_DATA_DIR "/TrafficLight.fsml"), fsml), "the state machine is copied");
    QFile::setPermissions(fsml, QFile::ReadOwner | QFile::WriteOwner);
    check(window.openFile(fsml), "the state machine opens in a window");
    MdiChild* machine{ activeChild(area) };
    IEDocumentModel* machineModel{ machine != nullptr ? machine->documentModel() : nullptr };
    check(machineModel != nullptr, "the window edits the state machine");
    if (machineModel != nullptr)
    {
        OverviewModel(*machineModel).setDescription(QStringLiteral("Changed."));
        check(machine->save(), "the state machine is saved");
        StateMachineData data;
        check(data.readFromFile(fsml) && (data.getOverview().getAuthors() == QStringList({ QStringLiteral("Mia Novak") })), "the saved state machine names the user");
    }

    options.setUserName(QString());
}

void testOptions(MdiMainWindow& window)
{
    std::printf("[options] the dialog opens the page it is asked for and keeps the name of the user\n");

    ProjectSettings settings(&window);
    QListView* pages{ settings.findChild<QListView*>(QStringLiteral("settingsList")) };
    check(pages != nullptr, "the dialog lists its pages");
    if (pages == nullptr)
        return;

    auto shown = [pages]() { return pages->currentIndex().data().toString(); };
    settings.activatePage(ProjectSettings::eOptionPage::PageWorkspace);
    check(shown() == QStringLiteral("Workspaces"), "the workspace page opens the Workspaces page");
    settings.activatePage(ProjectSettings::eOptionPage::PageProjectDirs);
    check(shown() == QStringLiteral("Directories"), "the directories page opens the Directories page");
    settings.activatePage(ProjectSettings::eOptionPage::PageLogging);
    check(shown() == QStringLiteral("Log settings"), "the logging page opens the Log settings page");
    settings.activatePage(ProjectSettings::eOptionPage::PageDisplay);
    check(shown() == QStringLiteral("Display"), "the display page opens the Display page");
    settings.activatePage(ProjectSettings::eOptionPage::PageUser);
    check(shown() == QStringLiteral("User"), "the user page opens the User page");

    OptionPageUser* user{ settings.getSettingUser() };
    QLineEdit* name{ user != nullptr ? user->findChild<QLineEdit*>(QStringLiteral("userName")) : nullptr };
    check(name != nullptr, "the user page has a field for the name");
    if (name == nullptr)
        return;

    name->selectAll();
    name->insert(QStringLiteral("  Ann \t Lee "));
    check(user->isDataModified(), "typing a name changes the page");
    user->applyChanges();
    check(LusanApplication::getOptions().getUserName() == QStringLiteral("Ann Lee"), "the applied name is cleaned and kept");
    check(name->text() == QStringLiteral("Ann Lee"), "the field shows what was kept");
    settings.show();
    QApplication::processEvents();
    picture(settings, QStringLiteral("options-user"));

    {
        OptionsManager reread;
        reread.readOptions();
        check(reread.getUserName() == QStringLiteral("Ann Lee"), "the name is read back from the options file");
    }

    name->selectAll();
    name->insert(QString());
    user->applyChanges();
    {
        OptionsManager reread;
        reread.readOptions();
        check(reread.getUserName().isEmpty(), "an empty name is allowed and stays empty");
    }

    check(readFile(NELusanCommon::getOptionsFile()).contains("UserName") == false, "an empty name writes nothing into the options file");
}

int main(int argc, char* argv[])
{
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    gPictures = (argc > 1 ? QString::fromLocal8Bit(argv[1]) : QString());

    QTemporaryDir temp;
    check(temp.isValid(), "a temporary folder can be created");
    const QString root{ QDir::fromNativeSeparators(temp.path()) };

    testPersonName();
    testFiles(root);

    LusanApplication::getOptions().addWorkspace(root, QStringLiteral("author-test"), QString());
    MdiMainWindow window;
    window.resize(1400, 900);
    window.show();
    QApplication::processEvents();
    QMdiArea* area{ window.findChild<QMdiArea*>() };
    check(area != nullptr, "the window has an editor area");
    if (area != nullptr)
    {
        testSave(window, *area, root);
        for (QMdiSubWindow* sub : area->subWindowList())
        {
            MdiChild* child{ qobject_cast<MdiChild*>(sub->widget()) };
            if (child != nullptr)
            {
                child->setModified(false);
            }
        }
    }

    testOptions(window);

    std::printf("%s, %d checks, %d failures\n", (gFailures == 0 ? "PASS" : "FAIL"), gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
