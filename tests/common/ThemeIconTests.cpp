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
 *  \file        tests/common/ThemeIconTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       An icon follows the theme after it has been handed out, and the unit a
 *               measured time is written in follows the setting.
 *
 *  Self-contained (no external test framework), matching DocSchemaTests.cpp.
 *
 ************************************************************************/

#include "lusan/common/NELusanCommon.hpp"
#include "lusan/common/NETimeUnits.hpp"
#include "lusan/view/common/MdiArea.hpp"

#include <QAction>
#include <QApplication>
#include <QImage>
#include <QPalette>
#include <QPixmap>
#include <QSet>
#include <QString>
#include <QStringList>
#include <cmath>
#include <cstdio>

//////////////////////////////////////////////////////////////////////////
// Minimal assertion harness
//////////////////////////////////////////////////////////////////////////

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

#define CHECK(expr)     check((expr), #expr)

    //!< An icon the application ships and draws on a toolbar. The name is the alias the
    //!< resource file gives it, which is what every call site uses.
    const QString ToolbarIcon{ QStringLiteral(":/icons/Update Item") };

    //!< The mean lightness of the ink of a rendered icon. Fully clear pixels are skipped,
    //!< so the value describes the mark rather than the empty room around it.
    int inkLightness(const QIcon& icon, int extent)
    {
        const QImage image{ icon.pixmap(QSize(extent, extent), 1.0).toImage().convertToFormat(QImage::Format_ARGB32) };
        qint64 total{ 0 };
        qint64 count{ 0 };
        for (int y = 0; y < image.height(); ++y)
        {
            for (int x = 0; x < image.width(); ++x)
            {
                const QColor pixel{ image.pixelColor(x, y) };
                if (pixel.alpha() < 32)
                    continue;

                total += pixel.lightness();
                ++count;
            }
        }

        return count != 0 ? static_cast<int>(total / count) : -1;
    }
}

//////////////////////////////////////////////////////////////////////////
// The icon follows the theme after it was handed out
//////////////////////////////////////////////////////////////////////////

// The defect: the ink used to be baked into the pixmaps when the icon was loaded, so an icon
// already sitting on a QAction kept the ink of the theme that was active at that moment.
void testIconFollowsThemeAfterHandOut()
{
    std::printf("[icons] one icon, two themes, no reload\n");

    NELusanCommon::setIconsForDarkTheme(false);
    QAction action;
    action.setIcon(NELusanCommon::loadIcon(ToolbarIcon, NELusanCommon::SizeToolbar));

    const int onLight{ inkLightness(action.icon(), NELusanCommon::SizeToolbar.height()) };
    CHECK(onLight >= 0);

    // Nothing is loaded again and nothing is assigned: only the theme changes.
    NELusanCommon::setIconsForDarkTheme(true);
    const int onDark{ inkLightness(action.icon(), NELusanCommon::SizeToolbar.height()) };
    CHECK(onDark >= 0);

    CHECK(onDark > onLight);
    CHECK(onLight < 128);
    CHECK(onDark > 128);

    // And back, so the light theme is not a one-way door.
    NELusanCommon::setIconsForDarkTheme(false);
    CHECK(inkLightness(action.icon(), NELusanCommon::SizeToolbar.height()) == onLight);
}

// The extent named when the icon is loaded does not fix what it can be drawn at. An icon
// loaded small still renders at every size the tool asks for, in both themes.
// The marks are drawn on a 24 grid, so a request above that returns the grid size; the
// check is against what the icon reports, not against the request.
void testIconRendersAtEveryExtent()
{
    std::printf("[icons] the load extent does not fix the draw extent\n");

    const QIcon icon{ NELusanCommon::loadIcon(ToolbarIcon, NELusanCommon::SizeSmall) };
    CHECK(icon.isNull() == false);

    for (bool isDark : { false, true })
    {
        NELusanCommon::setIconsForDarkTheme(isDark);
        for (int extent : { 12, 16, 20, 24, 32, 48, 64 })
        {
            const QSize asked{ extent, extent };
            const QPixmap pixmap{ icon.pixmap(asked) };
            // Sizes are compared in device independent pixels: on a scaled display the pixmap
            // itself carries more physical pixels than the extent that was asked for.
            const QSize given{ pixmap.deviceIndependentSize().toSize() };
            CHECK(pixmap.isNull() == false);
            CHECK(given.width() <= extent);
            CHECK(given.width() == given.height());
        }

        // The sizes the toolbars, the menus and the item views draw at come back exact.
        for (const QSize& size : { NELusanCommon::SizeSmall, NELusanCommon::SizeToolbar, NELusanCommon::SizeMiddle })
        {
            CHECK(icon.pixmap(size).deviceIndependentSize().toSize() == size);
        }
    }

    NELusanCommon::setIconsForDarkTheme(false);
}

// A file that is not there stays a null icon rather than becoming an empty engine that
// every view then asks to draw.
void testMissingFileStaysNull()
{
    std::printf("[icons] a missing file stays a null icon\n");
    CHECK(NELusanCommon::loadIcon(QStringLiteral(":/icons/there is no such icon")).isNull());
}

//////////////////////////////////////////////////////////////////////////
// The unit a measured time is written in
//////////////////////////////////////////////////////////////////////////

void testTimeUnitFormatting()
{
    std::printf("[units] one measurement, three units\n");

    const uint64_t measured{ 1240u };

    // The reader sees the real symbol of the unit, so the number is checked against the
    // suffix the unit itself reports rather than against a spelling written out here.
    NETimeUnits::setUnit(NETimeUnits::eTimeUnit::UnitMicro);
    const QString micro{ NETimeUnits::unitSuffix(NETimeUnits::eTimeUnit::UnitMicro) };
    CHECK(NETimeUnits::duration(measured) == (QStringLiteral("1240 ") + micro));
    CHECK(NETimeUnits::offset(-measured) == (QStringLiteral("-1240 ") + micro));

    NETimeUnits::setUnit(NETimeUnits::eTimeUnit::UnitMilli);
    CHECK(NETimeUnits::duration(measured) == QStringLiteral("1.240 ms"));

    NETimeUnits::setUnit(NETimeUnits::eTimeUnit::UnitSecond);
    CHECK(NETimeUnits::duration(measured) == QStringLiteral("0.001240 s"));

    NETimeUnits::setUnit(NETimeUnits::DefaultUnit);
    CHECK(NETimeUnits::unit() == NETimeUnits::eTimeUnit::UnitMicro);
    CHECK(NETimeUnits::offset(0) == (QStringLiteral("+0 ") + micro));
}

// The stored name survives a round trip, and an options file written by an older build,
// which carries no unit at all, opens on microseconds.
void testTimeUnitKeys()
{
    std::printf("[units] the stored name round trips\n");

    for (NETimeUnits::eTimeUnit unit : { NETimeUnits::eTimeUnit::UnitMicro
                                       , NETimeUnits::eTimeUnit::UnitMilli
                                       , NETimeUnits::eTimeUnit::UnitSecond })
    {
        CHECK(NETimeUnits::unitFromKey(NETimeUnits::unitKey(unit)) == unit);
        CHECK(NETimeUnits::unitName(unit).isEmpty() == false);
    }

    CHECK(NETimeUnits::unitFromKey(QStringLiteral("MILLISECONDS")) == NETimeUnits::eTimeUnit::UnitMilli);
    CHECK(NETimeUnits::unitFromKey(QString()) == NETimeUnits::DefaultUnit);
    CHECK(NETimeUnits::unitFromKey(QStringLiteral("Fortnights")) == NETimeUnits::DefaultUnit);
}

//////////////////////////////////////////////////////////////////////////
// The editor area follows the theme
//////////////////////////////////////////////////////////////////////////

//!< A palette that stands for one theme, as far as the editor area is concerned.
static QPalette areaPalette(const QColor& ground)
{
    QPalette palette;
    palette.setColor(QPalette::ColorRole::Dark, ground);
    palette.setColor(QPalette::ColorRole::Window, ground);
    return palette;
}

static void testEditorAreaFollowsTheTheme(void)
{
    std::printf("[editor area] the background follows the palette, not the build order\n");

    const QColor light{ QStringLiteral("#f3f5f9") };
    const QColor dark { QStringLiteral("#1b1e24") };
    const QColor blue { QStringLiteral("#0d1526") };

    // A new application palette is posted, not delivered on the spot, so each step turns
    // the loop once before it reads the answer.
    auto wear = [](const QColor& ground)
    {
        QApplication::setPalette(areaPalette(ground));
        QApplication::processEvents();
    };

    // Built while one theme is in force, then handed three more. QMdiArea copies the brush
    // out of the palette in its constructor and paints with the copy from then on, so an
    // area that does not re-take it keeps the colours it was born under for the session.
    wear(light);
    MdiArea area;
    check(area.background().color().rgb() == light.rgb(), "the area opens in the theme in force");

    wear(dark);
    check(area.background().color().rgb() == dark.rgb(), "a theme change reaches the area");

    wear(blue);
    check(area.background().color().rgb() == blue.rgb(), "the next theme reaches it as well");

    wear(light);
    check(area.background().color().rgb() == light.rgb(), "and so does the way back");
}

//////////////////////////////////////////////////////////////////////////
// The icons of the document elements
//////////////////////////////////////////////////////////////////////////

//!< Returns the colour of the most opaque pixel, invalid if the picture is empty.
static QColor inkOf(const QIcon& icon, QIcon::Mode mode)
{
    const QImage image{ icon.pixmap(QSize(64, 64), mode).toImage().convertToFormat(QImage::Format_ARGB32) };
    QRgb best{ 0u };
    for (int y = 0; y < image.height(); ++y)
    {
        for (int x = 0; x < image.width(); ++x)
        {
            best = (qAlpha(image.pixel(x, y)) > qAlpha(best) ? image.pixel(x, y) : best);
        }
    }

    return (qAlpha(best) > 0 ? QColor::fromRgb(best) : QColor());
}

//!< Contrast of two colours as WCAG 2 defines it, from 1 to 21.
static double contrast(const QColor& first, const QColor& second)
{
    auto luminance = [](const QColor& color)
    {
        auto channel = [](double value) { return (value <= 0.04045 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4)); };
        return 0.2126 * channel(color.redF()) + 0.7152 * channel(color.greenF()) + 0.0722 * channel(color.blueF());
    };

    const double one{ luminance(first) + 0.05 };
    const double two{ luminance(second) + 0.05 };
    return (one > two ? one / two : two / one);
}

static void testElementIconsAreReadable(void)
{
    std::printf("[element icons] readable on every ground, and in the colour of the text on a selected row\n");

    const QPalette before{ QApplication::palette() };
    for (const char* name : { "data method request", "data method response", "data method broadcast", "data method param", "data-attribute"
                            , "sm method trigger", "sm method action", "sm method condition", "sm-event", "sm-timer"
                            , "data-constant", "data type container", "data type enum", "data type enum field", "data type import", "data type struct field"
                            , "log-prio-debug", "log-prio-info", "log-prio-warning", "log-prio-error", "log-prio-fatal", "log-prio-scope"
                            , "doc-service", "doc-state-machine", "doc-data-types", "nav-live-logs", "nav-offline-logs" })
    {
        const QIcon icon{ NELusanCommon::loadIcon(QStringLiteral(":/icons/") + QLatin1String(name)) };

        // WCAG 2 asks for a contrast of at least 3 for graphics.
        NELusanCommon::setIconsForDarkTheme(false);
        check(contrast(inkOf(icon, QIcon::Mode::Normal), QColor(Qt::GlobalColor::white)) >= 3.0, name);
        NELusanCommon::setIconsForDarkTheme(true);
        check(contrast(inkOf(icon, QIcon::Mode::Normal), QColor(QStringLiteral("#1b1e24"))) >= 3.0, name);
        NELusanCommon::setIconsForDarkTheme(false);

        for (const QColor& text : { QColor(Qt::GlobalColor::white), QColor(Qt::GlobalColor::black) })
        {
            QPalette palette{ before };
            palette.setColor(QPalette::ColorRole::HighlightedText, text);
            QApplication::setPalette(palette);
            check(inkOf(icon, QIcon::Mode::Selected).rgb() == text.rgb(), name);
        }

        QApplication::setPalette(before);
    }
}

static void testDocumentIconsHaveOwnColours(void)
{
    std::printf("[document icons] every kind of document and log has its own colour in both themes\n");

    for (const bool isDark : { false, true })
    {
        NELusanCommon::setIconsForDarkTheme(isDark);
        QSet<QRgb> inks;
        const QStringList names{ QStringLiteral("doc-service"), QStringLiteral("doc-state-machine"), QStringLiteral("doc-data-types")
                               , QStringLiteral("nav-live-logs"), QStringLiteral("nav-offline-logs") };
        for (const QString& name : names)
        {
            inks.insert(inkOf(NELusanCommon::loadIcon(QStringLiteral(":/icons/") + name), QIcon::Mode::Normal).rgb());
        }

        check(inks.size() == names.size(), "no two kinds share a colour");
    }

    NELusanCommon::setIconsForDarkTheme(false);
}

//////////////////////////////////////////////////////////////////////////
// main
//////////////////////////////////////////////////////////////////////////

int main(int argc, char* argv[])
{
    QApplication app(argc, argv);

    std::printf("Theme icon and time unit tests\n");
    testIconFollowsThemeAfterHandOut();
    testIconRendersAtEveryExtent();
    testMissingFileStaysNull();
    testTimeUnitFormatting();
    testTimeUnitKeys();
    testEditorAreaFollowsTheTheme();
    testElementIconsAreReadable();
    testDocumentIconsHaveOwnColours();

    std::printf("\n%d checks, %d failures\n", gChecks, gFailures);
    return (gFailures == 0) ? 0 : 1;
}
