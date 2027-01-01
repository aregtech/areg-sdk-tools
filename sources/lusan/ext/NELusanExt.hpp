#ifndef LUSAN_EXT_NELUSANEXT_HPP
#define LUSAN_EXT_NELUSANEXT_HPP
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
 *  \file        lusan/ext/NELusanExt.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan extensions, the places an extension adds to and the data it hands over.
 *
 ************************************************************************/

#include <QString>

#include <cstdint>
#include <functional>

namespace areg
{
    struct LogEntry;
}

class LogViewerBase;
class OptionPageBase;
class StateMachineModel;
class QWidget;

/**
 * \namespace   NELusanExt
 * \brief       The anchors of the main window and the types an extension returns.
 **/
namespace NELusanExt
{
    /**
     * \brief   A place in the main window where an extension may add entries. An anchor is
     *          named after the place. Without a registered extension it adds nothing.
     **/
    enum class eAnchor : int
    {
          FileOpen          = 0 //!< File menu, after the entries that open a document or a log.
        , FileEnd               //!< File menu, after the recent files and before Exit.
        , EditEnd               //!< Edit menu, after the last entry.
        , ViewPanels            //!< View menu, after the entries that show the panels.
        , DesignEnd             //!< Design menu, after the last entry.
        , ToolsBegin            //!< Tools menu, before Options.
        , ToolsEnd              //!< Tools menu, after Options.
        , HelpEnd               //!< Help menu, before the About entries. An entry with the key F1 takes it from Documentation.
        , ToolbarFile           //!< File toolbar, after the last button.
        , ToolbarEdit           //!< Edit toolbar, after the last button.
        , ToolbarView           //!< View toolbar, after the last button.
        , StatusBarRight        //!< Status bar, right of the permanent indicators.
    };

    /**
     * \brief   The table a log row menu is opened in.
     **/
    enum class eLogRowPlace : int
    {
          LogWindow     = 0 //!< The table of a log window, live or offline.
        , ScopeOutput       //!< The table of the Scope Output page.
    };

    /**
     * \brief   The log row a menu is opened on.
     **/
    struct sLogRow
    {
        eLogRowPlace    place   { eLogRowPlace::LogWindow };    //!< The table the menu is opened in.
        LogViewerBase*  viewer  { nullptr };    //!< The log window the row belongs to, or nullptr.
        uint32_t        rowId   { 0u };         //!< The database id of the row, or 0 if the menu is not on a row.
        uint32_t        childId { 0u };         //!< The id an extension gave the child row the menu is on, or 0 on a log row.
    };

    /**
     * \brief   What the menu of the state machine diagram is opened on.
     **/
    enum class eCanvasElement : int
    {
          Canvas        = 0 //!< The free area of the diagram.
        , State             //!< A state.
        , Transition        //!< A transition between two states.
        , Note              //!< A note.
    };

    /**
     * \brief   The place in the state machine diagram a menu is opened on.
     **/
    struct sCanvasPlace
    {
        StateMachineModel*  model       { nullptr };    //!< The document of the diagram.
        uint32_t            levelId     { 0u };         //!< The id of the level that is shown.
        eCanvasElement      element     { eCanvasElement::Canvas }; //!< What the menu is opened on.
        uint32_t            elementId   { 0u };         //!< The id of the state, transition or note, or 0.
    };

    //!< Returns true if the log passes. Called for each log row, so it must be fast.
    using LogTest = std::function<bool(const areg::LogEntry&)>;

    /**
     * \brief   A page an extension adds to the settings dialog.
     **/
    struct sOptionPage
    {
        QString         title;  //!< The name shown in the page list of the settings dialog.
        OptionPageBase* page;   //!< The page, created with the settings dialog as its parent.
    };

    /**
     * \brief   A page an extension adds to the Output Window, shown as a tab.
     **/
    struct sOutputPage
    {
        QString     title;  //!< The text of the tab.
        QWidget*    page;   //!< The page, created with the Output Window content as its parent.
        bool        isLogPage{ false }; //!< The page shows the logs of the active log window. It stays in front when a log window opens.
    };
}

#endif  // LUSAN_EXT_NELUSANEXT_HPP
