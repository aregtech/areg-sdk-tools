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
 *  \file        tests/log/LogRowLinesTests.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan tests, the lines an extension draws under a log row.
 *
 ************************************************************************/

#include "lusan/model/log/LoggingModelBase.hpp"
#include "lusan/model/log/LogSearchModel.hpp"
#include "lusan/view/log/IELogRowLines.hpp"
#include "lusan/view/log/LogTableView.hpp"
#include "lusan/view/log/LogTextHighlight.hpp"
#include "lusan/view/log/LogViewerBase.hpp"

#include "tests/common/UiTestEnv.hpp"

#include <QApplication>
#include <QColor>
#include <QHash>
#include <QHeaderView>
#include <QHelpEvent>
#include <QImage>
#include <QItemSelectionModel>
#include <QList>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QStandardItemModel>
#include <QStyle>
#include <QStyleFactory>
#include <QToolTip>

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

    //!< The height of a row with no lines under it.
    constexpr int   RowHeight   { 20 };

    //!< The least height the table gives a row.
    constexpr int   RowLeast    { 10 };

    //!< The widths of the rail, time and message columns.
    constexpr int   RailWidth   { 18 };
    constexpr int   TimeWidth   { 100 };
    constexpr int   TextWidth   { 300 };

    //!< The rows of the test log, with the database ids 1 to RowCount.
    constexpr int   RowCount    { 8 };

    /**
     * \brief   Lines of a fixed height under the rows named at construction. It fills them with
     *          its colour, if it has one, and records what the table asks of it.
     **/
    class FixedLines : public IELogRowLines
    {
    public:
        FixedLines(const QHash<uint32_t, int>& heights, const QColor& colour)
            : mHeights(heights)
            , mColour(colour)
        {
        }

        int rowLinesHeight(uint32_t rowId, int textWidth) const override
        {
            mTextWidth = textWidth;
            return mHeights.value(rowId, 0);
        }

        void paintRowLines(QPainter& painter, uint32_t rowId, const sArea& area) const override
        {
            mPainted.append(rowId);
            mPaintedAreas.append(area);
            if (mColour.isValid())
            {
                painter.fillRect(area.rect, mColour);
            }
        }

        bool rowLinesPressed(uint32_t rowId, const QPoint& /*pos*/, const sArea& area) override
        {
            mPressed.append(rowId);
            mPressedArea = area;
            return true;
        }

        bool rowLinesDoubleClicked(uint32_t rowId, const QPoint& /*pos*/, const sArea& /*area*/) override
        {
            mDoubled.append(rowId);
            return mUseDouble;
        }

        QString rowLinesToolTip(uint32_t rowId, const QPoint& /*pos*/, const sArea& /*area*/) const override
        {
            mAskedTip.append(rowId);
            return mTip;
        }

        void populateRowLinesMenu(QMenu& menu, uint32_t rowId, const QPoint& /*pos*/, const sArea& area) override
        {
            mMenuRows.append(rowId);
            mMenuArea = area;
            menu.addAction(mMenuEntry);
        }

        QHash<uint32_t, int>            mHeights;
        QColor                          mColour;
        bool                            mUseDouble  { false };
        QString                         mTip        { };
        mutable int                     mTextWidth  { -1 };
        mutable QList<uint32_t>         mPainted    { };
        mutable QList<sArea>            mPaintedAreas{ };
        QList<uint32_t>                 mPressed    { };
        sArea                           mPressedArea{ };
        QList<uint32_t>                 mDoubled    { };
        mutable QList<uint32_t>         mAskedTip   { };
        QString                         mMenuEntry  { };
        QList<uint32_t>                 mMenuRows   { };
        sArea                           mMenuArea   { };
    };

    //! Returns a model of RowCount rows in three columns. Row r has the database id r + 1.
    QStandardItemModel* makeModel(QObject* parent)
    {
        QStandardItemModel* model{ new QStandardItemModel(RowCount, 3, parent) };
        for (int row = 0; row < RowCount; ++row)
        {
            for (int column = 0; column < 3; ++column)
            {
                QStandardItem* item{ new QStandardItem(column == 2 ? QStringLiteral("WWWWWWWWWWWW") : QString()) };
                item->setData(QVariant(static_cast<uint32_t>(row + 1)), LoggingModelBase::RowIdRole);
                model->setItem(row, column, item);
            }
        }

        return model;
    }

    //! Sends a mouse event of the left button to the viewport of the table.
    void mouse(LogTableView& table, QEvent::Type type, const QPoint& pos)
    {
        QWidget* port{ table.viewport() };
        QMouseEvent event(type, QPointF(pos), QPointF(port->mapToGlobal(pos))
                         , Qt::MouseButton::LeftButton
                         , (type == QEvent::Type::MouseButtonRelease) ? Qt::MouseButton::NoButton : Qt::MouseButton::LeftButton
                         , Qt::KeyboardModifier::NoModifier);
        QApplication::sendEvent(port, &event);
    }

    //! Returns true if the image has a dark pixel inside the rectangle.
    bool hasInk(const QImage& image, const QRect& rect)
    {
        const QRect inside{ rect.intersected(image.rect()) };
        for (int y = inside.top(); y <= inside.bottom(); ++y)
        {
            for (int x = inside.left(); x <= inside.right(); ++x)
            {
                if (QColor(image.pixel(x, y)).lightness() < 100)
                    return true;
            }
        }

        return false;
    }

    //! Measures the rows on screen, one line each, as a log window without word wrap does.
    void measure(LogTableView& table)
    {
        LogViewerBase::measureShownRows(&table, 2, RowHeight, 4, false);
    }
}

int main(int argc, char* argv[])
{
    LusanTest::silenceAbortDialog();
    LusanTest::prepareUiEnvironment();

    QApplication app(argc, argv);
    QApplication::setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    QApplication::setPalette(QApplication::style()->standardPalette());

    const LogSearchModel::sFoundPos nothing{ };
    LogTableView table;
    table.setModel(makeModel(&table));
    table.setItemDelegate(new LogTextHighlight(nothing, &table));
    table.setShowGrid(false);
    table.setSelectionBehavior(QAbstractItemView::SelectionBehavior::SelectRows);
    table.setSelectionMode(QAbstractItemView::SelectionMode::ExtendedSelection);
    table.verticalHeader()->hide();
    table.verticalHeader()->setSectionResizeMode(QHeaderView::ResizeMode::Fixed);
    table.verticalHeader()->setMinimumSectionSize(RowLeast);
    table.verticalHeader()->setDefaultSectionSize(RowHeight);
    table.horizontalHeader()->setStretchLastSection(false);
    table.setColumnWidth(0, RailWidth);
    table.setColumnWidth(1, TimeWidth);
    table.setColumnWidth(2, TextWidth);
    table.setRowLinesColumn(2);
    table.resize(RailWidth + TimeWidth + TextWidth + 60, 400);
    table.show();
    QApplication::processEvents();

    const int fullWidth{ RailWidth + TimeWidth + TextWidth };
    const int textLeft{ RailWidth + TimeWidth };

    std::printf("[rows] a table without lines keeps its rows as they are\n");
    {
        CHECK(table.hasRowLines() == false);
        measure(table);
        for (int row = 0; row < RowCount; ++row)
        {
            CHECK(table.rowHeight(row) == RowHeight);
            CHECK(table.shownLinesHeight(row) == 0);
        }

        CHECK(table.rowIdAt(2) == 3u);
        CHECK(table.rowIdAt(-1) == 0u);
        CHECK(table.rowIdAt(RowCount) == 0u);
    }

    FixedLines red({ { 3u, 30 } }, QColor(Qt::GlobalColor::red));
    std::printf("[rows] a row grows by the height of its lines\n");
    {
        table.addRowLines(&red);
        table.addRowLines(&red);
        CHECK(table.hasRowLines());
        measure(table);
        CHECK(table.rowHeight(2) == RowHeight + 30);
        CHECK(table.rowHeight(1) == RowHeight);
        CHECK(table.rowHeight(3) == RowHeight);
        CHECK(table.rowLinesHeight(2) == 30);
        CHECK(table.shownLinesHeight(2) == 30);
        // The text width runs from the left edge of the message column to the end of the table.
        CHECK(red.mTextWidth == fullWidth - textLeft);
    }

    std::printf("[paint] the lines take the part below the row, across all columns\n");
    {
        red.mPainted.clear();
        red.mPaintedAreas.clear();
        const QImage image{ table.viewport()->grab().toImage() };
        CHECK(red.mPainted.size() == 1);
        CHECK(red.mPainted.value(0) == 3u);
        const QRect expected(0, table.rowViewportPosition(2) + RowHeight, fullWidth, 30);
        const IELogRowLines::sArea area{ red.mPaintedAreas.value(0) };
        CHECK(area.rect == expected);
        CHECK(area.textLeft == textLeft);
        CHECK(area.selected == false);
        CHECK(QColor(image.pixel(expected.center())) == QColor(Qt::GlobalColor::red));
        CHECK(QColor(image.pixel(textLeft + 20, table.rowViewportPosition(2) + (RowHeight / 2))) != QColor(Qt::GlobalColor::red));
    }

    std::printf("[paint] the row keeps its own text above its lines\n");
    {
        red.mColour = QColor();
        const QImage image{ table.viewport()->grab().toImage() };
        const int top{ table.rowViewportPosition(2) };
        CHECK(hasInk(image, QRect(textLeft, top, TextWidth, RowHeight)));
        CHECK(hasInk(image, QRect(textLeft, top + RowHeight, TextWidth, 30)) == false);
        red.mColour = QColor(Qt::GlobalColor::red);
    }

    FixedLines blue({ { 3u, 12 }, { 5u, 12 } }, QColor(Qt::GlobalColor::blue));
    std::printf("[paint] lines added later stand below the lines added before\n");
    {
        table.addRowLines(&blue);
        measure(table);
        CHECK(table.rowHeight(2) == RowHeight + 42);
        CHECK(table.rowHeight(4) == RowHeight + 12);

        red.mPaintedAreas.clear();
        blue.mPaintedAreas.clear();
        blue.mPainted.clear();
        table.viewport()->grab();
        const int top{ table.rowViewportPosition(2) };
        CHECK(red.mPaintedAreas.size() == 1);
        CHECK(red.mPaintedAreas.value(0).rect == QRect(0, top + RowHeight, fullWidth, 30));
        CHECK(blue.mPainted.size() == 2);
        CHECK(blue.mPaintedAreas.value(0).rect == QRect(0, top + RowHeight + 30, fullWidth, 12));
        CHECK(blue.mPaintedAreas.value(1).rect == QRect(0, table.rowViewportPosition(4) + RowHeight, fullWidth, 12));
    }

    std::printf("[mouse] a press on the lines selects the row and reaches the lines under the mouse\n");
    {
        const int top{ table.rowViewportPosition(2) };
        const QPoint onRed(textLeft + 10, top + RowHeight + 5);
        mouse(table, QEvent::Type::MouseButtonPress, onRed);
        mouse(table, QEvent::Type::MouseButtonRelease, onRed);
        CHECK(red.mPressed == QList<uint32_t>{ 3u });
        CHECK(blue.mPressed.isEmpty());
        CHECK(red.mPressedArea.selected);
        CHECK(table.selectionModel()->isRowSelected(2, QModelIndex()));

        const QPoint onBlue(textLeft + 10, top + RowHeight + 35);
        mouse(table, QEvent::Type::MouseButtonPress, onBlue);
        mouse(table, QEvent::Type::MouseButtonRelease, onBlue);
        CHECK(blue.mPressed == QList<uint32_t>{ 3u });
        CHECK(red.mPressed.size() == 1);

        const QPoint onRow(textLeft + 10, top + 5);
        mouse(table, QEvent::Type::MouseButtonPress, onRow);
        mouse(table, QEvent::Type::MouseButtonRelease, onRow);
        CHECK(red.mPressed.size() == 1);
        CHECK(blue.mPressed.size() == 1);
    }

    std::printf("[mouse] a double-click the lines use is not a double-click on the row\n");
    {
        int rowDoubles{ 0 };
        QObject::connect(&table, &QAbstractItemView::doubleClicked, &table, [&rowDoubles](const QModelIndex&) { ++rowDoubles; });

        const int top{ table.rowViewportPosition(2) };
        const QPoint onRed(textLeft + 10, top + RowHeight + 5);
        red.mUseDouble = true;
        mouse(table, QEvent::Type::MouseButtonPress, onRed);
        mouse(table, QEvent::Type::MouseButtonRelease, onRed);
        mouse(table, QEvent::Type::MouseButtonDblClick, onRed);
        mouse(table, QEvent::Type::MouseButtonRelease, onRed);
        CHECK(red.mDoubled == QList<uint32_t>{ 3u });
        CHECK(rowDoubles == 0);

        const QPoint onBlue(textLeft + 10, top + RowHeight + 35);
        blue.mUseDouble = false;
        mouse(table, QEvent::Type::MouseButtonPress, onBlue);
        mouse(table, QEvent::Type::MouseButtonRelease, onBlue);
        mouse(table, QEvent::Type::MouseButtonDblClick, onBlue);
        mouse(table, QEvent::Type::MouseButtonRelease, onBlue);
        CHECK(blue.mDoubled == QList<uint32_t>{ 3u });
        CHECK(rowDoubles == 1);
    }

    std::printf("[tooltip] the tooltip comes from the lines under the mouse\n");
    {
        const int top{ table.rowViewportPosition(2) };
        const QPoint onRed(textLeft + 10, top + RowHeight + 5);
        red.mTip = QStringLiteral("the note of the line");
        QHelpEvent help(QEvent::Type::ToolTip, onRed, table.viewport()->mapToGlobal(onRed));
        CHECK(QApplication::sendEvent(table.viewport(), &help));
        CHECK(red.mAskedTip == QList<uint32_t>{ 3u });
        CHECK(QToolTip::text() == red.mTip);
        CHECK(blue.mAskedTip.isEmpty());
        QToolTip::hideText();
    }

    std::printf("[menu] the menu of a row opened on its lines gets the entries of the lines under the mouse\n");
    {
        const int top{ table.rowViewportPosition(2) };
        red.mMenuEntry = QStringLiteral("red entry");
        blue.mMenuEntry = QStringLiteral("blue entry");

        QMenu onBlue;
        table.populateLinesMenu(onBlue, QPoint(textLeft + 10, top + RowHeight + 35));
        CHECK(onBlue.actions().size() == 1);
        CHECK((onBlue.actions().size() == 1) && (onBlue.actions().first()->text() == blue.mMenuEntry));
        CHECK(blue.mMenuRows == QList<uint32_t>{ 3u });
        CHECK(blue.mMenuArea.rect == QRect(0, top + RowHeight + 30, fullWidth, 12));
        CHECK(red.mMenuRows.isEmpty());

        QMenu onRow;
        table.populateLinesMenu(onRow, QPoint(textLeft + 10, top + 5));
        table.populateLinesMenu(onRow, QPoint(textLeft + 10, table.rowViewportPosition(1) + 5));
        CHECK(onRow.actions().isEmpty());
        CHECK(red.mMenuRows.isEmpty());
        CHECK(blue.mMenuRows.size() == 1);
    }

    std::printf("[rows] lines that grow before the rows are measured never cover the row\n");
    {
        red.mHeights.insert(3u, 80);
        CHECK(table.rowLinesHeight(2) == 92);
        CHECK(table.shownLinesHeight(2) == table.rowHeight(2) - RowLeast);
        measure(table);
        CHECK(table.rowHeight(2) == RowHeight + 92);
        CHECK(table.shownLinesHeight(2) == 92);
        red.mHeights.insert(3u, 30);
    }

    std::printf("[rows] a wrapped row grows by its message and by its lines\n");
    {
        const QString text(QStringLiteral("a long message ").repeated(30));
        table.model()->setData(table.model()->index(2, 2), text);
        LogViewerBase::measureShownRows(&table, 2, RowHeight, 4, true);
        const int message{ qMax(RowHeight, LogTextHighlight::wrappedHeight(text, QFontMetrics(table.font()), TextWidth - 6, 4)) };
        CHECK(message > RowHeight);
        CHECK(table.rowHeight(2) == message + 42);
        CHECK(table.rowHeight(1) == RowHeight);
    }

    std::printf("[rows] removed lines are no longer asked or drawn\n");
    {
        table.removeRowLines(&red);
        table.removeRowLines(&blue);
        table.removeRowLines(&blue);
        CHECK(table.hasRowLines() == false);
        CHECK(table.rowLinesHeight(2) == 0);
        CHECK(table.shownLinesHeight(2) == 0);
        red.mPainted.clear();
        blue.mPainted.clear();
        table.viewport()->grab();
        CHECK(red.mPainted.isEmpty());
        CHECK(blue.mPainted.isEmpty());
    }

    std::printf("Checks: %d, Failures: %d\n", gChecks, gFailures);
    return (gFailures == 0 ? 0 : 1);
}
