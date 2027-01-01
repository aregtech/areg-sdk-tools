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
 *  \copyright   © 2023-2027 Aregtech (Artak Avetyan).
 *  \file        lusan/view/common/OptionPageLogging.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Tamas Csillag, Artak Avetyan
 *  \brief       Lusan application, implementation of Log Settings page of options dialog.
 *
 ************************************************************************/

#include "lusan/view/common/OptionPageLogging.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/common/LogCollectorClient.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/data/log/LogObserver.hpp"
#include "lusan/view/common/OptionPageWorkspace.hpp"

#include "areg/base/SocketDefs.hpp"

#include <QAbstractItemView>
#include <QAbstractButton>
#include <QDialog>
#include <QFileDialog>
#include <QGridLayout>
#include <QLabel>
#include <QLineEdit>
#include <QString>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QShowEvent>
#include <QTextEdit>
#include <QVBoxLayout>
#include <string>

const QString   OptionPageLogging::_textNoChanges         { tr("No data changed yet ...") };
const QString   OptionPageLogging::_textDataChanged       { tr("WARNING: Test the Log Collector Service connection before saving changes ...") };
const QString   OptionPageLogging::_textTestInProgress    { tr("WAITING: Test connection is in progress, make sure the Log Collector Service is configured and runs ...") };
const QString   OptionPageLogging::_textTestInterrupted   { tr("WARNING: The Log Collector Service connection data is updated, interrupting ongoing connection ...") };
const QString   OptionPageLogging::_textServiceConnected  { tr("RESULT: Connected to the Log Collector Service at %1:%2, waiting for messaging ...") };
const QString   OptionPageLogging::_textTestSucceeded     { tr("SUCCESS: Succeeded the Log Collector Service connection test, currently there are %1 connected log sources instances.") };
const QString   OptionPageLogging::_textConnectionFailed  { tr("ERROR: Failed to trigger connection to the Log Collector Service, check network connection and retry.") };
const QString   OptionPageLogging::_textTestFailed        { tr("FAILURE: Failed to connect to the Log Collector Service. Check connection data and try again.") };
const QString   OptionPageLogging::_textTestCanceled      { tr("WARNING: Connection to the Log Collector Service was interrupted") };

OptionPageLogging::OptionPageLogging(QDialog* parent)
    : OptionPageBase{parent}
    , mEditLocation {nullptr}
    , mEditFileName {nullptr}
    , mEditAddress  {nullptr}
    , mEditPort     {nullptr}
    , mTextStatus   {nullptr}
    , mButtonBrowse {nullptr}
    , mButtonTest   {nullptr}
    , mPortValidator{QRegularExpression("[0-9]{2,5}"), this}
    , mTestTriggered{false}
    , mLoaded       {false}
    , mObserverOwned{false}
    , mAddress      {}
    , mPort         {areg::InvalidPort}
    , mLogFileName  {}
    , mLogLocation  {}
    , mTestConnect  {}
    , mTestMessage  {}
{
    setupWidgets();
    setupDialog();
    connectSignals();
    
    setWindowTitle(tr("Log Settings"));
}

OptionPageLogging::OptionPageLogging(QDialog *parent, const QString& address, uint16_t port, const QString &logFile, const QString &logLocation)
    : OptionPageBase{parent}
    , mEditLocation {nullptr}
    , mEditFileName {nullptr}
    , mEditAddress  {nullptr}
    , mEditPort     {nullptr}
    , mTextStatus   {nullptr}
    , mButtonBrowse {nullptr}
    , mButtonTest   {nullptr}
    , mPortValidator{QRegularExpression("[0-9]{2,5}"), this}
    , mTestTriggered{false}
    , mLoaded       {false}
    , mObserverOwned{false}
    , mAddress      {address}
    , mPort         {port}
    , mLogFileName  {logFile}
    , mLogLocation  {logLocation}
{
    setupWidgets();
    setupDialog();
    connectSignals();
    
    setWindowTitle(tr("Log Settings"));
}

OptionPageLogging::~OptionPageLogging()
{
    if (mTestTriggered)
    {
        LogObserver::disconnect();
        LogObserver::releaseLogObserver();
    }
}

void OptionPageLogging::setupWidgets()
{
    const auto addField = [this](const char* name, const QString& hint, const QString& tip, const QString& help) {
            QLineEdit* edit = new QLineEdit(this);
            edit->setObjectName(QLatin1String(name));
            edit->setPlaceholderText(hint);
            edit->setToolTip(tip);
            edit->setWhatsThis(help);
            return edit;
        };

    const QString location{ tr("Set the location of log files") };
    const QString address { tr("Set IP-address of the logcollector") };
    mEditLocation = addField("editLogLocation", location, location, location);
    mButtonBrowse = new QPushButton(tr("&Browse"), this);
    mButtonBrowse->setObjectName(QStringLiteral("buttonBrowseDirs"));
    mButtonBrowse->setToolTip(tr("Browse log file location"));
    mButtonBrowse->setWhatsThis(tr("Click to select the log file location"));
    mEditFileName = addField("editLogFileName", tr("Set the log file name with mask like log_%time%"), tr("Set log file names, can have mask like \"log_%time%.sqlog\""), QString());
    mEditAddress  = addField("editLogAddres", tr("IP-address of the logcollector"), address, address);
    mEditPort     = addField("editLogPort", QStringLiteral("8282"), tr("Set TCP port number of logcollector, like 8282"), tr("TCP port number of log collector"));
    mButtonTest   = new QPushButton(tr("&Test"), this);
    mButtonTest->setObjectName(QStringLiteral("buttonTestConnect"));
    mButtonTest->setToolTip(tr("Test logcollector connection"));
    mTextStatus   = new QTextEdit(this);
    mTextStatus->setObjectName(QStringLiteral("textConnectStatus"));
    mTextStatus->setReadOnly(true);
    mTextStatus->setPlaceholderText(tr("Logcollector connection test status"));

    // The status has the height of 4 lines and the port the width of 5 digits, at any text size.
    mTextStatus->setFixedHeight(fontMetrics().lineSpacing() * 4 + 16);
    mEditPort->setSizePolicy(QSizePolicy::Policy::Fixed, QSizePolicy::Policy::Fixed);
    mEditPort->setFixedWidth(fontMetrics().horizontalAdvance(QStringLiteral("0000000000")) + 20);

    QGridLayout* grid = new QGridLayout();
    grid->setHorizontalSpacing(3);
    grid->setVerticalSpacing(7);
    grid->addWidget(new QLabel(tr("Logs location:"), this)      , 0, 0);
    grid->addWidget(mEditLocation                               , 0, 1, 1, 2);
    grid->addWidget(mButtonBrowse                               , 0, 3);
    grid->addWidget(new QLabel(tr("Logs file name:"), this)     , 1, 0);
    grid->addWidget(mEditFileName                               , 1, 1, 1, 2);
    grid->addWidget(new QLabel(tr("IP address and port:"), this), 2, 0);
    grid->addWidget(mEditAddress                                , 2, 1);
    grid->addWidget(mEditPort                                   , 2, 2);
    grid->addWidget(mButtonTest                                 , 2, 3);
    grid->addWidget(new QLabel(tr("Test Status:"), this)        , 3, 0);
    grid->addWidget(mTextStatus                                 , 3, 1, 1, 2);
    grid->setColumnStretch(1, 1);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(10, 10, 10, 10);
    layout->addWidget(createTitle(tr("Logging Settings")));
    layout->addLayout(grid);
    layout->addStretch(1);
}

void OptionPageLogging::setupDialog()
{
    textPortNumber()->setValidator(&mPortValidator);
    textConnectionStatus()->setTextColor(QColor(Qt::gray));
    textConnectionStatus()->setText(_textNoChanges);
}

void OptionPageLogging::showEvent(QShowEvent* event)
{
    OptionPageBase::showEvent(event);
    loadSettings();
}

void OptionPageLogging::loadSettings()
{
    if (mLoaded)
    {
        return;
    }

    mLoaded = true;

    // Reading the collector configuration starts the observer runtime, and that costs about
    // as much as opening a connection. It runs when this page is first looked at, so the
    // other pages of the settings dialog open at once.
    LogCollectorClient& client = LogCollectorClient::getInstance();
    if (client.is_initialized() == false)
    {
        mObserverOwned = client.initialize(NELusanCommon::toFrameworkPath(NELusanCommon::getInitFile()));
    }

    WorkspaceEntry currentWorkspace{ LusanApplication::getActiveWorkspace() };
    QString logLocation { currentWorkspace.getDirLogs() };
    if (logLocation.isEmpty())
    {
        logLocation = mLogLocation.isEmpty() ? client.config_logger_database_location().c_str() : mLogLocation;
        logLocation = NELusanCommon::fixPath(logLocation);
    }

    QString logFile = mLogFileName.isEmpty() ? client.config_logger_database_name().c_str() : mLogFileName;
    QString address = mAddress.isEmpty() ? client.config_logger_address().c_str() : mAddress;
    uint16_t port   = mPort == areg::InvalidPort ? client.config_logger_port() : mPort;

    // Filling the fields is not an edit, so the page stays unmodified and the other pages
    // keep the directories they were given.
    const QSignalBlocker blockLocation(textLogLocation());
    const QSignalBlocker blockFileName(textLogFileName());
    const QSignalBlocker blockAddress (textIpAddress());
    const QSignalBlocker blockPort    (textPortNumber());

    textLogLocation()->setText(logLocation);
    textLogFileName()->setText(logFile);
    textIpAddress()->setText(address);
    textPortNumber()->setText(QString::number(port));
}

void OptionPageLogging::connectSignals()
{
    connect(buttonBrowseDirs()      , &QAbstractButton::clicked , this, &OptionPageLogging::onBrowseButtonClicked);
    connect(buttonTestConnection()  , &QAbstractButton::clicked , this, &OptionPageLogging::onTestButtonClicked);
    connect(textIpAddress()         , &QLineEdit::textChanged   , this, &OptionPageLogging::onDataChanged);
    connect(textPortNumber()        , &QLineEdit::textChanged   , this, &OptionPageLogging::onDataChanged);
    connect(textLogFileName()       , &QLineEdit::textChanged   , this, &OptionPageLogging::onLogFileNameChanged);
    
    connect(textLogLocation()       , &QLineEdit::textChanged   , this, [this]() {
        emit signalWorkspaceLocationsChanged(  sWorkspaceDir{}
                                             , sWorkspaceDir{}
                                             , sWorkspaceDir{}
                                             , sWorkspaceDir{true, textLogLocation()->text()});
    });
}

void OptionPageLogging::onBrowseButtonClicked()
{
    QString oldPath = NELusanCommon::fixPath(textLogLocation()->text());
    QString newPath = NELusanCommon::fixPath(QFileDialog::getExistingDirectory(this, tr("Open Log Directory"), oldPath, QFileDialog::ShowDirsOnly));
    if ((newPath.isEmpty() == false) && (newPath != oldPath))
    {
        textLogLocation()->setText(newPath);
        setDataModified(true);
    }
}

void OptionPageLogging::applyChanges()
{
    if (isDataModified() && (canSave() == false))
    {
        warnMessage();
    }
    else
    {
        saveData();
        OptionPageBase::applyChanges();
    }
}

void OptionPageLogging::closingOptions(bool OKpressed)
{
    // Only what this page started. Releasing the runtime a log viewer is using would
    // stop that viewer, and the next open would pay for the start again.
    if (mObserverOwned)
    {
        LogObserver::disconnect();
        LogObserver::releaseLogObserver();
        mObserverOwned = false;
    }

    OptionPageBase::closingOptions(OKpressed);
}

void OptionPageLogging::warnMessage()
{
    QMessageBox::critical(static_cast<QWidget *>(this), tr("Error"), tr("The endpoint must be tested and must be working before saving the changes!"));
}

void OptionPageLogging::setData(const QString& address, const QString& hostName, uint16_t port, const QString& logFile, const QString& logLocation)
{
    QString oldLocation { getLogLocation() };
    QString oldFileName { getLogFileName() };
    QString oldAddress  { getServiceAddress() };
    uint16_t oldPort    { getServicePort() };
    
    if (oldLocation != logLocation)
    {
        textLogLocation()->setText(logLocation);
    }

    if (oldFileName != logFile)
    {
        textLogFileName()->setText(logFile);
    }
    
    if (oldPort != port)
    {
        textPortNumber()->setText(QString::number(port));
    }
    
    if (areg::is_ip_address(oldAddress.toStdString()))
    {
        if (oldAddress != address)
        {
            textIpAddress()->setText(address);
        }
    }
    else if (oldAddress != hostName)
    {
        textIpAddress()->setText(hostName);
    }
}

void OptionPageLogging::updateWorkspaceDirectories( const sWorkspaceDir& /*sources*/
                                                  , const sWorkspaceDir& /*includes*/
                                                  , const sWorkspaceDir& /*delivery*/
                                                  , const sWorkspaceDir& logs)
{
    if (logs.isValid && (textLogLocation()->text() != logs.location))
    {
        textLogLocation()->blockSignals(true);
        textLogLocation()->setText(logs.location);
        textLogLocation()->blockSignals(false);
    }
}

void OptionPageLogging::saveData() const
{
    QString logLocation { getLogLocation() };
    QString logFileName { getLogFileName() };
    QString ipAddress   { getServiceAddress() };
    uint16_t portNumber { getServicePort() };

    if (logLocation.isEmpty() || logFileName.isEmpty() || ipAddress.isEmpty() || (portNumber == areg::InvalidPort))
    {
        return;
    }

    // Save logging directory path
    WorkspaceEntry currentWorkspace{ LusanApplication::getActiveWorkspace() };
    currentWorkspace.setDirLogs(logLocation);

    OptionsManager& optionsManager = LusanApplication::getOptions();
    optionsManager.updateWorkspace(currentWorkspace);
    optionsManager.writeOptions();
    
    LogCollectorClient& lgClient = LogCollectorClient::getInstance();

    // Save logging configuration
    lgClient.set_config_logger_database_location(logLocation.toStdString());
    lgClient.set_config_logger_database_name(logFileName.toStdString());
    lgClient.set_config_logger_address(ipAddress.toStdString());
    lgClient.set_config_logger_port(portNumber);
    LogObserver::saveLoggerConfig();
}

inline QString OptionPageLogging::getLogLocation() const
{
    return textLogLocation()->text();
}

inline QString OptionPageLogging::getLogFileName() const
{
    return textLogFileName()->text();
}

inline QString OptionPageLogging::getServiceAddress() const
{
    return textIpAddress()->text();
}

inline uint16_t OptionPageLogging::getServicePort() const
{
    return static_cast<uint16_t>(textPortNumber()->text().toUInt());
}

void OptionPageLogging::onTestButtonClicked(bool checked)
{
    if (mTestTriggered)
    {
        disconnect(mTestConnect);
        disconnect(mTestMessage);
        LogObserver::disconnect();
        LogObserver::releaseLogObserver();
        
        textConnectionStatus()->setTextColor(QColor(Qt::magenta));
        textConnectionStatus()->setText(_textTestCanceled);
        buttonTestConnection()->setText(tr("&Test"));
        mTestTriggered = false;
        
        return;
    }

    QString logLocation{ textLogLocation()->text() };
    QString logFileName{ textLogFileName()->text() };
    QString ipAddress{ textIpAddress()->text() };
    uint16_t portNumber{ static_cast<uint16_t>(textPortNumber()->text().toUInt()) };
    setCanSave(false);

    if (logLocation.isEmpty() || logFileName.isEmpty() || ipAddress.isEmpty() || (portNumber == areg::InvalidPort))
    {
        QMessageBox::critical(this, tr("Error"), tr("Invalid Log Collector Service configuration, fields cannot be invalid!"));
        return;
    }
    
    LogObserver::disconnect();
    LogObserver::releaseLogObserver();

    LogCollectorClient& client = LogCollectorClient::getInstance();
    mTestConnect = connect(&client, &LogCollectorClient::signalLogServiceConnected, this, &OptionPageLogging::onLogServiceConnected);
    mTestMessage = connect(&client, &LogCollectorClient::signalLogInstancesConnect, this, &OptionPageLogging::onLogInstancesConnected);
    
    std::filesystem::path path(logLocation.toStdString());
    if (static_cast<areg::logger::LogObserverBase &>(client).connect(ipAddress.toStdString(), portNumber, path.string()) == false)
    {
        disconnect(mTestConnect);
        disconnect(mTestMessage);
        textConnectionStatus()->setTextColor(QColor(Qt::darkRed));
        textConnectionStatus()->setText(_textConnectionFailed);
    }
    else
    {
        mTestTriggered = true;
        textConnectionStatus()->setTextColor(QColor(Qt::darkBlue));
        textConnectionStatus()->setText(_textTestInProgress);
        buttonTestConnection()->setText(tr("Stop &Test"));
    }
}

void OptionPageLogging::onDataChanged()
{
    if (mTestTriggered)
    {
        disconnect(mTestConnect);
        disconnect(mTestMessage);

        LogObserver::disconnect();
        LogObserver::releaseLogObserver();

        textConnectionStatus()->setTextColor(QColor(Qt::magenta));
        textConnectionStatus()->setText(_textTestInterrupted);
    }
    else
    {
        textConnectionStatus()->setTextColor(QColor(Qt::darkBlue));
        textConnectionStatus()->setText(_textDataChanged);
    }
    
    buttonTestConnection()->setText(tr("&Test"));
    mTestTriggered = false;
    setCanSave(false);
    setDataModified(true);
}

void OptionPageLogging::onLogLocationChanged()
{
}

void OptionPageLogging::onLogFileNameChanged()
{
}

void OptionPageLogging::onLogServiceConnected(bool isConnected, const std::string& address, uint16_t port)
{
    if (mTestTriggered == false)
        return;

    if (isConnected)
    {
        mAddress = address.c_str();
        mPort = port;
        textConnectionStatus()->setTextColor(QColor(Qt::green));
        textConnectionStatus()->setText(_textServiceConnected.arg(address.c_str()).arg(port));
        LogObserver::requestInstances();
    }
    else
    {
        disconnect(mTestConnect);
        disconnect(mTestMessage);

        LogObserver::disconnect();
        LogObserver::releaseLogObserver();
        
        if (canSave() == false)
        {
            textConnectionStatus()->setTextColor(QColor(Qt::darkRed));
            textConnectionStatus()->setText(_textTestFailed);
        }
    }
}

void OptionPageLogging::onLogInstancesConnected(const std::vector< areg::ConnectedInstance >& instances)
{
    if (mTestTriggered == false)
        return;
    
    disconnect(mTestConnect);
    disconnect(mTestMessage);

    LogObserver::disconnect();
    LogObserver::releaseLogObserver();

    textConnectionStatus()->setTextColor(QColor(Qt::darkGreen));
    textConnectionStatus()->setText(_textTestSucceeded.arg(instances.size()));
    buttonTestConnection()->setText(tr("&Test"));
    setCanSave(true);
    mTestTriggered = false;
}

inline QLineEdit* OptionPageLogging::textLogLocation() const
{
    return mEditLocation;
}

inline QLineEdit* OptionPageLogging::textLogFileName() const
{
    return mEditFileName;
}

inline QLineEdit* OptionPageLogging::textIpAddress() const
{
    return mEditAddress;
}

inline QLineEdit* OptionPageLogging::textPortNumber() const
{
    return mEditPort;
}

inline QTextEdit* OptionPageLogging::textConnectionStatus() const
{
    return mTextStatus;
}

inline QPushButton* OptionPageLogging::buttonBrowseDirs() const
{
    return mButtonBrowse;
}

inline QPushButton* OptionPageLogging::buttonTestConnection() const
{
    return mButtonTest;
}
