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
 *  \copyright   © 2023-2026 Aregtech (Artak Avetyan).
 *  \file        lusan/view/common/OptionPageProjectDirs.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Tamas Csillag
 *  \brief       Lusan application, project settings widget.
 *
 ************************************************************************/

#include "lusan/view/common/OptionPageProjectDirs.hpp"

#include "lusan/app/LusanApplication.hpp"

#include <QDialog>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QVBoxLayout>

OptionPageProjectDirs::OptionPageProjectDirs(QDialog *parent)
    : OptionPageBase    (parent)
    , mEditRoot         (nullptr)
    , mEditSources      (nullptr)
    , mEditIncludes     (nullptr)
    , mEditDelivery     (nullptr)
    , mEditLogs         (nullptr)
    , mTextDescription  (nullptr)
    , mBrowseSources    (nullptr)
    , mBrowseIncludes   (nullptr)
    , mBrowseDelivery   (nullptr)
    , mBrowseLogs       (nullptr)
{
    setupWidgets();
    connectSignalHandlers();
    initializePathsWithCurrentWorkspaceData();
}

OptionPageProjectDirs::~OptionPageProjectDirs()
{
}

void OptionPageProjectDirs::setupWidgets()
{
    QGridLayout* grid = new QGridLayout();
    const auto addRow = [this, grid](const QString& title, const char* name, const QString& hint) {
            const int row{ grid->rowCount() };
            QLineEdit* edit = new QLineEdit(this);
            edit->setObjectName(QLatin1String(name));
            edit->setPlaceholderText(hint);
            grid->addWidget(new QLabel(title, this), row, 0);
            grid->addWidget(edit, row, 1);
            return edit;
        };
    const auto addBrowse = [this, grid](const char* name) {
            QPushButton* button = new QPushButton(tr("Browse"), this);
            button->setObjectName(QLatin1String(name));
            grid->addWidget(button, grid->rowCount() - 1, 2);
            return button;
        };

    mEditRoot       = addRow(tr("Workspace Directory:"), "rootDirEdit"    , QString());
    mEditRoot->setReadOnly(true);
    mEditSources    = addRow(tr("Sources Directory:")  , "sourceDirEdit"  , tr("Set the sources directory"));
    mBrowseSources  = addBrowse("sourceDirBrowseBtn");
    mEditIncludes   = addRow(tr("Includes Directory:") , "includeDirEdit" , tr("Set the includes directory"));
    mBrowseIncludes = addBrowse("includeDirBrowseBtn");
    mEditDelivery   = addRow(tr("Delivery Directory:") , "deliveryDirEdit", tr("Set the delivery directory"));
    mBrowseDelivery = addBrowse("deliveryDirBrowseBtn");
    mEditLogs       = addRow(tr("Logs Directory:")     , "logDirEdit"     , tr("Set the logs directory"));
    mBrowseLogs     = addBrowse("logDirBrowseBtn");

    mTextDescription = new QPlainTextEdit(this);
    mTextDescription->setObjectName(QStringLiteral("workspaceEdit"));
    mTextDescription->setPlaceholderText(tr("Make description of workspace here"));
    const int last{ grid->rowCount() };
    grid->addWidget(new QLabel(tr("Workspace Description:"), this), last, 0, Qt::AlignmentFlag::AlignLeft | Qt::AlignmentFlag::AlignTop);
    grid->addWidget(mTextDescription, last, 1, 1, 2);
    grid->setRowStretch(last, 1);
    grid->setColumnStretch(1, 1);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->addWidget(createTitle(tr("Set Workspace Directories")));
    layout->addSpacing(6);
    layout->addLayout(grid, 1);
}

void OptionPageProjectDirs::connectSignalHandlers()
{
    connect(mBrowseSources , &QPushButton::clicked, this, &OptionPageProjectDirs::onSourceDirBrowseBtnClicked);
    connect(mBrowseIncludes, &QPushButton::clicked, this, &OptionPageProjectDirs::onIncludeDirBrowseBtnClicked);
    connect(mBrowseDelivery, &QPushButton::clicked, this, &OptionPageProjectDirs::onDeliveryDirBrowseBtnClicked);
    connect(mBrowseLogs    , &QPushButton::clicked, this, &OptionPageProjectDirs::onLogDirBrowseBtnClicked);
    
    connect(ctrlSources()               , &QLineEdit::textChanged   , this, [this](){
        emit signalWorkspaceLocationsChanged( sWorkspaceDir{true, ctrlSources()->text()}
                                            , sWorkspaceDir{true, ctrlIncludes()->text()}
                                            , sWorkspaceDir{true, ctrlDelivery()->text()}
                                            , sWorkspaceDir{true, ctrlLogs()->text()});        
    });
    connect(ctrlIncludes()            , &QLineEdit::textChanged   , this, [this](){
        emit signalWorkspaceLocationsChanged( sWorkspaceDir{true, ctrlSources()->text()}
                                            , sWorkspaceDir{true, ctrlIncludes()->text()}
                                            , sWorkspaceDir{true, ctrlDelivery()->text()}
                                            , sWorkspaceDir{true, ctrlLogs()->text()});        
    });
    connect(ctrlDelivery()            , &QLineEdit::textChanged   , this, [this](){
        emit signalWorkspaceLocationsChanged( sWorkspaceDir{true, ctrlSources()->text()}
                                            , sWorkspaceDir{true, ctrlIncludes()->text()}
                                            , sWorkspaceDir{true, ctrlDelivery()->text()}
                                            , sWorkspaceDir{true, ctrlLogs()->text()});        
    });
    connect(ctrlLogs()                  , &QLineEdit::textChanged   , this, [this](){
        emit signalWorkspaceLocationsChanged( sWorkspaceDir{true, ctrlSources()->text()}
                                            , sWorkspaceDir{true, ctrlIncludes()->text()}
                                            , sWorkspaceDir{true, ctrlDelivery()->text()}
                                            , sWorkspaceDir{true, ctrlLogs()->text()});        
    });
}

void OptionPageProjectDirs::onSourceDirBrowseBtnClicked()
{
    QString oldDir(NELusanCommon::fixPath(ctrlSources()->text()));
    QString newDir(NELusanCommon::fixPath(QFileDialog::getExistingDirectory(this, tr("Open Source Directory"), oldDir, QFileDialog::ShowDirsOnly)));
    if ((newDir.isEmpty() == false) && (oldDir != newDir))
    {
        ctrlSources()->setText(newDir);
        setDataModified(true);
    }
}

void OptionPageProjectDirs::onIncludeDirBrowseBtnClicked()
{
    QString oldDir(NELusanCommon::fixPath(ctrlIncludes()->text()));
    QString newDir(NELusanCommon::fixPath(QFileDialog::getExistingDirectory(this, tr("Open Include Directory"), oldDir, QFileDialog::ShowDirsOnly)));
    if ((newDir.isEmpty() == false) && (oldDir != newDir))
    {
        ctrlIncludes()->setText(newDir);
        setDataModified(true);
    }
}

void OptionPageProjectDirs::onDeliveryDirBrowseBtnClicked()
{
    QString oldDir(NELusanCommon::fixPath(ctrlDelivery()->text()));
    QString newDir(NELusanCommon::fixPath(QFileDialog::getExistingDirectory(this, tr("Open Delivery Directory"), oldDir, QFileDialog::ShowDirsOnly)));
    if ((newDir.isEmpty() == false) && (oldDir != newDir))
    {
        ctrlDelivery()->setText(newDir);
        setDataModified(true);
    }
}

void OptionPageProjectDirs::onLogDirBrowseBtnClicked()
{
    QString oldDir(NELusanCommon::fixPath(ctrlLogs()->text()));
    QString newDir(NELusanCommon::fixPath(QFileDialog::getExistingDirectory(this, tr("Open Log Directory"), oldDir, QFileDialog::ShowDirsOnly)));
    if ((newDir.isEmpty() == false) && (oldDir != newDir))
    {
        ctrlLogs()->setText(newDir);
        setDataModified(true);
    }
}

void OptionPageProjectDirs::initializePathsWithCurrentWorkspaceData() const
{
    WorkspaceEntry const currentWorkspace{ LusanApplication::getActiveWorkspace() };

    ctrlRoot()->setText(currentWorkspace.getWorkspaceRoot());
    ctrlSources()->setText(currentWorkspace.getDirSources());
    ctrlIncludes()->setText(currentWorkspace.getDirIncludes());
    ctrlDelivery()->setText(currentWorkspace.getDirDelivery());
    ctrlLogs()->setText(currentWorkspace.getDirLogs());
    mTextDescription->setPlainText(currentWorkspace.getWorkspaceDescription());
}

void OptionPageProjectDirs::applyChanges()
{
    WorkspaceEntry currentWorkspace{ LusanApplication::getActiveWorkspace() };

    currentWorkspace.setWorkspaceRoot(ctrlRoot()->text());
    currentWorkspace.setDirSources(ctrlSources()->text());
    currentWorkspace.setDirIncludes(ctrlIncludes()->text());
    currentWorkspace.setDirDelivery(ctrlDelivery()->text());
    currentWorkspace.setDirLogs(ctrlLogs()->text());
    currentWorkspace.setWorkspaceDescription(mTextDescription->toPlainText());

    OptionsManager& optionsManager = LusanApplication::getOptions();
    optionsManager.updateWorkspace(currentWorkspace);
    optionsManager.writeOptions();
    
    OptionPageBase::applyChanges();
}

void OptionPageProjectDirs::updateWorkspaceDirectories( const sWorkspaceDir& /*sources*/
                                                      , const sWorkspaceDir& /*includes*/
                                                      , const sWorkspaceDir& /*delivery*/
                                                      , const sWorkspaceDir& logs)
{
    if (logs.isValid && (ctrlLogs()->text() != logs.location))
    {
        ctrlLogs()->blockSignals(true);
        ctrlLogs()->setText(logs.location);
        ctrlLogs()->blockSignals(false);
    }
}

inline QLineEdit* OptionPageProjectDirs::ctrlRoot() const
{
    return mEditRoot;
}

inline QLineEdit* OptionPageProjectDirs::ctrlSources() const
{
    return mEditSources;
}

inline QLineEdit* OptionPageProjectDirs::ctrlIncludes() const
{
    return mEditIncludes;
}

inline QLineEdit* OptionPageProjectDirs::ctrlDelivery() const
{
    return mEditDelivery;
}

inline QLineEdit* OptionPageProjectDirs::ctrlLogs() const
{
    return mEditLogs;
}
