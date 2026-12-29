#ifndef LUSAN_VIEW_COMMON_OPTIONPAGELOGGING_HPP
#define LUSAN_VIEW_COMMON_OPTIONPAGELOGGING_HPP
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
 *  \file        lusan/view/common/OptionPageLogging.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Tamas Csillag, Artak Avetyan
 *  \brief       Lusan application, Log Settings page of options dialog.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/view/common/OptionPageBase.hpp"

#include "areg/component/ServiceDefs.hpp"

#include <QValidator>

 /************************************************************************
  * Dependencies
  ************************************************************************/
class QDialog;
class QLineEdit;
class QPushButton;
class QTextEdit;

/**
 * \brief   User interface for configuring log settings in the Lusan application.
 **/
class OptionPageLogging : public OptionPageBase
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
private:

    static const QString    _textNoChanges;         //!< Status text indicating no changes have been made.
    static const QString    _textDataChanged;       //!< Status text indicating that data has been changed and needs to be tested before saving.
    static const QString    _textTestInProgress;    //!< Status text indicating that a log collector service connection test is in progress.
    static const QString    _textTestInterrupted;   //!< Status text indicating that an ongoing connection test has been interrupted due to data changes.
    static const QString    _textServiceConnected;  //!< Status text indicating successful connection to the log collector service.
    static const QString    _textTestSucceeded;     //!< Status text indicating that the log collector service connection test was successful, along with receiving communication message.
    static const QString    _textConnectionFailed;  //!< Status text indicating that the connection trigger to the log collector service failed.
    static const QString    _textTestFailed;        //!< Status text indicating that the log collector service connection test failed.
    static const QString    _textTestCanceled;      //!< Status text indicating that the connection to the log collector service was canceled.
    
//////////////////////////////////////////////////////////////////////////
// Constructors / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit OptionPageLogging(QDialog *parent);
    explicit OptionPageLogging(QDialog *parent, const QString& address, uint16_t port, const QString &logFile, const QString &logLocation);
    ~OptionPageLogging() override;

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Call when the option should apply the changes.
     **/
    void applyChanges() override;

    /**
     * \brief   Call when the option page is closing.
     * \param   OKpressed   If true, the user pressed OK button, otherwise Cancel button.
     **/
    void closingOptions(bool OKpressed) override;
    
    /**
     * \brief   Triggered, letting option page object to display a warning message.
     **/
    void warnMessage() override;

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    virtual void showEvent(QShowEvent* event) override;
    
//////////////////////////////////////////////////////////////////////////
// Operations and attributes
//////////////////////////////////////////////////////////////////////////
public:

    /**
     * \brief   Sets the log settings data.
     * \param   address         The IP address of the log collector service.
     * \param   hostName        The host name of the log collector service. Can be same as `address`.
     * \param   port            The port number of the log collector service.
     * \param   logFile         The name of the log file.
     * \param   logLocation     The directory where the log file is stored.
     **/
    void setData(const QString & address, const QString& hostName, uint16_t port, const QString & logFile, const QString & logLocation);
    
    /**
     * \brief   Called when the workspace directories in option pages are updated.
     * \param   sources    The sources directory.
     * \param   includes   The includes directory.
     * \param   delivery   The delivery directory.
     * \param   logs       The logs directory.
     **/
    void updateWorkspaceDirectories(const sWorkspaceDir& sources, const sWorkspaceDir& includes, const sWorkspaceDir& delivery, const sWorkspaceDir& logs) override;
    
//////////////////////////////////////////////////////////////////////////
// Slots
//////////////////////////////////////////////////////////////////////////
private slots:

    /**
     * \brief   Slot triggered when the "Browse" button is clicked to select a log directory.
     **/
    void onBrowseButtonClicked();

    /**
     * \brief   Slot triggered when the "Test" button is clicked to test the log collector service connection.
     * \param   checked     The flag indicating if the button is checked.
     **/
    void onTestButtonClicked(bool checked);

    /**
     * \brief   Slot triggered when data in the log settings is changed.
     **/
    void onDataChanged();

    /**
     * \brief   Slot, triggered when the log location field is updated.
     **/
    void onLogLocationChanged();

    /**
     * \brief   Slot, triggered when the log file name field is updated.
     **/
    void onLogFileNameChanged();

    /**
     * \brief   Slot triggered when the log service connection status changes.
     * \param   isConnected     Indicates if the connection to the log service is successful.
     * \param   address         The IP address of the log service.
     * \param   port            The port number of the log service.
     **/
    void onLogServiceConnected(bool isConnected, const std::string& address, uint16_t port);

    /**
     * \brief   Slot triggered when the log source instance message is received.
     * \param   instances       A vector of connected service instances.
     **/
    void onLogInstancesConnected(const std::vector< areg::ConnectedInstance >& instances);
    
//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private:

    /**
     * \brief   Creates the controls and places them.
     **/
    void setupWidgets();

    /**
     * \brief   Initializes the dialog settings.
     **/
    void setupDialog();

    /**
     * \brief   Fills the fields from the log collector configuration, starting the observer
     *          runtime when nothing else did. Does nothing after the first call.
     * \note    Reading the configuration starts that runtime, so it is done when the page is
     *          first looked at and not while the settings dialog is built.
     **/
    void loadSettings();

    /**
     * \brief   Connects the signals and slots for the log settings.
     **/
    void connectSignals();

    /**
     * \brief   Saves the log settings data.
     **/
    void saveData() const;

    /**
     * \brief   Returns value of log location field.
     **/
    inline QString getLogLocation() const;
    
    /**
     * \brief   Returns value of log file name field.
     **/
    inline QString getLogFileName() const;
    
    /**
     * \brief   Returns value of log collector service IP-address field.
     **/
    inline QString getServiceAddress() const;
    
    /**
     * \brief   Returns value of log collector service port number field.
     **/
    inline uint16_t getServicePort() const;

/************************************************************************
 * Inline methods
 ************************************************************************/

    //!< Returns the widget for the log location.
    inline QLineEdit* textLogLocation() const;
    
    //!< Returns the widget for the log file name.
    inline QLineEdit* textLogFileName() const;

    //!< Returns the widget for the IP address or host name input to set the address of the log colletor service.
    inline QLineEdit* textIpAddress() const;

    //<! Returns the widget for the port number input.
    inline QLineEdit* textPortNumber() const;

    //<! Returns the widget for the connection status text.
    inline QTextEdit* textConnectionStatus() const;

    //<! Returns the button for browsing directories.
    inline QPushButton* buttonBrowseDirs() const;

    //<! Returns the button for testing the connection to the log collector service.
    inline QPushButton* buttonTestConnection() const;

//////////////////////////////////////////////////////////////////////////
// Hidden member variables
//////////////////////////////////////////////////////////////////////////
private:
    QLineEdit*                              mEditLocation;  //!< The folder of the log files.
    QLineEdit*                              mEditFileName;  //!< The name of the log file.
    QLineEdit*                              mEditAddress;   //!< The address of the log collector service.
    QLineEdit*                              mEditPort;      //!< The port of the log collector service.
    QTextEdit*                              mTextStatus;    //!< The result of the connection test.
    QPushButton*                            mButtonBrowse;  //!< Selects the folder of the log files.
    QPushButton*                            mButtonTest;    //!< Tests the connection.
    QRegularExpressionValidator             mPortValidator; //!< The validator for the port number input.
    bool                                    mTestTriggered; //!< Flag indicating if the test connection is triggered.
    bool                                    mLoaded;        //!< True once the fields were filled from the configuration.
    bool                                    mObserverOwned; //!< True when this page started the log observer runtime.
    QString                                 mAddress;       //!< The address of the log collector service.
    uint16_t                                mPort;          //!< The port number of the log collector service.
    QString                                 mLogFileName;   //!< The name of the log file.
    QString                                 mLogLocation;   //!< The directory where the log file is stored.
    QMetaObject::Connection                 mTestConnect;   //<! Connection for the log collector service connection test.
    QMetaObject::Connection                 mTestMessage;   //<! Connection for the log collector service message test.

//////////////////////////////////////////////////////////////////////////
// Forbidden calls.
//////////////////////////////////////////////////////////////////////////
private:
    OptionPageLogging() = delete; // Disable default constructor
    AREG_NOCOPY_NOMOVE(OptionPageLogging);
};

#endif // LUSAN_VIEW_COMMON_OPTIONPAGELOGGING_HPP
