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
 *  \file        lusan/common/NELusanCommon.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, Dialog to select folder.
 *
 ************************************************************************/

#include "lusan/common/NELusanCommon.hpp"

#include <QTemporaryFile>
#include <QSaveFile>
#include <QFile>
#include <QCoreApplication>
#include <QAbstractItemView>
#include <QApplication>
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QComboBox>
#include <QFileInfo>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QIconEngine>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QHash>
#include <QImage>
#include <QPainter>
#include <QPen>
#include <QPixmap>
#include <QRegularExpression>
#include <QRegularExpressionValidator>
#include <QScreen>
#include <QStandardPaths>
#include <QStyle>
#include <QStyleOptionToolButton>
#include <QToolButton>
#include <QMenu>

const QStringList NELusanCommon::FILTERS
{
      QStringLiteral("Service Interface Files (*.siml)")
    , QStringLiteral("State Machine Files (*.fsml)")
    , QStringLiteral("Data Type Files (*.dtml)")
    , QStringLiteral("Log Files (*.logs)")
    , QStringLiteral("All Files (*.*)")
};

const QString    NELusanCommon::APPLICATION    { "lusan" };
const QString    NELusanCommon::ORGANIZATION   { "Aregtech" };
const QString    NELusanCommon::OPTIONS        { "lusan.opt" };
const QString    NELusanCommon::INIT_FILE      { "config/lusan.init" };


namespace
{
    bool _darkThemeIcons{ false };

    //!< Lightens dark strokes so monochrome icons stay visible on dark backgrounds.
    QImage adaptImageToDark(QImage image)
    {
        image = image.convertToFormat(QImage::Format_ARGB32);
        const int height = image.height();
        const int width  = image.width();
        for (int y = 0; y < height; ++y)
        {
            QRgb* line = reinterpret_cast<QRgb*>(image.scanLine(y));
            for (int x = 0; x < width; ++x)
            {
                const QRgb rgba = line[x];
                if (qAlpha(rgba) == 0)
                    continue;

                QColor color = QColor::fromRgba(rgba);
                int hue{ 0 }, sat{ 0 }, light{ 0 }, alpha{ 0 };
                color.getHsl(&hue, &sat, &light, &alpha);
                if (light < 128)
                {
                    color.setHsl(hue, sat, 255 - light, alpha);
                    line[x] = color.rgba();
                }
            }
        }

        return image;
    }

    //!< Returns the ink that a file icon of one colour names for the dark themes, invalid if it names none.
    QColor darkInkOf(const QString& fileName)
    {
        static const QRegularExpression _ink{ QStringLiteral("data-dark-color=\"(#[0-9a-fA-F]{6})\"") };
        QFile file(fileName);
        if (file.open(QFile::OpenModeFlag::ReadOnly) == false)
            return QColor();

        const QRegularExpressionMatch found{ _ink.match(QString::fromUtf8(file.readAll())) };
        return (found.hasMatch() ? QColor(found.captured(1)) : QColor());
    }

    //!< Gives all pixels of the picture one ink and keeps their opacity.
    void inkPixmap(QPixmap& pixmap, const QColor& ink)
    {
        QPainter painter(&pixmap);
        painter.setCompositionMode(QPainter::CompositionMode::CompositionMode_SourceIn);
        painter.fillRect(QRectF(QPointF(0.0, 0.0), pixmap.deviceIndependentSize()), ink);
    }

    /**
     * \brief   Draws a file icon with the ink the active theme asks for. The choice is made
     *          at every paint, so a theme change reaches an icon that is already handed to a
     *          menu, a toolbar or a view. An icon that names its ink for the dark themes has
     *          one colour, and takes the colour of the text on a selected row.
     **/
    class ThemedIconEngine : public QIconEngine
    {
    public:
        explicit ThemedIconEngine(const QString& fileName)
            : QIconEngine   ( )
            , mFileName     ( fileName )
            , mSource       ( fileName )
            , mDarkInk      ( darkInkOf(fileName) )
            , mSelectedInk  ( )
            , mCache        ( )
        {
        }

        void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
        {
            if ((painter == nullptr) || rect.isEmpty())
                return;

            const qreal ratio{ painter->device() != nullptr ? painter->device()->devicePixelRatioF() : 1.0 };
            const QPixmap ready{ scaledPixmap(rect.size(), mode, state, ratio) };
            if (ready.isNull())
                return;

            const QSize extent{ ready.deviceIndependentSize().toSize() };
            painter->drawPixmap(QStyle::alignedRect(Qt::LayoutDirection::LeftToRight, Qt::AlignmentFlag::AlignCenter, extent, rect), ready);
        }

        QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
        {
            const QScreen* screen{ QGuiApplication::primaryScreen() };
            return scaledPixmap(size, mode, state, screen != nullptr ? screen->devicePixelRatio() : 1.0);
        }

        QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale) override
        {
            const bool isDark{ _darkThemeIcons };
            const bool isInked{ mDarkInk.isValid() };
            const QColor selectedInk{ isInked ? QApplication::palette().color(QPalette::ColorRole::HighlightedText) : QColor() };
            if (selectedInk != mSelectedInk)
            {
                mSelectedInk = selectedInk;
                mCache.clear();
            }

            const quint64 key{ cacheKey(size, mode, state, scale, isDark) };
            const auto found = mCache.constFind(key);
            if (found != mCache.constEnd())
                return found.value();

            QPixmap ready{ mSource.pixmap(size, scale, QIcon::Mode::Normal, state) };
            if ((ready.isNull() == false) && isInked && (mode == QIcon::Mode::Selected))
            {
                inkPixmap(ready, selectedInk);
                mCache.insert(key, ready);
                return ready;
            }

            if ((ready.isNull() == false) && isDark && isInked)
            {
                inkPixmap(ready, mDarkInk);
            }
            else if ((ready.isNull() == false) && isDark)
            {
                QPixmap lightened{ QPixmap::fromImage(adaptImageToDark(ready.toImage())) };
                lightened.setDevicePixelRatio(ready.devicePixelRatio());
                ready = lightened;
            }

            if ((ready.isNull() == false) && (mode != QIcon::Mode::Normal))
            {
                QStyleOption option;
                option.palette = QApplication::palette();
                ready = QApplication::style()->generatedIconPixmap(mode, ready, &option);
            }

            mCache.insert(key, ready);
            return ready;
        }

        QSize actualSize(const QSize& size, QIcon::Mode mode, QIcon::State state) override
        {
            return mSource.actualSize(size, mode, state);
        }

        QList<QSize> availableSizes(QIcon::Mode mode, QIcon::State state) override
        {
            return mSource.availableSizes(mode, state);
        }

        bool isNull(void) override
        {
            return mSource.isNull();
        }

        QString key(void) const override
        {
            return QStringLiteral("LusanThemedIcon");
        }

        QIconEngine* clone(void) const override
        {
            return new ThemedIconEngine(mFileName);
        }

    private:
        //!< Packs everything that makes two renders of one file differ into a single number.
        //!< The lookup runs on every paint, so it allocates nothing.
        static quint64 cacheKey(const QSize& size, QIcon::Mode mode, QIcon::State state, qreal scale, bool isDark)
        {
            const quint64 width { static_cast<quint64>(qBound(0, size.width() , 0xFFFF)) };
            const quint64 height{ static_cast<quint64>(qBound(0, size.height(), 0xFFFF)) };
            const quint64 ratio { static_cast<quint64>(qBound(0, qRound(scale * 100.0), 0xFFF)) };
            return (width << 32) | (height << 16) | (ratio << 4)
                 | (static_cast<quint64>(mode) << 1) | static_cast<quint64>(state != QIcon::State::Off ? 1 : 0)
                 | (isDark ? (quint64{ 1 } << 63) : quint64{ 0 });
        }

        QString                 mFileName;  //!< The file the icon is read from.
        QIcon                   mSource;    //!< The icon as it is stored in the file.
        QColor                  mDarkInk;   //!< The ink of the icon in a dark theme, invalid if the file names none.
        QColor                  mSelectedInk; //!< The ink on a selected row that the ready pixmaps have.
        QHash<quint64, QPixmap> mCache;     //!< Ready pixmaps, keyed by extent, ratio, mode, state and ink.
    };
}

QIcon NELusanCommon::loadIcon(const QString & fileName, const QSize & size /*= QSize{32, 32}*/)
{
    Q_UNUSED(size);
    static QHash<QString, QIcon> _icons;

    const auto found = _icons.constFind(fileName);
    if (found != _icons.constEnd())
        return found.value();

    QIcon source(fileName);
    QIcon result{ source.isNull() ? source : QIcon(new ThemedIconEngine(fileName)) };
    _icons.insert(fileName, result);
    return result;
}

void NELusanCommon::refitRowSelection(QAbstractItemView* view)
{
    QItemSelectionModel* selection{ view != nullptr ? view->selectionModel() : nullptr };
    if ((selection == nullptr) || (selection->hasSelection() == false))
        return;

    const QAbstractItemModel* model{ selection->model() };
    const int lastColumn{ model != nullptr ? model->columnCount() - 1 : -1 };
    if (lastColumn < 0)
        return;

    QItemSelection rows;
    const QItemSelection current{ selection->selection() };
    for (const QItemSelectionRange& range : current)
    {
        const QModelIndex left { model->index(range.top()   , 0         , range.parent()) };
        const QModelIndex right{ model->index(range.bottom(), lastColumn, range.parent()) };
        rows.merge(QItemSelection(left, right), QItemSelectionModel::SelectionFlag::Select);
    }

    selection->select(rows, QItemSelectionModel::SelectionFlag::ClearAndSelect);
}

void NELusanCommon::setIconsForDarkTheme(bool isDark)
{
    _darkThemeIcons = isDark;
}

bool NELusanCommon::iconsForDarkTheme()
{
    return _darkThemeIcons;
}

QString NELusanCommon::getOptionsFile()
{
    return getUserProfileFile(OPTIONS);
}

QString NELusanCommon::getDeliveredPath(const QString& name)
{
    const QDir folder(QCoreApplication::applicationDirPath());
    const QString bundled{ folder.filePath(QStringLiteral("../Resources/") + name) };
    return QDir::cleanPath(QFileInfo::exists(bundled) ? bundled : folder.filePath(name));
}

QString NELusanCommon::getInitFile()
{
    return getWritableInitFile(getDeliveredPath(INIT_FILE), getUserProfileFile(QFileInfo(INIT_FILE).fileName()));
}

QString NELusanCommon::getWritableInitFile(const QString& delivered, const QString& userCopy)
{
    // The permissions of a folder do not tell on every system whether a file can be created in it.
    QTemporaryFile probe(QFileInfo(delivered).absolutePath() + QStringLiteral("/lusan-XXXXXX.tmp"));
    if (probe.open())
        return delivered;

    QFile source(delivered);
    if (source.open(QIODevice::ReadOnly) == false)
        return delivered;

    const QByteArray content{ source.readAll() };
    QFile copy(userCopy);
    const bool isSame{ copy.open(QIODevice::ReadOnly) && (copy.readAll() == content) };
    copy.close();
    if (isSame)
        return userCopy;

    QSaveFile target(userCopy);
    const bool isCopied{ QDir().mkpath(QFileInfo(userCopy).absolutePath()) && target.open(QIODevice::WriteOnly) && (target.write(content) == content.size()) && target.commit() };
    return (isCopied ? userCopy : delivered);
}

std::string NELusanCommon::toFrameworkPath(const QString& path)
{
    return QFile::encodeName(path).toStdString();
}

QString NELusanCommon::getUserProfileFile(const QString& fileName)
{
    return QString("%1/%2").arg(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation), fileName);
}

uint32_t NELusanCommon::getId()
{
    static uint32_t _id = 0;
    return (++_id != 0 ? _id : ++_id);
}


uint64_t NELusanCommon::getTimestamp()
{
    return static_cast<uint64_t>(QDateTime::currentMSecsSinceEpoch());
}

QString NELusanCommon::toPersonName(const QString& name)
{
    QString result{ name.simplified() };
    while (result.toUtf8().size() > NELusanCommon::PersonNameBytes)
    {
        result.chop(1);
        if ((result.isEmpty() == false) && result.back().isHighSurrogate())
        {
            result.chop(1);
        }
    }

    return result.trimmed();
}

int NELusanCommon::inputRowHeight(const QWidget& owner)
{
    // Measured on the controls the input rows are built from, so the frame, the padding and
    // the smallest height the active style gives them are part of the answer. Taking the font
    // alone leaves a box shorter than its own content box, and it then clips the tails of the
    // letters that reach below the line.
    QLineEdit edit;
    QComboBox combo;
    edit.setFont(owner.font());
    combo.setFont(owner.font());

    const int natural{ qMax(edit.sizeHint().height(), combo.sizeHint().height()) };
    return qMax(natural, QFontMetrics(owner.font()).height()) + NELusanCommon::InputAir;
}

const QString& NELusanCommon::getStyleToolbutton()
{
    static const QString& _style(QString::fromUtf8(NELusanCommon::StyleToolbuttonChecked.data(), NELusanCommon::StyleToolbuttonChecked.length()));
    return _style;
}

QString NELusanCommon::fixPath(const QString& path)
{
    if (path.isEmpty())
        return path;
    
    QString filePath{ QString::fromStdString(std::filesystem::absolute(path.toStdString()).string()) };
    QFileInfo fi(filePath);
    return fi.absoluteFilePath();
}

namespace
{
    //!< The workspace directories a relative include location is measured from, most preferred
    //!< first. Set once when a workspace activates, read by the data layer.
    QStringList _searchRoots;

    //!< File names compare the way the platform's file system compares them.
#ifdef Q_OS_WIN
    constexpr Qt::CaseSensitivity _pathCase{ Qt::CaseInsensitive };
#else
    constexpr Qt::CaseSensitivity _pathCase{ Qt::CaseSensitive };
#endif // Q_OS_WIN

    //!< True when the file lies inside the root. Both paths are already cleaned. The separator
    //!< check is what keeps "/home/dev/src2/a.dtml" out of the root "/home/dev/src".
    bool isUnderRoot(const QString& file, const QString& root)
    {
        if (root.isEmpty() || (file.size() < root.size()) || (file.startsWith(root, _pathCase) == false))
            return false;

        return (file.size() == root.size())
            || root.endsWith(QLatin1Char('/'))
            || (file.at(root.size()) == QLatin1Char('/'));
    }
}

QString NELusanCommon::relativeToRoots(const QString& absoluteFilePath, const QStringList& roots)
{
    const QString file{ QDir::cleanPath(absoluteFilePath) };
    if (file.isEmpty())
        return QString();

    for (const QString& entry : roots)
    {
        const QString root{ QDir::cleanPath(entry) };
        if (isUnderRoot(file, root))
        {
            return QDir(root).relativeFilePath(file);
        }
    }

    return file;
}

QString NELusanCommon::toStorableLocation(const QString& absoluteFilePath)
{
    return NELusanCommon::relativeToRoots(absoluteFilePath, _searchRoots);
}

void NELusanCommon::setSearchRoots(const QStringList& roots)
{
    _searchRoots = roots;
}

const QStringList& NELusanCommon::getSearchRoots(void)
{
    return _searchRoots;
}

QString NELusanCommon::resolveLocation(const QString& hostDirectory, const QString& location, QStringList* tried /*= nullptr*/)
{
    if (tried != nullptr)
    {
        tried->clear();
    }

    if (location.isEmpty())
        return QString();

    const QFileInfo info(location);
    if (info.isAbsolute())
    {
        const QString absolute{ QDir::cleanPath(info.absoluteFilePath()) };
        if (tried != nullptr)
        {
            tried->append(absolute);
        }

        return absolute;
    }

    // A location spelled "./" or "../" was written against the document that holds it. Anything
    // else was written against a workspace root, which is the form every document shares.
    const bool hostFirst = location.startsWith(QStringLiteral("./")) || location.startsWith(QStringLiteral("../"));
    const QString fromHost{ hostDirectory.isEmpty()
                            ? QString()
                            : QDir::cleanPath(QDir(hostDirectory).absoluteFilePath(location)) };

    QStringList candidates;
    if (hostFirst && (fromHost.isEmpty() == false))
    {
        candidates.append(fromHost);
    }

    for (const QString& root : _searchRoots)
    {
        if (root.isEmpty() == false)
        {
            candidates.append(QDir::cleanPath(QDir(root).absoluteFilePath(location)));
        }
    }

    if ((hostFirst == false) && (fromHost.isEmpty() == false))
    {
        candidates.append(fromHost);
    }

    if (tried != nullptr)
    {
        tried->append(candidates);
    }

    for (const QString& candidate : candidates)
    {
        if (QFileInfo(candidate).isFile())
        {
            return candidate;
        }
    }

    // Last, the parents of the document's own directory, nearest first: a location may be written
    // against a folder above the document rather than against a workspace root.
    QDir walk(hostDirectory);
    while (walk.cdUp())
    {
        const QString candidate{ QDir::cleanPath(walk.absoluteFilePath(location)) };
        if (candidates.contains(candidate))
            continue;

        if (tried != nullptr)
        {
            tried->append(candidate);
        }

        if (QFileInfo(candidate).isFile())
        {
            return candidate;
        }
    }

    return (candidates.isEmpty() ? QString() : candidates.first());
}

QIcon NELusanCommon::mergeIcons(const QIcon& icon1, double scale1, const QIcon& icon2, double scale2, const QSize& size)
{
    // Step 1: Create a transparent pixmap of the target size
    QPixmap result(size);
    result.fill(Qt::transparent);

    // Step 2: Calculate scaled sizes for both icons
    QSize size1(static_cast<int>(size.width() * scale1), static_cast<int>(size.height() * scale1));
    QSize size2(static_cast<int>(size.width() * scale2), static_cast<int>(size.height() * scale2));

    // Step 3: Calculate positions to center the icons
    QPoint pos1((size.width() - size1.width()) / 2, (size.height() - size1.height()) / 2);
    QPoint pos2((size.width() - size2.width()) / 2, (size.height() - size2.height()) / 2);

    // Step 4: Paint icon1, then icon2 (icon2 overlays icon1, keeping transparency)
    QPainter painter(&result);
    painter.setRenderHint(QPainter::SmoothPixmapTransform, true);

    QPixmap pixmap1 = icon1.pixmap(size1);
    QPixmap pixmap2 = icon2.pixmap(size2);

    painter.drawPixmap(pos1, pixmap1);
    painter.drawPixmap(pos2, pixmap2);

    painter.end();

    // Step 5: Return the merged icon
    return QIcon(result);
}

const QString NELusanCommon::SPLIT_TOOLBUTTON_NAME{ QStringLiteral("lusanSplitToolButton") };

namespace
{
    /**
     * Holds a split tool button to one icon cell plus the drop-down zone the current style
     * reserves, so its icon starts exactly where a plain toolbar button's icon starts.
     *
     * The zone is not a constant: the system style and the themed one reserve different widths,
     * and picking a theme swaps the style under a window that is already open. So the width is
     * measured from the style rather than written down, and measured again after a style change.
     */
    class SplitToolButtonSizer : public QObject
    {
    public:
        explicit SplitToolButtonSizer(QToolButton* button)
            : QObject(button)
        {
            button->installEventFilter(this);
            applyWidth(button);
        }

        static void applyWidth(QToolButton* button)
        {
            QStyleOptionToolButton option;
            option.initFrom(button);
            option.iconSize         = button->iconSize();
            option.toolButtonStyle  = Qt::ToolButtonIconOnly;
            option.features         = QStyleOptionToolButton::MenuButtonPopup | QStyleOptionToolButton::HasMenu;
            option.subControls      = QStyle::SC_All;
            const int zone = button->style()->subControlRect(QStyle::CC_ToolButton, &option, QStyle::SC_ToolButtonMenu, button).width();
            button->setFixedSize(NELusanCommon::TOOLBUTTON_CELL + zone, NELusanCommon::TOOLBUTTON_CELL);
        }

    protected:
        bool eventFilter(QObject* watched, QEvent* event) override
        {
            if (event->type() == QEvent::StyleChange)
            {
                // A theme change installs the new style first and its sheet after it, so the width
                // is taken once the whole switch is through rather than half way into it.
                QToolButton* button = static_cast<QToolButton*>(watched);
                QMetaObject::invokeMethod(button, [button]() { applyWidth(button); }, Qt::QueuedConnection);
            }

            return QObject::eventFilter(watched, event);
        }
    };
}

QToolButton* NELusanCommon::createToolButton(QWidget* parent, const QString& iconName, const QString& toolTip, const QKeySequence& shortcut)
{
    QToolButton* button = new QToolButton(parent);
    button->setMaximumSize(TOOLBUTTON_CELL, TOOLBUTTON_CELL);
    button->setCursor(Qt::PointingHandCursor);
    button->setMouseTracking(true);
    button->setToolTip(toolTip);
    button->setIcon(loadIcon(iconName, QSize(TOOLBUTTON_ICON, TOOLBUTTON_ICON)));
    button->setIconSize(QSize(TOOLBUTTON_ICON, TOOLBUTTON_ICON));
    button->setShortcut(shortcut);
    return button;
}

void NELusanCommon::decorateToolButton(QToolButton* button)
{
    if (button == nullptr)
        return;

    button->setMenu(nullptr);
    button->setPopupMode(QToolButton::DelayedPopup);
    button->setIconSize(QSize(TOOLBUTTON_ICON, TOOLBUTTON_ICON));
    button->setMaximumSize(TOOLBUTTON_CELL, TOOLBUTTON_CELL);
}

void NELusanCommon::decorateToolButton(QToolButton* button, QMenu* menu)
{
    if ((button == nullptr) || (menu == nullptr))
    {
        decorateToolButton(button);
        return;
    }

    button->setMenu(menu);
    button->setPopupMode(QToolButton::MenuButtonPopup);
    // The icon keeps the size and the cell of a plain toolbar button; only the arrow zone is
    // added, to the right of that cell. The name must be set before the width is measured,
    // because the theme sheet reserves the arrow zone through a rule that matches on it.
    button->setObjectName(SPLIT_TOOLBUTTON_NAME);
    button->setIconSize(QSize(TOOLBUTTON_ICON, TOOLBUTTON_ICON));
    new SplitToolButtonSizer(button);
}

const QString& NELusanCommon::identifierPattern()
{
    // A letter or underscore, then any number of letters, digits or underscores. Used to build
    // the shared keystroke validator, so the whole editor family enforces the same C++ rule.
    static const QString _pattern{ QStringLiteral("[A-Za-z_][A-Za-z0-9_]*") };
    return _pattern;
}

bool NELusanCommon::isValidIdentifier(const QString& name)
{
    static const QRegularExpression _re{ QStringLiteral("\\A[A-Za-z_][A-Za-z0-9_]*\\z") };
    return (name.isEmpty() == false)
        && (name.size() <= NELusanCommon::MAX_IDENTIFIER_LENGTH)
        && _re.match(name).hasMatch();
}

QString NELusanCommon::toDocumentName(const QString& fileBaseName)
{
    QString result;
    result.reserve(fileBaseName.size());
    for (const QChar ch : fileBaseName)
    {
        if (ch.isSpace())
            continue;

        // Only the characters C++ accepts survive; the test is deliberately ASCII, so an accented
        // letter is replaced rather than kept as a letter Qt would happily call one.
        const bool spellable = (ch == QLatin1Char('_'))
                            || ((ch >= QLatin1Char('a')) && (ch <= QLatin1Char('z')))
                            || ((ch >= QLatin1Char('A')) && (ch <= QLatin1Char('Z')))
                            || ((ch >= QLatin1Char('0')) && (ch <= QLatin1Char('9')));
        result.append(spellable ? ch : QLatin1Char('_'));
    }

    for (qsizetype i = 0; (i < result.size()) && (result.at(i) >= QLatin1Char('0')) && (result.at(i) <= QLatin1Char('9')); ++i)
    {
        result[i] = QLatin1Char('N');
    }

    return result;
}

QValidator* NELusanCommon::createIdentifierValidator(QObject* parent)
{
    // A full match is Acceptable and a prefix Intermediate, so the field can be cleared while
    // typing, but a space or a leading digit is rejected as it is typed.
    return new QRegularExpressionValidator(QRegularExpression(identifierPattern()), parent);
}

QValidator* NELusanCommon::createPathValidator(QObject* parent)
{
    // Characters valid in an include path: word characters plus '.', '/', '\', ':', '-', space.
    return new QRegularExpressionValidator(QRegularExpression(QStringLiteral("[A-Za-z0-9_./\\\\:\\- ]*")), parent);
}

QValidator* NELusanCommon::createQualifiedNameValidator(QObject* parent)
{
    // A qualified name is one or more identifiers joined by '::'. A partial name stays
    // Intermediate, so a namespace can be typed segment by segment.
    static const QString _pattern{ QStringLiteral("[A-Za-z_][A-Za-z0-9_]*(::[A-Za-z_][A-Za-z0-9_]*)*") };
    return new QRegularExpressionValidator(QRegularExpression(_pattern), parent);
}

QIcon NELusanCommon::chevronIcon(bool expanded, const QColor& color, const QSize& size /*= QSize{ 16, 16 }*/)
{
    const int w = (size.width()  > 0) ? size.width()  : 16;
    const int h = (size.height() > 0) ? size.height() : 16;

    QPixmap pix(w, h);
    pix.fill(Qt::transparent);

    QPainter painter(&pix);
    painter.setRenderHint(QPainter::Antialiasing, true);

    QPen pen(color);
    pen.setWidthF(std::max(1.5, w / 8.0));
    pen.setCapStyle(Qt::RoundCap);
    pen.setJoinStyle(Qt::RoundJoin);
    painter.setPen(pen);
    painter.setBrush(Qt::NoBrush);

    // Inset the glyph so the round caps stay inside the icon box.
    const double mx = w * 0.28;
    const double my = h * 0.28;
    if (expanded)
    {
        // Downward chevron: "v"
        const QPointF pts[3] = { QPointF(mx, my), QPointF(w / 2.0, h - my), QPointF(w - mx, my) };
        painter.drawPolyline(pts, 3);
    }
    else
    {
        // Rightward chevron: ">"
        const QPointF pts[3] = { QPointF(mx, my), QPointF(w - mx, h / 2.0), QPointF(mx, h - my) };
        painter.drawPolyline(pts, 3);
    }

    painter.end();
    return QIcon(pix);
}
