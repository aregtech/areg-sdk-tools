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
 *  \file        lusan/ext/LusanExtensions.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan extensions, the registry of the extensions of the application.
 *
 ************************************************************************/

#include "lusan/ext/LusanExtensions.hpp"
#include "lusan/ext/IELusanExtension.hpp"
#include "lusan/model/log/LoggingModelBase.hpp"

#include <QSettings>

#include <algorithm>

namespace
{
    //!< The life cycle state of a registered extension.
    enum class eState
    {
          Registered    //!< Registered, not initialized.
        , Active        //!< Initialized, takes part in every call.
        , Failed        //!< Refused to initialize, takes no part.
    };

    //!< One registered extension.
    struct sEntry
    {
        IELusanExtension*   extension;  //!< The extension object.
        eState              state;      //!< The life cycle state of the extension.
    };

    //!< The registered extensions. Function scope, so registering at static initialization is safe.
    QList<sEntry>& _entries()
    {
        static QList<sEntry> _list;
        return _list;
    }

    //!< Calls the function for each active extension, in the order of the registry.
    template<typename Func>
    void _forEachActive(Func func)
    {
        // A copy, so an extension that changes the registry inside the call does not break the loop.
        const QList<sEntry> entries{ _entries() };
        for (const sEntry& entry : entries)
        {
            if (entry.state == eState::Active)
            {
                func(*entry.extension);
            }
        }
    }

    int _find(const IELusanExtension& extension)
    {
        const QList<sEntry>& entries{ _entries() };
        for (int i = 0; i < static_cast<int>(entries.size()); ++i)
        {
            if (entries[i].extension == &extension)
                return i;
        }

        return -1;
    }
}

LusanExtensions::Registrar::Registrar(IELusanExtension& extension)
{
    LusanExtensions::registerExtension(extension);
}

void LusanExtensions::registerExtension(IELusanExtension& extension)
{
    if (_find(extension) < 0)
    {
        _entries().append(sEntry{ &extension, eState::Registered });
    }
}

void LusanExtensions::unregisterExtension(IELusanExtension& extension)
{
    const int index{ _find(extension) };
    if (index < 0)
        return;

    if (_entries()[index].state == eState::Active)
    {
        extension.shutdown();
    }

    _entries().removeAt(index);
}

bool LusanExtensions::isRegistered(const IELusanExtension& extension)
{
    return (_find(extension) >= 0);
}

bool LusanExtensions::hasExtensions()
{
    const QList<sEntry>& entries{ _entries() };
    return std::any_of(entries.begin(), entries.end(), [](const sEntry& entry) { return (entry.state == eState::Active); });
}

void LusanExtensions::initialize(LusanApplication& app)
{
    QList<sEntry>& entries{ _entries() };
    std::stable_sort(entries.begin(), entries.end(), [](const sEntry& lhs, const sEntry& rhs) {
        return (lhs.extension->priority() < rhs.extension->priority());
    });

    for (int i = 0; i < static_cast<int>(_entries().size()); ++i)
    {
        if (_entries()[i].state == eState::Registered)
        {
            IELusanExtension* extension{ _entries()[i].extension };
            const bool taken{ extension->initialize(app) };
            const int index{ _find(*extension) };
            if (index >= 0)
            {
                _entries()[index].state = taken ? eState::Active : eState::Failed;
            }

            if (taken)
            {
                for (IELogColumn* column : extension->logColumns())
                {
                    if (column != nullptr)
                    {
                        LoggingModelBase::addExtensionColumn(*column);
                    }
                }
            }
        }
    }
}

void LusanExtensions::shutdown()
{
    LoggingModelBase::clearExtensionColumns();
    for (int i = static_cast<int>(_entries().size()) - 1; i >= 0; --i)
    {
        if (i >= static_cast<int>(_entries().size()))
            continue;

        if (_entries()[i].state == eState::Active)
        {
            _entries()[i].state = eState::Registered;
            _entries()[i].extension->shutdown();
        }
    }
}

void LusanExtensions::populateMenu(NELusanExt::eAnchor anchor, QMenu& menu, MdiMainWindow& mainWindow)
{
    _forEachActive([&](IELusanExtension& extension) { extension.populateMenu(anchor, menu, mainWindow); });
}

void LusanExtensions::populateToolBar(NELusanExt::eAnchor anchor, QToolBar& toolBar, MdiMainWindow& mainWindow)
{
    _forEachActive([&](IELusanExtension& extension) { extension.populateToolBar(anchor, toolBar, mainWindow); });
}

void LusanExtensions::populateStatusBar(NELusanExt::eAnchor anchor, QStatusBar& statusBar, MdiMainWindow& mainWindow)
{
    _forEachActive([&](IELusanExtension& extension) { extension.populateStatusBar(anchor, statusBar, mainWindow); });
}

void LusanExtensions::attachLogViewer(LogViewerBase& viewer, MdiMainWindow& mainWindow)
{
    _forEachActive([&](IELusanExtension& extension) { extension.attachLogViewer(viewer, mainWindow); });
}

void LusanExtensions::populateLogRowMenu(QMenu& menu, const NELusanExt::sLogRow& row)
{
    _forEachActive([&](IELusanExtension& extension) { extension.populateLogRowMenu(menu, row); });
}

void LusanExtensions::populateCanvasMenu(QMenu& menu, const NELusanExt::sCanvasPlace& place)
{
    _forEachActive([&](IELusanExtension& extension) { extension.populateCanvasMenu(menu, place); });
}

LogFilterBase* LusanExtensions::createDurationFilter(QWidget& parent)
{
    LogFilterBase* result{ nullptr };
    _forEachActive([&](IELusanExtension& extension) {
        if (result == nullptr)
        {
            result = extension.createDurationFilter(parent);
        }
    });

    return result;
}

NELusanExt::LogTest LusanExtensions::durationFilterTest(const QString& text)
{
    NELusanExt::LogTest result;
    _forEachActive([&](IELusanExtension& extension) {
        if (!result)
        {
            result = extension.durationFilterTest(text);
        }
    });

    return result;
}

QList<NELusanExt::sOptionPage> LusanExtensions::optionPages(QDialog& dialog)
{
    QList<NELusanExt::sOptionPage> result;
    _forEachActive([&](IELusanExtension& extension) {
        const QList<NELusanExt::sOptionPage> pages{ extension.optionPages(dialog) };
        for (const NELusanExt::sOptionPage& entry : pages)
        {
            if (entry.page != nullptr)
            {
                result.append(entry);
            }
        }
    });

    return result;
}

bool LusanExtensions::showsLogMarkers()
{
    bool result{ false };
    _forEachActive([&](IELusanExtension& extension) {
        result = result || extension.showsLogMarkers();
    });

    return result;
}

QList<NELusanExt::sOutputPage> LusanExtensions::outputPages(OutputDock& dock, MdiMainWindow& mainWindow)
{
    QList<NELusanExt::sOutputPage> result;
    _forEachActive([&](IELusanExtension& extension) {
        const QList<NELusanExt::sOutputPage> pages{ extension.outputPages(dock, mainWindow) };
        for (const NELusanExt::sOutputPage& entry : pages)
        {
            if (entry.page != nullptr)
            {
                result.append(entry);
            }
        }
    });

    return result;
}

QString LusanExtensions::themeOverlay(OptionsManager::eAppTheme theme)
{
    QString result;
    _forEachActive([&](IELusanExtension& extension) {
        const QString overlay{ extension.themeOverlay(theme) };
        if (overlay.isEmpty() == false)
        {
            if (result.isEmpty() == false)
            {
                result += QChar('\n');
            }

            result += overlay;
        }
    });

    return result;
}

QString LusanExtensions::editionInfo()
{
    QString result;
    _forEachActive([&](IELusanExtension& extension) {
        if (result.isEmpty())
        {
            result = extension.editionInfo();
        }
    });

    return result;
}

QStringList LusanExtensions::aboutDetails()
{
    QStringList result;
    _forEachActive([&](IELusanExtension& extension) {
        result.append(extension.aboutDetails());
    });

    return result;
}

void LusanExtensions::saveSessionState(QSettings& settings)
{
    _forEachActive([&](IELusanExtension& extension) {
        settings.beginGroup(LusanExtensions::settingsGroup(extension.name()));
        extension.saveSessionState(settings);
        settings.endGroup();
    });
}

void LusanExtensions::restoreSessionState(QSettings& settings)
{
    _forEachActive([&](IELusanExtension& extension) {
        settings.beginGroup(LusanExtensions::settingsGroup(extension.name()));
        extension.restoreSessionState(settings);
        settings.endGroup();
    });
}

QString LusanExtensions::settingsGroup(const QString& name)
{
    return QStringLiteral("ext.") + name;
}
