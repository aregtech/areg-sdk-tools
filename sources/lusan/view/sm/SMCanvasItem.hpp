#ifndef LUSAN_VIEW_SM_SMCANVASITEM_HPP
#define LUSAN_VIEW_SM_SMCANVASITEM_HPP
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
 *  \file        lusan/view/sm/SMCanvasItem.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM design canvas item base.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QGraphicsItem>
#include <QString>

#include <cstdint>

/**
 * \class   SMCanvasItem
 * \brief   The base of every diagram item. It links the item to its document element
 *          by ID (the only model link an item may hold), keeps the scene's ID lookup
 *          up to date, and snaps interactive position changes to the grid.
 **/
class SMCanvasItem : public QGraphicsItem
{
public:
    /**
     * \enum    eConnHighlight
     * \brief   The connection-highlight overlay of an item: how it relates to the
     *          currently selected element(s). Set by the scene, rendered by the item.
     **/
    enum class eConnHighlight
    {
          None      //!< Not connected to the selection.
        , Outgoing  //!< Leaves a selected state.
        , Incoming  //!< Enters a selected state.
        , Both      //!< Both ends touch the selection (self- or intra-selection edge).
    };

    /**
     * \enum    eRunState
     * \brief   What the element does in a run of the state machine that the diagram shows.
     **/
    enum class eRunState
    {
          None      //!< The diagram shows no run.
        , Idle      //!< Not a part of the current step.
        , Active    //!< The state is active.
        , Taken     //!< The transition was taken in the current step.
        , Missed    //!< The state is active and did not process the stimulus.
        , Unreached //!< The run never came here.
    };

    //!< The run state of an element, and the texts drawn below its box.
    struct sRunInfo
    {
        eRunState   state   { eRunState::None };
        QString     inner   { };    //!< The active states inside a composite state. A click looks inside.
        QString     note    { };    //!< What went wrong here.

        inline bool operator == (const sRunInfo& other) const
        {
            return (state == other.state) && (inner == other.inner) && (note == other.note);
        }
    };

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Creates the item of a document element.
     * \param   elementId   The document element ID the item renders.
     * \param   parent      The parent graphics item.
     **/
    explicit SMCanvasItem(uint32_t elementId, QGraphicsItem* parent = nullptr);
    virtual ~SMCanvasItem();

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Returns the ID of the document element the item renders.
     **/
    inline uint32_t getElementId() const;

    /**
     * \brief   The connection-highlight overlay state.
     **/
    inline eConnHighlight getConnHighlight() const;
    void setConnHighlight(eConnHighlight highlight);

    /**
     * \brief   The run state. Set by the scene, drawn by the item.
     **/
    inline const sRunInfo& getRunInfo() const;
    void setRunInfo(const sRunInfo& info);

    /**
     * \brief   Returns true if the scene of the item only shows the document and changes nothing.
     **/
    bool isViewOnly() const;

    /**
     * \brief   Re-reads the rendered element's model and layout state. Called by the
     *          scene when a change notification names this item's element.
     **/
    virtual void updateFromModel();

    /**
     * \brief   Ends any in-place editor the item is hosting, committing it exactly as a
     *          focus-out would. Called when the canvas switches to another tool: arming a
     *          placement tool is a mode switch, and an editor left open behind it keeps its
     *          proxy widget's cursor, which masks the tool's crosshair.
     **/
    virtual void finishInlineEdit();

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    /**
     * \brief   Returns the opacity the item is drawn with in its run state.
     **/
    double runOpacity() const;

    virtual QVariant itemChange(GraphicsItemChange change, const QVariant& value) override;

    /**
     * \brief   Registers the item as the reference of the move gesture that starts here: the
     *          whole selection follows the step this item's snapping produces, so a multiple
     *          selection travels in parallel instead of each box rounding to its own cell.
     **/
    virtual void mousePressEvent(QGraphicsSceneMouseEvent* event) override;

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    const uint32_t  mElementId;     //!< The rendered document element's ID.
    eConnHighlight  mConnHighlight; //!< The connection-highlight overlay state.
    sRunInfo        mRunInfo;       //!< The run state.
};

//////////////////////////////////////////////////////////////////////////
// SMCanvasItem inline methods
//////////////////////////////////////////////////////////////////////////

inline uint32_t SMCanvasItem::getElementId() const
{
    return mElementId;
}

inline SMCanvasItem::eConnHighlight SMCanvasItem::getConnHighlight() const
{
    return mConnHighlight;
}

inline const SMCanvasItem::sRunInfo& SMCanvasItem::getRunInfo() const
{
    return mRunInfo;
}

#endif  // LUSAN_VIEW_SM_SMCANVASITEM_HPP
