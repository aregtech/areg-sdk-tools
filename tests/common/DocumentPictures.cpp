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
 *  \file        tests/common/DocumentPictures.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Saves the pictures of the application used in the documents. It opens the
 *               examples of the Areg SDK and a recorded log in the real main window.
 *
 *  Usage: lusan_document_pictures <Areg SDK examples> <log archive> <output directory>
 *
 *  \note    Run it by hand on a real display, so the text looks as in the application.
 *           The settings of the user are neither read nor changed.
 *
 ************************************************************************/

#include "tests/common/UiTestEnv.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/data/common/OptionsManager.hpp"
#include "lusan/view/common/MdiChild.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/common/NaviFileSystem.hpp"
#include "lusan/view/common/NaviOfflineLogsScopes.hpp"
#include "lusan/view/log/ScopeOutputViewer.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMGraphicsView.hpp"

#include <QDir>
#include <QDockWidget>
#include <QFile>
#include <QFileInfo>
#include <QRadioButton>
#include <QSettings>
#include <QSplitter>
#include <QStandardPaths>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTableView>
#include <QTreeView>

#include <cstdio>

namespace
{
    int     gFailures{ 0 };
    QString gOutput;

    void check(bool condition, const QString& what)
    {
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", qPrintable(what));
        }
    }

    //!< Gives the window time to finish the queued layouts, validations and loads.
    void settle(int ms = 700)
    {
        LusanTest::waitFor([]() { return false; }, ms);
    }

    void shoot(QWidget& widget, const QString& name)
    {
        settle();
        const QString path{ gOutput + QLatin1Char('/') + name + QStringLiteral(".png") };
        check(widget.grab().save(path, "PNG", 0), path);
        std::printf("%s\n", qPrintable(path));
    }

    MdiChild* openDocument(MdiMainWindow& window, const QString& path, const QString& page)
    {
        check(QFileInfo::exists(path) && window.openFile(path), path);
        settle();
        MdiChild* child{ window.getActiveWindow() };
        QTabWidget* pages{ child != nullptr ? child->findChild<QTabWidget*>() : nullptr };
        bool found{ page.isEmpty() };
        for (int i = 0; (pages != nullptr) && (i < pages->count()); ++i)
        {
            if (pages->tabText(i).trimmed() == page)
            {
                pages->setCurrentIndex(i);
                found = true;
            }
        }

        check(found, page);
        settle();
        return child;
    }

    //!< Shows the page with the given title in the Properties panel.
    void selectProperties(QWidget& panel, const QString& title)
    {
        for (QTabWidget* tabs : panel.findChildren<QTabWidget*>())
        {
            for (int i = 0; tabs->isVisible() && (i < tabs->count()); ++i)
            {
                if (tabs->tabText(i).startsWith(title))
                {
                    tabs->setCurrentIndex(i);
                    return;
                }
            }
        }

        check(false, title);
    }

    //!< Writes a copy of the document in which one text is replaced.
    void copyChanged(const QString& source, const QString& target, const QByteArray& before, const QByteArray& after)
    {
        QFile input{ source };
        QFile output{ target };
        check(input.open(QIODevice::ReadOnly) && output.open(QIODevice::WriteOnly), target);
        QByteArray text{ input.readAll() };
        check(text.contains(before), QString::fromUtf8(before));
        output.write(text.replace(before, after));
    }

    void closeDocument(MdiChild* child)
    {
        if (child != nullptr)
        {
            child->setModified(false);
            child->parentWidget()->close();
            QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
            settle(200);
        }
    }

    //!< Expands every entry and selects the one with the given text.
    void selectEntry(QWidget& page, const QString& text)
    {
        for (QTreeView* tree : page.findChildren<QTreeView*>())
        {
            if (tree->isVisible() && (tree->model() != nullptr))
            {
                tree->expandAll();
                const QModelIndexList found{ tree->model()->match(tree->model()->index(0, 0), Qt::DisplayRole, text, 1
                                                                 , Qt::MatchExactly | Qt::MatchRecursive) };
                if (found.isEmpty() == false)
                {
                    tree->setCurrentIndex(found.first());
                    return;
                }
            }
        }

        check(false, text);
    }
}

int main(int argc, char* argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
    {
#ifdef Q_OS_WIN
        qputenv("QT_QPA_PLATFORM", "windows");
#endif  // Q_OS_WIN
    }

    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    LusanApplication::setOrganizationName(QStringLiteral("AregtechTests"));
    LusanApplication::setApplicationName(QStringLiteral("lusan_document_pictures"));
    QSettings().clear();

    if (argc < 4)
    {
        std::printf("Usage: lusan_document_pictures <Areg SDK examples> <log archive> <output directory>\n");
        return 2;
    }

    const QString examples{ QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[1])) };
    const QString archive { QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[2])) };
    gOutput = QDir::fromNativeSeparators(QString::fromLocal8Bit(argv[3]));
    QDir().mkpath(gOutput);

    OptionsManager& options{ LusanApplication::getOptions() };
    options.addWorkspace(examples, QStringLiteral("examples"), QString());
    options.activateWorkspace(examples, QString());
    NEAppThemes::applyTheme(OptionsManager::eAppTheme::ModernLight);
    NELusanCommon::setSearchRoots(LusanApplication::getWorkspaceDirectories());

    const QString machine  { examples + QStringLiteral("/34_coffeemachine/services/CoffeeMaking.fsml") };
    const QString traffic  { examples + QStringLiteral("/19_pubfsm/services/TrafficLight.fsml") };
    const QString interface{ examples + QStringLiteral("/34_coffeemachine/services/CoffeeMachineService.siml") };

    MdiMainWindow window;
    window.setWorkspaceRoot(examples);
    window.resize(1500, 900);
    window.show();
    settle();

    QTreeView* files{ window.getNaviFileSystem().findChild<QTreeView*>() };
    if (files != nullptr)
    {
        files->expand(files->model()->index(0, 0));
    }

    // The whole window with a state machine, then the panels that describe its elements.
    MdiChild* child{ openDocument(window, traffic, QStringLiteral("Design")) };
    SMDesign* design{ window.activeDesignPage() };
    check(design != nullptr, QStringLiteral("the Design page"));
    if (design != nullptr)
    {
        design->navigateToIssue(47, eDocElementKind::State);
        settle();
        design->getView().zoomToFit();
        child->setModified(false);
        shoot(window, QStringLiteral("lusan-state-machine"));

        QDockWidget* properties{ design->findChild<QDockWidget*>(QStringLiteral("SMPropertiesDock")) };
        check(properties != nullptr, QStringLiteral("the Properties panel"));
        if (properties != nullptr)
        {
            design->setOutlineVisible(false);
            design->setPropertiesWidth(460);
            selectProperties(*properties, QStringLiteral("Enter"));
            shoot(*properties, QStringLiteral("fsm-operations"));
        }
    }

    closeDocument(child);

    child = openDocument(window, machine, QStringLiteral("Design"));
    design = window.activeDesignPage();
    if (design != nullptr)
    {
        design->navigateToIssue(99, eDocElementKind::Transition);
        settle();
        QDockWidget* properties{ design->findChild<QDockWidget*>(QStringLiteral("SMPropertiesDock")) };
        if (properties != nullptr)
        {
            design->setOutlineVisible(false);
            design->setPropertiesWidth(460);
            selectProperties(*properties, QStringLiteral("Conditions"));
            shoot(*properties, QStringLiteral("fsm-guard"));
        }
    }

    closeDocument(child);
    child = openDocument(window, machine, QStringLiteral("Methods"));
    if (child != nullptr)
    {
        selectEntry(*child, QStringLiteral("order"));
        shoot(*child, QStringLiteral("fsm-methods"));
    }

    closeDocument(child);

    // A transition that names a trigger the machine does not have.
    QTemporaryDir folder;
    const QString broken{ folder.filePath(QStringLiteral("TrafficLight.fsml")) };
    copyChanged(traffic, broken, "Stimulus=\"power_off\"", "Stimulus=\"switch_off\"");
    child = openDocument(window, broken, QStringLiteral("Design"));
    settle(1500);
    window.showValidationOutput(1);
    if (child != nullptr)
    {
        child->setModified(false);
        shoot(window, QStringLiteral("fsm-validation"));
    }

    closeDocument(child);

    child = openDocument(window, interface, QStringLiteral("Methods"));
    if (child != nullptr)
    {
        selectEntry(*child, QStringLiteral("order_drink"));
        shoot(window, QStringLiteral("lusan-service-interface"));
    }

    closeDocument(child);

    child = openDocument(window, QStringLiteral(LUSAN_TEST_DATA_DIR "/SharedTypes.dtml"), QStringLiteral("Data Types"));
    if (child != nullptr)
    {
        selectEntry(*child, QStringLiteral("Reading"));
        shoot(window, QStringLiteral("lusan-data-types"));
    }

    closeDocument(child);

    // Gives the panel below the documents more room.
    for (QWidget* widget = &window.getOutputScopeLogs(); widget != nullptr; widget = widget->parentWidget())
    {
        QSplitter* splitter{ qobject_cast<QSplitter*>(widget) };
        if ((splitter != nullptr) && (splitter->orientation() == Qt::Vertical) && (splitter->count() > 1))
        {
            splitter->setSizes({ 600, 300 });
        }
    }

    // The recorded log, with the calls of one selected entry in the panel below.
    WorkspaceEntry workspace{ options.getActiveWorkspace() };
    workspace.setDirLogs(QFileInfo(archive).absolutePath());
    options.updateWorkspace(workspace);
    window.showNaviPanel(NavigationDock::NaviOfflineLogs);
    child = openDocument(window, archive, QString());
    if (child != nullptr)
    {
        settle(2000);
        QTableView* logs{ child->findChild<QTableView*>() };
        const QModelIndexList found{ logs->model()->match(logs->model()->index(0, logs->model()->columnCount() - 1), Qt::DisplayRole
                                                         , QStringLiteral("TrafficLightFSM.start_traffic_control"), 1, Qt::MatchContains) };
        check(found.isEmpty() == false, QStringLiteral("the log entry of the call"));
        if (found.isEmpty() == false)
        {
            logs->selectRow(found.first().row());
            logs->setCurrentIndex(found.first());
            emit logs->doubleClicked(found.first());
            logs->scrollTo(found.first(), QAbstractItemView::PositionAtCenter);
            settle();
            for (QRadioButton* radio : window.findChildren<QRadioButton*>())
            {
                if (radio->isVisible() && (radio->text() == QStringLiteral("Session Sublogs")))
                {
                    radio->click();
                }
            }
        }

        shoot(window, QStringLiteral("lusan-offline-log"));
    }

    closeDocument(child);
    std::printf("Done: %d failures\n", gFailures);
    return (gFailures == 0) ? 0 : 1;
}
