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
 *  \file        tests/common/WindowLayoutTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       The Options dialog, the dialog of a new workspace and the Scope Output window
 *               show every control whole at any text size, and follow their size. The title of
 *               a group stays free in every theme.
 *
 *  Usage: lusan_window_layout_tests [folder for pictures]
 *
 ************************************************************************/

#include "lusan/app/LusanApplication.hpp"
#include "lusan/app/NEAppThemes.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/ProjectSettings.hpp"
#include "lusan/view/common/WorkspaceSetupDialog.hpp"
#include "lusan/view/log/ScopeOutputViewer.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QAbstractButton>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QGroupBox>
#include <QLabel>
#include <QLineEdit>
#include <QRadioButton>
#include <QScrollArea>
#include <QSettings>
#include <QStandardPaths>
#include <QStyleOptionGroupBox>
#include <QToolButton>
#include <QVBoxLayout>

#include <cstdio>
#include <memory>

namespace
{
    int     gChecks  { 0 };
    int     gFailures{ 0 };
    QString gShots;

    void check(bool condition, const QString& what)
    {
        ++gChecks;
        if (condition == false)
        {
            ++gFailures;
            std::printf("  [FAIL] %s\n", qPrintable(what));
        }
    }

    //!< The least room a control needs to show its content.
    QSize neededSize(const QWidget& control)
    {
        if (const QLabel* label{ qobject_cast<const QLabel*>(&control) }; (label != nullptr) && label->wordWrap())
            return QSize(0, label->heightForWidth(label->width()));

        // A long value scrolls in its field, and an icon has its own size.
        const QSize least{ control.minimumSizeHint() };
        if (qobject_cast<const QLineEdit*>(&control) != nullptr)
            return QSize(0, least.height());

        const QToolButton* tool{ qobject_cast<const QToolButton*>(&control) };
        return ((tool != nullptr) && (tool->toolButtonStyle() == Qt::ToolButtonIconOnly) ? QSize() : least);
    }

    //!< The widget that has to show the control whole: the content of a scrolled area, or the window.
    QWidget* frameOf(QWidget& control, QWidget& window)
    {
        for (QWidget* widget = &control; widget != &window; widget = widget->parentWidget())
        {
            const QWidget* port{ widget->parentWidget() };
            const QScrollArea* area{ port != nullptr ? qobject_cast<const QScrollArea*>(port->parentWidget()) : nullptr };
            if ((area != nullptr) && (area->widget() == widget))
                return widget;
        }

        return &window;
    }

    //!< Lists the controls that are cut, too small for their content, or drawn over each other.
    QStringList brokenControls(QWidget& window)
    {
        QStringList result;
        QList<QWidget*> controls;
        for (QWidget* widget : window.findChildren<QWidget*>())
        {
            const bool isControl{ (qobject_cast<QLabel*>(widget) != nullptr) || (qobject_cast<QAbstractButton*>(widget) != nullptr)
                                || (qobject_cast<QLineEdit*>(widget) != nullptr) || (qobject_cast<QComboBox*>(widget) != nullptr) };
            if (isControl && widget->isVisible() && (qobject_cast<QComboBox*>(widget->parentWidget()) == nullptr)
                && (qobject_cast<QLineEdit*>(widget->parentWidget()) == nullptr) && (widget->parentWidget()->inherits("QAbstractSpinBox") == false)
                && (widget->parentWidget()->inherits("QAbstractItemView") == false))
            {
                controls.append(widget);
            }
        }

        const auto placeOf = [&window](const QWidget* widget) { return QRect(widget->mapTo(&window, QPoint(0, 0)), widget->size()); };
        for (int i = 0; i < controls.size(); ++i)
        {
            QWidget* control{ controls[i] };
            const QAbstractButton* button{ qobject_cast<QAbstractButton*>(control) };
            const QLabel* label{ qobject_cast<QLabel*>(control) };
            const QString name{ button != nullptr ? button->text() : (label != nullptr ? label->text().left(40) : control->objectName()) };
            const QSize need{ neededSize(*control) };
            if ((need.width() > control->width()) || (need.height() > control->height()))
            {
                result.append(QStringLiteral("'%1' needs %2 x %3 and has %4 x %5").arg(name).arg(need.width()).arg(need.height()).arg(control->width()).arg(control->height()));
            }

            for (QWidget* parent = control; parent != frameOf(*control, window); parent = parent->parentWidget())
            {
                const QWidget* outer{ parent->parentWidget() };
                if (outer->rect().contains(QRect(control->mapTo(outer, QPoint(0, 0)), control->size())) == false)
                {
                    result.append(QStringLiteral("'%1' is cut at the edge").arg(name));
                    break;
                }
            }

            for (int k = i + 1; k < controls.size(); ++k)
            {
                const bool sameFrame{ frameOf(*control, window) == frameOf(*controls[k], window) };
                if (sameFrame && (control->isAncestorOf(controls[k]) == false) && placeOf(control).intersects(placeOf(controls[k])))
                {
                    result.append(QStringLiteral("'%1' is drawn over another control").arg(name));
                }
            }
        }

        return result;
    }

    void checkWhole(QWidget& window, const QString& name)
    {
        QApplication::processEvents();
        const QStringList broken{ brokenControls(window) };
        check(broken.isEmpty(), name + QStringLiteral(" shows every control whole"));
        for (const QString& line : broken)
        {
            std::printf("         %s\n", qPrintable(line));
        }

        if (gShots.isEmpty() == false)
        {
            LusanTest::pictureOf(window).save(gShots + QLatin1Char('/') + QString(name).replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9]+")), QStringLiteral("-")) + QStringLiteral(".png"));
        }
    }

    void checkGrows(QDialog& dialog, const QWidget& content, const QString& name)
    {
        const QSize before{ content.size() };
        dialog.resize(dialog.size() + QSize(200, 150));
        QApplication::processEvents();
        check((content.width() >= before.width() + 100) && (content.height() >= before.height() + 100), name + QStringLiteral(" gives new room to its content"));
        checkWhole(dialog, name + QStringLiteral(" made larger"));
    }

    //!< A group box that tells where its title is drawn.
    class TitledGroup : public QGroupBox
    {
    public:
        using QGroupBox::QGroupBox;

        QRect titlePlace() const
        {
            QStyleOptionGroupBox option;
            initStyleOption(&option);
            return style()->subControlRect(QStyle::CC_GroupBox, &option, QStyle::SC_GroupBoxLabel, this);
        }
    };

    //!< The content of a group starts below the title of the group.
    void testGroupTitles(MdiMainWindow& window)
    {
        std::printf("[group titles]\n");
        const QFont usual{ QApplication::font() };
        for (OptionsManager::eAppTheme theme : NEAppThemes::allThemes())
        {
            NEAppThemes::applyTheme(theme);
            for (int percent : { 100, 150, 200, 300 })
            {
                QFont font{ usual };
                font.setPointSizeF((usual.pointSizeF() * percent) / 100.0);
                QApplication::setFont(font);

                QDialog dialog(&window);
                TitledGroup* group{ new TitledGroup(QStringLiteral("Details:"), &dialog) };
                QLabel* content{ new QLabel(QStringLiteral("Name:"), group) };
                (new QVBoxLayout(group))->addWidget(content);
                (new QVBoxLayout(&dialog))->addWidget(group);
                dialog.show();
                QApplication::processEvents();

                const QRect title{ group->titlePlace() };
                const int   bottom{ title.top() + qMax(title.height(), group->fontMetrics().height()) };
                check(bottom <= content->y(), QStringLiteral("the title ends at %1 and the content starts at %2, text %3 percent, theme %4")
                                                .arg(bottom).arg(content->y()).arg(percent).arg(NEAppThemes::themeDisplayName(theme)));
            }
        }

        QApplication::setFont(usual);
    }

    //!< A theme gives the controls another height while the window is open.
    void testThemeChange(MdiMainWindow& window)
    {
        std::printf("[theme] changed while the window is open\n");
        ScopeOutputViewer scope(&window, nullptr);
        scope.resize(scope.fontMetrics().averageCharWidth() * 260, scope.fontMetrics().height() * 24);
        scope.show();
        for (OptionsManager::eAppTheme theme : NEAppThemes::allThemes())
        {
            NEAppThemes::applyTheme(theme);
            checkWhole(scope, QStringLiteral("Scope Output, theme ") + NEAppThemes::themeDisplayName(theme));
        }
    }

    void testWindows(MdiMainWindow& window, OptionsManager::eAppTheme theme, int percent)
    {
        const QString size{ QStringLiteral(" at %1 percent, %2").arg(percent).arg(NEAppThemes::themeDisplayName(theme)) };
        std::printf("[text %d%%, theme %s]\n", percent, qPrintable(NEAppThemes::themeDisplayName(theme)));
        {
            ProjectSettings dialog(&window);
            dialog.show();
            const QStackedWidget* pages{ dialog.findChild<QStackedWidget*>() };
            check(pages != nullptr, QStringLiteral("the Options dialog has its pages"));
            for (int page = 0; page < static_cast<int>(ProjectSettings::eOptionPage::PageCount); ++page)
            {
                dialog.activatePage(static_cast<ProjectSettings::eOptionPage>(page));
                checkWhole(dialog, QStringLiteral("Options page %1").arg(page) + size);
            }

            if (pages != nullptr)
            {
                checkGrows(dialog, *pages->parentWidget(), QStringLiteral("Options") + size);
            }
        }

        {
            WorkspaceSetupDialog dialog;
            dialog.show();
            checkWhole(dialog, QStringLiteral("New workspace") + size);
            const QWidget* text{ dialog.findChild<QWidget*>(QStringLiteral("workspaceEdit")) };
            check(text != nullptr, QStringLiteral("the dialog has the field of the description"));
            if (text != nullptr)
            {
                checkGrows(dialog, *text, QStringLiteral("New workspace") + size);
            }
        }

        // The toolbar has room for one row, then for less than one row.
        ScopeOutputViewer scope(&window, nullptr);
        for (int letters : { 260, 70 })
        {
            scope.resize(scope.fontMetrics().averageCharWidth() * letters, scope.fontMetrics().height() * 24);
            scope.show();
            checkWhole(scope, QStringLiteral("Scope Output %1 letters wide").arg(letters) + size);
        }

        for (const QToolButton* button : scope.findChildren<QToolButton*>())
        {
            const bool isDrawn{ (button->arrowType() != Qt::NoArrow) || (button->icon().pixmap(16).isNull() == false) };
            check(isDrawn, QStringLiteral("the button '%1' of the Scope Output has its picture").arg(button->objectName()));
            check(button->toolTip().isEmpty() == false, QStringLiteral("the button '%1' of the Scope Output has a tool tip").arg(button->objectName()));
        }

        check(scope.findChildren<QRadioButton*>().size() == 5, QStringLiteral("the Scope Output has its five choices"));
    }
}

int main(int argc, char* argv[])
{
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    LusanTest::prepareUiEnvironment();
    QStandardPaths::setTestModeEnabled(true);
    LusanApplication app(argc, argv);
    LusanApplication::setOrganizationName(QStringLiteral("AregtechTests"));
    LusanApplication::setApplicationName(QStringLiteral("lusan_window_layout_tests"));
    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
    if (argc > 1)
    {
        gShots = QString::fromLocal8Bit(argv[1]);
        QDir().mkpath(gShots);
    }

    {
        MdiMainWindow window;
        const QFont usual{ QApplication::font() };
        for (OptionsManager::eAppTheme theme : { OptionsManager::eAppTheme::SystemDefault, OptionsManager::eAppTheme::ModernLight })
        {
            NEAppThemes::applyTheme(theme);
            for (int percent : { 100, 125, 150, 200 })
            {
                QFont font{ usual };
                font.setPointSizeF((usual.pointSizeF() * percent) / 100.0);
                QApplication::setFont(font);
                testWindows(window, theme, percent);
            }

            QApplication::setFont(usual);
        }

        testGroupTitles(window);
        testThemeChange(window);
    }

    QSettings(QCoreApplication::organizationName(), QCoreApplication::applicationName()).clear();
    std::printf("%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
