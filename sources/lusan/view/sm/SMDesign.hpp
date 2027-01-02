#ifndef LUSAN_VIEW_SM_SMDESIGN_HPP
#define LUSAN_VIEW_SM_SMDESIGN_HPP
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
 *  \file        lusan/view/sm/SMDesign.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSM editor Design page.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include <QMainWindow>

#include "lusan/data/sm/SMReferences.hpp"
#include "lusan/model/sm/SMGoToDef.hpp"
#include "lusan/view/sm/NESMDesign.hpp"

#include <QAbstractSlider>
#include <QHash>
#include <QList>
#include <QPoint>
#include <cstdint>
#include <memory>

/************************************************************************
 * Dependencies
 ************************************************************************/
class QAction;
class QComboBox;
class QDockWidget;
class QHBoxLayout;
class QKeyEvent;
class QLabel;
class SearchLineEdit;
class QLineEdit;
class QMenu;
class QScrollBar;
class QToolBar;
class QToolButton;
class SMClipboardContent;
class SMEdgeItem;
class SMGraphicsView;
class SMOutlinePanel;
class SMPropertiesPanel;
class SMScene;
class SMSceneManager;
class SMStateData;
class StateMachineModel;
enum class eDocElementKind;

/**
 * \class   SMDesign
 * \brief   The Design page: a QMainWindow whose central widget is the breadcrumb of the
 *          machine-level path and the graphics viewport over the displayed level's scene.
 *          It hosts, inside the page, its own drawing toolbar (a real QToolBar, movable to
 *          the page's edges) plus the Properties and Outline dock panels. The
 *          viewport, grid, editing, and level-navigation commands are exposed as actions so
 *          the toolbar, Design menu, and context menus dispatch to the same set. Each level's
 *          zoom and scroll is persisted in its View layout entry and restored on return.
 **/
class SMDesign : public QMainWindow
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \enum    eDeclareKind
     * \brief   The registry entry kind of one "Add Declaration" dropdown entry
     *          . Submachine imports are not listed - no page exists yet for
     *          them.
     **/
    enum class eDeclareKind
    {
          Trigger
        , Action
        , Condition
        , Event
        , Timer
        , Attribute
        , Constant
        , DataType
    };

    /**
     * \struct  ToolGroup
     * \brief   One named group of drawing-toolbar actions, ordered by importance. The
     *          navigation dock's Design Toolbar tab lays these out as collapsible sections.
     **/
    struct ToolGroup
    {
        QString         title;      //!< The group heading.
        QList<QAction*> actions;    //!< The group's actions, in display order.
    };

//////////////////////////////////////////////////////////////////////////
// Constructor / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    explicit SMDesign(StateMachineModel& model, QWidget* parent = nullptr);
    virtual ~SMDesign();

//////////////////////////////////////////////////////////////////////////
// Attributes
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Shows or hides the in-page drawing toolbar (: hideable via the
     *          application View menu; every toolbar command remains reachable via the
     *          Design menu, context menus, and shortcuts).
     **/
    void setToolbarVisible(bool visible);
    bool isToolbarVisible() const;

    /**
     * \brief   Shows or hides the in-page Properties / Outline dock panels. Driven by the
     *          global widget placement: when a panel is moved to the Navigation
     *          Window or hidden, its in-page dock is hidden so it never shows in both places.
     **/
    void setPropertiesVisible(bool visible);
    bool isPropertiesVisible() const;
    void setOutlineVisible(bool visible);
    bool isOutlineVisible() const;

    /**
     * \brief   Sets the width the Properties dock opens with, so the panel comes up as wide as
     *          the navigation tree. Ignored once the page has been shown and the dock has taken
     *          a width, so it never overrules a width the user has dragged.
     * \param   width   The wanted width in device independent pixels. Values below the panel
     *                  minimum are ignored.
     **/
    void setPropertiesWidth(int width);

    /**
     * \brief   Reveals a validation finding: a registry entry switches the editor page; a
     *          state, transition, condition or operation navigates the canvas to its level,
     *          selects it, and (for transition-owned findings) focuses the Conditions tab.
     *          Called by the output window's Validation tab, which owns the findings list.
     * \param   rule    The check that produced the finding, carried through to the page that
     *                  answers it; 0 when the caller has none to give.
     **/
    void navigateToIssue(uint32_t elementId, eDocElementKind kind, int rule = 0);

    /**
     * \brief   Records where each of the three design widgets (toolbar, Properties, Outline)
     *          currently lives, so the canvas context menu's View submenu can show the correct
     *          check marks. Values match MdiMainWindow's eDesignWidget / eDesignPlace ints.
     * \param   toolbar     Placement of the drawing toolbar (0 hidden, 1 in design, 2 in nav).
     * \param   properties  Placement of the Properties panel.
     * \param   outline     Placement of the Outline panel.
     **/
    void setPlacementState(int toolbar, int properties, int outline);

    /**
     * \brief   Applies the toolbutton display style (icon only / text beside / text under) to
     *          the in-page drawing toolbar. Driven by the application View menu's Toolbutton
     *          Mode submenu; the chosen style is persisted and seeded on the next page's toolbar.
     **/
    void setToolbarStyle(Qt::ToolButtonStyle style);

    /**
     * \brief   Reveals and focuses the canvas search field (the Find command). The
     *          main window's Edit > Find routes here so a single Ctrl+F owner drives
     *          the search, avoiding an ambiguous shortcut with the window action.
     **/
    void beginSearch();

    /**
     * \brief   Seeds the search from a selected registry entry (or state): fills the box with
     *          \p text and lists exactly that entry's usage sites, identified by \p target +
     *          \p id, so a same-named entry of another kind is ignored. Editing the text
     *          reverts to the free-text name/ID scan.
     **/
    void beginSearch(const QString& text, SMReferences::eTarget target, uint32_t id);

    /**
     * \brief   Cycles to the next (step > 0) or previous (step < 0) canvas-search match,
     *          recomputing matches first when the cache is empty.
     * \param   step    Direction to step: +1 for next match, -1 for previous match.
     **/
    void advanceSearch(int step = 1);

    /**
     * \brief   Navigates the canvas to the referencing state (\p isState) or transition and
     *          selects it. Drives where-used popup navigation from any page (the window brings
     *          the Design page forward first).
     **/
    void revealReference(uint32_t elementId, bool isState);

    /**
     * \brief   Shows the where-used popup for the single selected state (Find Usages /
     *          Shift+F12 on the Design page). Shows an information box when the selection is
     *          not exactly one state.
     **/
    void whereUsedForSelection();

    /**
     * \brief   Go to Declaration (F12) for the single selected canvas element: resolves the
     *          registry declarations the selected state or transition references and, if there
     *          is more than one, offers a picker; a single target navigates directly. Shows an
     *          information box when nothing referenceable is selected. Navigation itself is
     *          emitted via signalNavigateToDefinition so the owning window switches pages.
     **/
    void gotoDefinitionForSelection();

    /**
     * \brief   Returns the scene of the displayed machine level.
     **/
    inline SMScene& getScene() const;

    /**
     * \brief   Returns the canvas viewport.
     **/
    inline SMGraphicsView& getView() const;

    /**
     * \brief   Returns the machine-level scene manager (navigation and scene cache).
     **/
    inline SMSceneManager& getSceneManager() const;

    /**
     * \brief   Returns the document facade. Exposed so the main window can bind the global
     *          Outline/Properties docks to the active Design page's model.
     **/
    inline StateMachineModel& getModel() const;

    /**
     * \brief   Returns the breadcrumb bar widget (the clickable ancestor buttons and the
     *          bold current-level label). Exposed so tests can scope a `QToolButton`
     *          search to the breadcrumb without also matching the drawing toolbar.
     **/
    inline QWidget* getBreadcrumb() const;

    /**
     * \brief   The viewport and grid command actions.
     **/
    inline QAction* actionZoomIn() const;
    inline QAction* actionZoomOut() const;
    inline QAction* actionZoomReset() const;
    inline QAction* actionZoomFit() const;
    inline QAction* actionToggleGrid() const;
    inline QAction* actionGridDots() const;
    inline QAction* actionGridDotSize() const;
    inline QAction* actionToggleSnap() const;
    inline QAction* actionGridSize() const;
    inline QAction* actionSelectAll() const;

    /**
     * \brief   The undo/redo actions (no shortcut of their own - Ctrl+Z/Ctrl+Y are the
     *          global Edit-menu shortcut; these exist so the canvas toolbar/Design menu
     *          carry the "General" group's Undo/Redo).
     **/
    inline QAction* actionUndo() const;
    inline QAction* actionRedo() const;

    /**
     * \brief   The state editing actions: placement tools, delete, and rename.
     **/
    inline QAction* actionAddState() const;
    inline QAction* actionAddFinalState() const;
    inline QAction* actionAddHistoryState() const;
    inline QAction* actionAddTransition() const;
    inline QAction* actionAddNote() const;
    inline QAction* actionDelete() const;
    inline QAction* actionRename() const;

    /**
     * \brief   The clipboard actions: cut, copy, paste, and duplicate.
     **/
    inline QAction* actionCut() const;
    inline QAction* actionCopy() const;
    inline QAction* actionPaste() const;
    inline QAction* actionDuplicate() const;

    /**
     * \brief   The appearance actions: color swatches, alignment, and distribution.
     **/
    inline QAction* actionStateColor() const;
    inline QAction* actionEdgeColor() const;
    inline QAction* actionNoteColor() const;
    /**
     * \brief   The single "Set Color" action for the toolbar: applies a picked color to the
     *          current selection (states, transitions, and/or notes), disabled when nothing
     *          is selected. The per-kind color actions above remain for the context menus.
     **/
    inline QAction* actionSetColor() const;
    inline QAction* actionAlignLeft() const;
    inline QAction* actionAlignRight() const;
    inline QAction* actionAlignTop() const;
    inline QAction* actionAlignBottom() const;
    inline QAction* actionDistributeHorizontal() const;
    inline QAction* actionDistributeVertical() const;

    /**
     * \brief   The transition editing actions: internal transition, stimulus picker,
     *          and priority reorder.
     **/
    inline QAction* actionAddInternal() const;
    inline QAction* actionSetStimulus() const;
    inline QAction* actionRaisePriority() const;
    inline QAction* actionLowerPriority() const;

    /**
     * \brief   The hierarchy actions: convert to composite, descend, and ascend.
     **/
    inline QAction* actionAddSubstate() const;
    inline QAction* actionEnterSubmachine() const;
    inline QAction* actionGoToParent() const;
    inline QAction* actionAddSubmachine() const;
    inline QAction* actionRemoveSubmachine() const;
    inline QAction* actionCenterMachine() const;

    /**
     * \brief   Deletes the current selection after confirmation: selected states (with
     *          painted substates and connected transitions), or selected transitions, as
     *          one undo step. Selecting a submachine level's Start deletes that submachine;
     *          the machine's own Start is never deleted.
     **/
    void deleteSelection();

    /**
     * \brief   Copies the selection (states with their subtrees, notes, registry
     *          entries) to the system clipboard; no-op when nothing is copyable.
     **/
    void copySelection();

    /**
     * \brief   Copies the selection to the clipboard and deletes the copied states and
     *          notes as one undo step, without confirmation. Registry entries are
     *          copied but never deleted here.
     **/
    void cutSelection();

    /**
     * \brief   Pastes the clipboard payload into the displayed level as one undo step:
     *          fresh IDs, `Name_<id>` collision renames, registry merge by name, and a
     *          grid-step position offset. The pasted elements become the selection.
     **/
    void pasteClipboard();

    //!< Returns true when the current selection holds at least one copyable canvas element.
    bool canCopySelection() const;

    //!< Returns true when the document is writable and the selection can be cut.
    bool canCutSelection() const;

    //!< Returns true when the document is writable and the clipboard holds an FSM payload.
    bool canPasteClipboard() const;

    /**
     * \brief   Duplicates the selection in place (copy + paste in one step, without
     *          touching the system clipboard).
     **/
    void duplicateSelection();

    /**
     * \brief   The "Add Declaration" dropdown entries, in display order, each requesting
     *          signalDeclareRequested(kind) when triggered.
     **/
    QList<QAction*> declareActions() const;

    /**
     * \brief   Returns the drawing commands grouped and ordered by importance (Design,
     *          Declare, Alignment, Navigate, Color, Grid, Edit, Zoom). The navigation dock's
     *          Design Toolbar tab builds its collapsible sections from this.
     **/
    QList<ToolGroup> toolGroups() const;

    /**
     * \brief   Builds the same group/action structure as toolGroups(), but with fresh,
     *          disabled display-only actions parented to \p owner. The navigation dock's
     *          Design Toolbar tab shows these while no State Machine document is active,
     *          so the toolbar always presents its buttons.
     **/
    static QList<ToolGroup> placeholderToolGroups(QObject& owner);

    /**
     * \brief   Fills \p menu with the page's commands in menu order. The page owns this list
     *          so the main window's Design menu cannot drift away from the drawing toolbar.
     **/
    void populateDesignMenu(QMenu& menu);

    /**
     * \brief   True when \p action activates a placement tool (Add State/Final/Transition/
     *          Note); on true, \p toolOut receives the tool so the toolbar can arm it sticky
     *          on a double-click.
     **/
    bool placementToolFor(QAction* action, NESMDesign::eCanvasTool& toolOut) const;

    /**
     * \brief   Arms the given placement tool sticky on the live scene (double-click gesture).
     **/
    void armStickyTool(NESMDesign::eCanvasTool tool);

//////////////////////////////////////////////////////////////////////////
// Signals
//////////////////////////////////////////////////////////////////////////
signals:
    /**
     * \brief   Emitted by a Declare-dropdown entry; StateMachine switches to the owning
     *          page and starts a new entry of the requested kind.
     **/
    void signalDeclareRequested(SMDesign::eDeclareKind kind);

    /**
     * \brief   Asks the owning window to register another machine and, when \p hostStateId is not
     *          zero, host it on that state -- both in one undo entry. The browse dialog belongs to
     *          the Includes page, and the canvas does not reach into a sibling page.
     **/
    void signalAddSubmachineRequested(uint32_t hostStateId);

    /**
     * \brief   Emitted by the canvas context menu's View submenu; the owning window moves the
     *          given design widget to the requested home. The arguments match
     *          MdiMainWindow's eDesignWidget / eDesignPlace ints (widget: 0 toolbar, 1
     *          Properties, 2 Outline; place: 1 in Design page, 2 in Navigation Window).
     **/
    void signalPlaceDesignWidget(int widget, int place);

    /**
     * \brief   Asks the owning window to bring the output window's Validation tab forward.
     *          \p step is 0 to only show it, +1 for the next finding (F8), -1 for the previous
     *          (Shift+F8). The findings list is global to the window, so the page can only ask.
     **/
    void signalShowValidation(int step);

    /**
     * \brief   Emitted when a validation finding on a registry entry is activated; the owning
     *          window brings that entry's editor page forward and selects \p elementId on it
     *          (states/transitions are handled on the canvas, so those never reach this
     *          signal). \p rule lets the landing accent the field the check blames.
     **/
    void signalNavigateToPage(eDocElementKind kind, uint32_t elementId, int rule);

    /**
     * \brief   Emitted by Go to Declaration (F12 or the canvas context menu) to navigate from a
     *          canvas use to its declaration; the owning window switches to the declaration's
     *          page and selects the row. States are revealed on the canvas, not through this.
     **/
    void signalNavigateToDefinition(SMReferences::eTarget kind, uint32_t declId);

    /**
     * \brief   Emitted when the user descends into a state that hosts an imported machine. The
     *          import is a document of its own, so the canvas cannot show it: the owning window
     *          opens the file read-only instead.
     * \param   stateId The hosting state.
     * \param   alias   The import alias the state names.
     **/
    void signalOpenImport(uint32_t stateId, const QString& alias);

//////////////////////////////////////////////////////////////////////////
// Overrides
//////////////////////////////////////////////////////////////////////////
protected:
    /**
     * \brief   Claims the page's shortcuts while the canvas has focus, so
     *          window-wide shortcuts of other pages cannot swallow them.
     **/
    virtual bool eventFilter(QObject* watched, QEvent* event) override;

    /**
     * \brief   Measures the zoom box again when the application style changes. The styles do
     *          not agree on how tall a combo box has to be.
     **/
    virtual void changeEvent(QEvent* event) override;

    /**
     * \brief   Gives the Properties dock its width the first time the page comes up.
     **/
    virtual void showEvent(QShowEvent* event) override;

    /**
     * \brief   Gives the Properties dock its width back once the page is wide enough to hold it.
     **/
    virtual void resizeEvent(QResizeEvent* event) override;

    /**
     * \brief   Keeps the Properties dock width the user sets by dragging the dock separator.
     **/
    virtual bool event(QEvent* event) override;

public:
    /**
     * \brief   Suppresses the stock dock/toolbar right-click list. Hiding a design widget
     *          through it would bypass the placement the main window persists, so the panel
     *          would reappear on the next activation. The View menus own these commands.
     **/
    virtual QMenu* createPopupMenu(void) override;

//////////////////////////////////////////////////////////////////////////
// Hidden methods
//////////////////////////////////////////////////////////////////////////
private slots:
    void onDocumentReloaded();

    /**
     * \brief   Switches the transition the shape action was aimed at between polyline and arc.
     **/
    void onToggleEdgeShape();

    /**
     * \brief   Builds and shows the context-sensitive right-click menu (canvas / state /
     *          transition / note) at the given viewport position.
     **/
    void onViewContextMenuRequested(const QPoint& pos);

    /**
     * \brief   Reacts to a level switch: swaps the view's scene, applies the grid
     *          settings, restores the level's viewport, and refreshes the breadcrumb.
     **/
    void onLevelChanged(uint32_t levelId);

    /**
     * \brief   Mirrors the armed canvas tool on its action (checked) and on the canvas
     *          cursor, so the user sees which tool is active no matter which surface armed
     *          it -- toolbar, Design menu, context menu, or shortcut.
     **/
    void onToolChanged(NESMDesign::eCanvasTool tool);

    /**
     * \brief   Persists the displayed level's zoom/scroll into its View layout entry
     *          through a coalesced undo command; no-op while a restore is in progress
     *          or when the stored entry already matches.
     **/
    void onViewportChanged();

    /**
     * \brief   Re-applies the persisted viewport when an undo/redo changed the displayed
     *          level's View entry.
     **/
    void onModelLayoutChanged(const QList<uint32_t>& ownerIds);

private:
    void setupActions();

    /**
     * \brief   Builds the in-page drawing toolbar: a real QToolBar (icon-only by default,
     *          seeded from the persisted style), one button per action of toolGroups() with
     *          a separator between groups, movable to any of the page's four edges.
     **/
    void buildDesignToolbar();

    /**
     * \brief   Builds the in-page Properties (right, top) and Outline (right, below) dock
     *          panels, bound to this page's model and scene manager, and wires the outline's
     *          rename/delete context actions to this page's own actions.
     **/
    void buildDesignPanels();

    /**
     * \brief   Rebuilds the breadcrumb from the current level path: clickable ancestor
     *          buttons and the bold current-level label.
     **/
    void rebuildBreadcrumb();

    /**
     * \brief   Updates the enabled state of the hierarchy actions from the selection
     *          and the current level.
     **/
    void updateNavActions();

    /**
     * \brief   Applies a level's persisted View entry to the viewport; without an entry
     *          falls back to 100% zoom centered on the content when \p applyDefault.
     **/
    void restoreViewport(uint32_t levelId, bool applyDefault);

    /**
     * \brief   Converts the single selected Normal state into a painted composite
     *          (nested StateList with its Start state) and enters the new level.
     **/
    void addSubstateToSelection();

    /**
     * \brief   Descends into the single selected composite state's submachine.
     **/
    void enterSelectedSubmachine();

    /**
     * \brief   The Insert key. With nothing selected it drops a new state in the middle of the
     *          view and starts its rename; with a single Normal state selected it opens that
     *          state's submachine, creating it first when the state has none. Other selections
     *          are left alone.
     **/
    void insertIntoSelection();

    /**
     * \brief   The F2 key. Opens the in-place editor of the selected state or note; for a
     *          transition, brings the Properties panel forward on its guard field.
     **/
    void editSelection();

    /**
     * \brief   Shows and raises the Properties panel if it is hidden.
     * \return  True if the panel exists and can take the focus.
     **/
    bool revealProperties();

    /**
     * \brief   Builds the row under the canvas: the zoom box and the horizontal scrollbar,
     *          which share one line. The view's own scrollbar is switched off and mirrored
     *          into the row's bar, so no space is spent on a strip of its own.
     * \return  The finished row.
     **/
    QWidget* buildBottomBar();

    //!< Gives the zoom box and the bar under the canvas the height the active style needs.
    void applyZoomBoxMetrics(void);

    //!< Gives the Properties dock the width held in mPanelWidth.
    void applyPanelWidth(void);

    /**
     * \brief   Builds the column right of the canvas: the vertical scrollbar between its two
     *          step arrows, matching the row under the canvas.
     * \return  The finished column.
     **/
    QWidget* buildRightBar();

    /**
     * \brief   Creates one scrollbar step arrow. The theme draws scrollbars without their own
     *          step buttons, so the row and the column carry a pair each.
     * \param   bar     The scrollbar the arrow steps.
     * \param   arrow   The direction the arrow points.
     * \param   name    The object name the theme styles the arrow by.
     * \param   tip     The tool tip.
     * \param   action  The slider action one click triggers.
     * \return  The finished button.
     **/
    QToolButton* createScrollStep(QScrollBar* bar, Qt::ArrowType arrow, const QString& name, const QString& tip, QAbstractSlider::SliderAction action);

    /**
     * \brief   Ties a shown scrollbar to the hidden one the view scrolls by: range, steps and
     *          value follow the view, and dragging the shown bar scrolls the view.
     * \param   source  The view's own scrollbar, which stays the scroll source.
     * \param   shown   The bar the user sees and drags.
     **/
    void mirrorScrollBar(QScrollBar* source, QScrollBar* shown);

    /**
     * \brief   Returns the thickness of a scrollbar, which is the height of the row under the
     *          canvas and the width of the column right of it.
     **/
    int scrollExtent(void) const;

    /**
     * \brief   Zooms the view and writes the reached percentage back into the zoom box.
     * \param   percent     The wanted zoom, or 0 to fit the machine into the view.
     **/
    void applyZoom(int percent);

    /**
     * \brief   Reads a percentage out of what was typed into the zoom box ("150", "150 %")
     *          and applies it. Text without digits restores the current zoom.
     **/
    void applyZoomText(const QString& text);

    /**
     * \brief   Asks the window for another machine, naming the state that should host it.
     **/
    void addSubmachineToSelection();

    /**
     * \brief   Takes the submachine off the selected state: unlinks an imported one, or deletes
     *          a painted subtree after confirming how much goes with it.
     **/
    void removeSubmachineFromSelection();

    /**
     * \brief   Brings the level's painted content back into view: centers it
     *          when it fits the viewport, otherwise anchors its top-left near the viewport's
     *          top-left corner (about 64 device pixels in), keeping the current zoom.
     **/
    void centerMachine();

    /**
     * \brief   Deletes the painted submachine the canvas currently displays and steps out to
     *          the host state's own level, as one undo step. Confirms first when the level
     *          holds more than its Start state. No effect on the root level.
     **/
    void deleteDisplayedSubmachine();

    /**
     * \brief   Deletes the selected transition edges after confirmation, one undo step.
     **/
    void deleteSelectedEdges();

    /**
     * \brief   Deletes the selected notes (no confirmation - diagram-only annotations),
     *          one undo step.
     **/
    void deleteSelectedNotes();

    /**
     * \brief   Reorders the single selected transition by one step in document order
     *          (priority); \p raise moves it earlier (higher priority).
     **/
    void reorderSelectedTransition(bool raise);

    /**
     * \brief   Opens a picker over the shared registries to set the selected transition's
     *          stimulus (kind + name).
     **/
    void setStimulusOfSelection();

    /**
     * \brief   Opens the operations editor dialog for a state's entry or exit list (the
     *          context-menu access path; the Properties panel embeds the same editor).
     **/
    void openStateOperationsDialog(uint32_t stateId, bool entry);

    /**
     * \brief   Opens the internal transitions editor dialog for a state (the context-menu access
     *          path, beside Enter/Exit Actions; the Properties panel's `Internal` tab embeds the
     *          same editor).
     * \param   stateId         The state whose internal transitions are edited.
     * \param   transitionId    The one to preselect, or 0 for the first.
     **/
    void openInternalDialog(uint32_t stateId, uint32_t transitionId = 0u);

    /**
     * \brief   Opens the operations editor dialog for a transition's operation list.
     **/
    void openTransitionOperationsDialog(uint32_t transitionId);

    /**
     * \brief   Adds an internal transition (no target; runs its operations without
     *          exit/entry) to the single selected state.
     **/
    void addInternalToSelection();

    /**
     * \brief   Adds the state/transition's note-management entries (Add Note, or Edit Note +
     *          Remove Note when one exists) to a context menu for the given owner element.
     * \param   menu    The menu to extend.
     * \param   ownerId The state or transition element ID.
     * \param   isState True for a state owner, false for a transition owner.
     **/
    /**
     * \brief   Adds the polyline/arc toggle to a transition's context menu.
     **/
    void addEdgeShapeMenu(QMenu& menu, SMEdgeItem& edge);

    /**
     * \brief   Retargets the one shape-toggle action at \p edge (nullptr = the current selection)
     *          and relabels it for what it would do next. Returns the action, ready to be added.
     **/
    QAction* shapeToggleAction(SMEdgeItem* edge);

    /**
     * \brief   The single selected transition's item, or nullptr when the selection is not
     *          exactly one transition.
     **/
    SMEdgeItem* selectedEdge() const;

    /**
     * \brief   Adds the History submenu (None / Shallow / Deep, the current one checked) to a
     *          state's context menu. Present on every state so the mode is discoverable, but
     *          greyed on a state without a submachine -- there is nothing to remember there.
     **/
    void addHistoryMenu(QMenu& menu, uint32_t stateId);

    void addNoteMenuEntries(QMenu& menu, uint32_t ownerId, bool isState);

    /**
     * \brief   Creates a note bound to the given owner (if none exists) and opens its editor.
     **/
    void addOwnedNote(uint32_t ownerId, bool isState);

    /**
     * \brief   Opens the note editor of the given owner's state/transition item.
     **/
    void editOwnedNote(uint32_t ownerId);

    /**
     * \brief   Removes the note bound to the given owner, as one undo step.
     **/
    void removeOwnedNote(uint32_t ownerId);

    /**
     * \enum    eColorTarget
     * \brief   Which kind of selected item a color-apply action targets.
     **/
    enum class eColorTarget { State, Edge, Note };

    /**
     * \brief   Opens a color picker and applies the chosen color to every selected item of
     *          the given kind, as one undo step ("State Color"/"analogous" edge
     *          color); no-op when the selection has none of that kind.
     **/
    void applyColorToSelection(eColorTarget target);

    /**
     * \brief   Opens a color picker and applies the chosen color to every selected item of
     *          any kind (states, transitions, notes) as one undo step; no-op on an empty
     *          selection. Backs the toolbar's single "Set Color" action.
     **/
    void applyColorToCurrentSelection();

    /**
     * \enum    eAlign
     * \brief   The alignment edge for alignSelection().
     **/
    enum class eAlign { Left, Right, Top, Bottom };

    /**
     * \brief   Aligns every selected state/note box to the given edge of the selection's
     *          bounding box, as one undo step; no-op on a single-element selection.
     **/
    void alignSelection(eAlign align);

    /**
     * \enum    eDistribute
     * \brief   The axis for distributeSelection().
     **/
    enum class eDistribute { Horizontal, Vertical };

    /**
     * \brief   Spaces every selected state/note box evenly (by center) along the given axis
     *          between the first and last (by position), as one undo step.
     **/
    void distributeSelection(eDistribute axis);

    /**
     * \brief   Builds and pushes the paste command for a parsed clipboard payload and
     *          selects the pasted elements.
     **/
    void pushPaste(std::unique_ptr<SMClipboardContent> content, const QString& text);

    /**
     * \brief   Returns the page action bound to the pressed key, or nullptr.
     **/
    QAction* matchAction(const QKeyEvent& event) const;

    /**
     * \brief   Rebuilds the scene cache for a (re)loaded document and shows its root level.
     **/
    void rebuildScene();

    /**
     * \brief   Gives every state that carries no Node layout entry a free, non-overlapping
     *          place on its level, as one undoable edit; no-op when the layout is complete.
     **/
    void autoPlaceMissingNodes();

    /**
     * \brief   Fills the scene with synthetic nodes when the
     *          LUSAN_SM_CANVAS_STRESS environment variable is set (performance check).
     **/
    void populateStressContent();

    /**
     * \struct  SearchHit
     * \brief   One canvas-search match: the machine level that draws it and the matched
     *          element (a state box or a transition edge).
     **/
    struct SearchHit
    {
        uint32_t    level;      //!< The level owner ID the element is drawn on.
        uint32_t    elementId;  //!< The matched state / transition element ID.
        bool        isState;    //!< True for a state, false for a transition.
    };

    /**
     * \brief   Recomputes the canvas-search matches for the current query and jumps to the
     *          first. Empty query clears the affordance; no match leaves the
     *          canvas unchanged with a "No match" note.
     **/
    void onSearchTextChanged();

    /**
     * \brief   Navigates to the match's level, selects it (reusing the highlight/selection
     *          path), and centers the viewport on it.
     **/
    void focusSearchHit(int index);

    //!< Navigates the canvas to the given level and selects/centers the canvas element.
    void revealOnCanvas(uint32_t levelId, uint32_t canvasElementId);

    //!< Updates the "current / total" match counter next to the search box.
    void updateSearchStatus();

    /**
     * \brief   Collects the matches of \p query over state names, transition stimuli, and
     *          transition targets in document order, recursing into painted submachines. A local name scan
     *          until a shared search index lands (one index, two surfaces).
     **/
    void collectSearchHits(const QString& query, const SMStateData& level, uint32_t levelId, QList<SearchHit>& out) const;

    /**
     * \brief   True if \p needle matches within \p hay under the active search options
     *          (match case, whole word, regular expression). An invalid regex matches nothing.
     **/
    bool matchText(const QString& hay, const QString& needle) const;

    //!< The owner id of the level that draws the state / transition \p id, or 0 if not found.
    uint32_t levelOfElement(uint32_t id, bool isState) const;

    /**
     * \brief   Resolves the declarations the canvas element \p elementId (\p isState selects a
     *          state vs a transition) references and drives go-to-declaration: none shows an
     *          information box, one navigates directly, several open a picker at \p globalPos.
     * \param   scope   Which part of the element to resolve (SMScene::eGotoScope, as int): the
     *                  whole element (GotoAll -- F12 / context menu), only the stimulus, or only
     *                  the operations. Ctrl+Shift links on an edge label pass a scoped value.
     **/
    void gotoDefinitionFor(uint32_t elementId, bool isState, const QPoint& globalPos, int scope = 0);

    /**
     * \brief   Drives go-to-declaration for an explicit reference set (a Ctrl+Shift click on one
     *          state-body operation row): resolves \p refs to declarations and navigates -- none
     *          shows an information box, one navigates directly, several open a picker at \p globalPos.
     **/
    void gotoDefinitionForRefs(const QList<SMReferences::Ref>& refs, const QPoint& globalPos);

    /**
     * \brief   Shared tail of the go-to-declaration paths: with the resolved \p targets, shows an
     *          information box when empty, navigates directly when there is one, or opens a picker
     *          at \p globalPos when there are several (so the app never guesses which to open).
     **/
    void navigateTargets(const QList<SMGoToDef::Target>& targets, const QPoint& globalPos);

    /**
     * \brief   Appends a "Go to Declaration" entry to a canvas context \p menu for the element
     *          \p elementId (\p isState selects a state vs a transition): a single referenced
     *          declaration becomes a direct item, several become a submenu. Adds nothing when the
     *          element references no declaration.
     **/
    void addGotoDeclarationMenu(QMenu& menu, uint32_t elementId, bool isState);

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:
    StateMachineModel&  mModel;         //!< The document facade.
    SMGraphicsView*     mView;          //!< The canvas viewport.
    SMSceneManager*     mSceneManager;  //!< The level navigation and scene cache.
    SMScene*            mScene;         //!< The displayed level's scene.
    QWidget*            mBreadcrumb;    //!< The level-path bar above the viewport.
    QHBoxLayout*        mBreadcrumbLayout; //!< The breadcrumb content layout.
    SearchLineEdit*     mSearchEdit;    //!< The canvas search box (find state / transition).
    QToolButton*        mSearchCase;    //!< Match-case option toggle, owned by the search box.
    QToolButton*        mSearchWord;    //!< Match-whole-word option toggle, owned by the search box.
    QToolButton*        mSearchRegex;   //!< Regular-expression option toggle, owned by the search box.
    QComboBox*          mZoomBox;       //!< Zoom readout and picker, left of the scrollbar.
    QScrollBar*         mHScroll;       //!< The canvas horizontal scrollbar, owned by the bottom
                                        //!< row so the zoom box can share its line. The view's
                                        //!< own bar stays hidden and remains the scroll source.
    QScrollBar*         mVScroll;       //!< The canvas vertical scrollbar, owned by the column
                                        //!< right of the canvas so it carries the same step
                                        //!< arrows as the row below.
    QList<SearchHit>    mSearchHits;    //!< The current query's matches, in document order.
    int                 mSearchIndex;   //!< The focused match index, or -1.
    bool                mSeedActive;    //!< True while the box holds an entry-seeded query (usage list).
    SMReferences::eTarget mSeedTarget;  //!< The seeded entry's kind (valid when mSeedActive).
    uint32_t            mSeedId;        //!< The seeded entry's id (valid when mSeedActive).
    QString             mSeedName;      //!< The seeded entry's name; editing away from it drops the seed.
    QToolBar*           mToolBar;       //!< The in-page drawing toolbar (movable to the page edges).
    QDockWidget*        mPropertiesDock;//!< The Properties dock (right, top) inside the Design page.
    QDockWidget*        mOutlineDock;   //!< The Outline dock (right, below Properties) inside the Design page.
    SMPropertiesPanel*  mProperties;    //!< The Properties editor hosted in mPropertiesDock.
    SMOutlinePanel*     mOutline;       //!< The Outline tree hosted in mOutlineDock.
    QAction*            mActZoomIn;     //!< Zoom one step in.
    QAction*            mActZoomOut;    //!< Zoom one step out.
    QAction*            mActZoomReset;  //!< Zoom to 100%.
    QAction*            mActZoomFit;    //!< Zoom to fit the level content.
    QAction*            mActToggleGrid; //!< Show / hide the grid.
    QAction*            mActGridDots;   //!< Render the grid as dots instead of lines.
    QAction*            mActGridDotSize;//!< Opens a dialog to change the dotted-grid dot size.
    QAction*            mActToggleSnap; //!< Toggle snap-to-grid.
    QAction*            mActGridSize;   //!< Opens a dialog to change the grid cell size.
    QAction*            mActSelectAll;  //!< Select every element on the level.
    QAction*            mActUndo;       //!< Undo (no shortcut; the Edit menu owns Ctrl+Z).
    QAction*            mActRedo;       //!< Redo (no shortcut; the Edit menu owns Ctrl+Y).
    QAction*            mActAddState;   //!< Activate the Add State tool.
    QAction*            mActAddFinal;   //!< Activate the Add Final State tool.
    QAction*            mActAddHistory; //!< Activate the Add History State tool.
    QAction*            mActAddTransition; //!< Activate the Add Transition tool.
    QAction*            mActAddNote;    //!< Activate the Add Note tool.
    QAction*            mActDelete;     //!< Delete the selection with confirmation.
    QAction*            mActRename;     //!< Edit the selected element in place.
    QAction*            mActInsert;     //!< Add a state, or open the selected state's submachine.
    QAction*            mActCut;        //!< Cut the selection to the clipboard.
    QAction*            mActCopy;       //!< Copy the selection to the clipboard.
    QAction*            mActPaste;      //!< Paste the clipboard into the shown level.
    QAction*            mActDuplicate;  //!< Duplicate the selection in place.
    QAction*            mActStateColor; //!< Apply a picked color to the selected states.
    QAction*            mActEdgeColor;  //!< Apply a picked color to the selected transitions.
    QAction*            mActEdgeShape;  //!< Toggle the selected transition between polyline and arc.
    QAction*            mActNoteColor;  //!< Apply a picked color to the selected notes.
    QAction*            mActSetColor;   //!< Toolbar: apply a picked color to the whole selection.
    QAction*            mActAlignLeft;  //!< Align selected boxes to the leftmost edge.
    QAction*            mActAlignRight; //!< Align selected boxes to the rightmost edge.
    QAction*            mActAlignTop;   //!< Align selected boxes to the topmost edge.
    QAction*            mActAlignBottom;//!< Align selected boxes to the bottommost edge.
    QAction*            mActDistributeH;//!< Distribute selected boxes evenly, horizontally.
    QAction*            mActDistributeV;//!< Distribute selected boxes evenly, vertically.
    QAction*            mActAddInternal;//!< Add an internal transition to the selected state.
    QAction*            mActSetStimulus;//!< Set the selected transition's stimulus.
    QAction*            mActRaisePriority; //!< Raise the selected transition's priority.
    QAction*            mActLowerPriority; //!< Lower the selected transition's priority.
    QAction*            mActAddSubstate;   //!< Convert the selected state to a composite.
    QAction*            mActEnterSubmachine; //!< Descend into the selected submachine.
    QAction*            mActGoToParent;    //!< Ascend to the parent level.
    QAction*            mActAddSubmachine;    //!< Register another machine and host it here.
    QAction*            mActRemoveSubmachine; //!< Take the submachine off the selected state.
    QAction*            mActCenterMachine; //!< Bring the painted machine back into view.
    QAction*            mActNewTrigger; //!< Declare dropdown: new trigger method.
    QAction*            mActNewAction;  //!< Declare dropdown: new action method.
    QAction*            mActNewCondition; //!< Declare dropdown: new condition method.
    QAction*            mActNewEvent;   //!< Declare dropdown: new event.
    QAction*            mActNewTimer;   //!< Declare dropdown: new timer.
    QAction*            mActNewAttribute; //!< Declare dropdown: new attribute.
    QAction*            mActNewConstant;  //!< Declare dropdown: new constant.
    QAction*            mActNewDataType;  //!< Declare dropdown: new data type.
    bool                mToolbarVisible;//!< Requested visibility of the in-page drawing toolbar.
    int                 mPlaceToolbar;  //!< Cached toolbar placement (for the context menu check marks).
    int                 mPlaceProperties; //!< Cached Properties placement (for the context menu check marks).
    int                 mPlaceOutline;  //!< Cached Outline placement (for the context menu check marks).
    uint32_t            mShownLevel;    //!< The level the viewport currently shows.
    bool                mRestoringView; //!< A viewport restore is in progress; do not persist.
    bool                mSyncingGrid;   //!< A programmatic grid-action resync is in progress; do not push a command.
    int                 mPanelWidth;    //!< The width the Properties dock is kept at.
    bool                mPanelSized;    //!< True once the Properties dock has taken that width.
    int                 mPanelPressWidth; //!< The Properties dock width when a mouse button went down on the page.
    bool                mPanelRestyle;  //!< The dock is out of the layout; its width is not the user's.
};

//////////////////////////////////////////////////////////////////////////
// SMDesign inline methods
//////////////////////////////////////////////////////////////////////////

inline SMScene& SMDesign::getScene() const
{
    return *mScene;
}

inline SMGraphicsView& SMDesign::getView() const
{
    return *mView;
}

inline SMSceneManager& SMDesign::getSceneManager() const
{
    return *mSceneManager;
}

inline StateMachineModel& SMDesign::getModel() const
{
    return mModel;
}

inline QWidget* SMDesign::getBreadcrumb() const
{
    return mBreadcrumb;
}

inline QAction* SMDesign::actionZoomIn() const
{
    return mActZoomIn;
}

inline QAction* SMDesign::actionZoomOut() const
{
    return mActZoomOut;
}

inline QAction* SMDesign::actionZoomReset() const
{
    return mActZoomReset;
}

inline QAction* SMDesign::actionZoomFit() const
{
    return mActZoomFit;
}

inline QAction* SMDesign::actionToggleGrid() const
{
    return mActToggleGrid;
}

inline QAction* SMDesign::actionGridDots() const
{
    return mActGridDots;
}

inline QAction* SMDesign::actionGridDotSize() const
{
    return mActGridDotSize;
}

inline QAction* SMDesign::actionToggleSnap() const
{
    return mActToggleSnap;
}

inline QAction* SMDesign::actionGridSize() const
{
    return mActGridSize;
}

inline QAction* SMDesign::actionSelectAll() const
{
    return mActSelectAll;
}

inline QAction* SMDesign::actionUndo() const
{
    return mActUndo;
}

inline QAction* SMDesign::actionRedo() const
{
    return mActRedo;
}

inline QAction* SMDesign::actionAddState() const
{
    return mActAddState;
}

inline QAction* SMDesign::actionAddFinalState() const
{
    return mActAddFinal;
}

inline QAction* SMDesign::actionAddHistoryState() const
{
    return mActAddHistory;
}

inline QAction* SMDesign::actionAddTransition() const
{
    return mActAddTransition;
}

inline QAction* SMDesign::actionAddNote() const
{
    return mActAddNote;
}

inline QAction* SMDesign::actionDelete() const
{
    return mActDelete;
}

inline QAction* SMDesign::actionRename() const
{
    return mActRename;
}

inline QAction* SMDesign::actionCut() const
{
    return mActCut;
}

inline QAction* SMDesign::actionCopy() const
{
    return mActCopy;
}

inline QAction* SMDesign::actionPaste() const
{
    return mActPaste;
}

inline QAction* SMDesign::actionDuplicate() const
{
    return mActDuplicate;
}

inline QAction* SMDesign::actionStateColor() const
{
    return mActStateColor;
}

inline QAction* SMDesign::actionEdgeColor() const
{
    return mActEdgeColor;
}

inline QAction* SMDesign::actionNoteColor() const
{
    return mActNoteColor;
}

inline QAction* SMDesign::actionSetColor() const
{
    return mActSetColor;
}

inline QAction* SMDesign::actionAlignLeft() const
{
    return mActAlignLeft;
}

inline QAction* SMDesign::actionAlignRight() const
{
    return mActAlignRight;
}

inline QAction* SMDesign::actionAlignTop() const
{
    return mActAlignTop;
}

inline QAction* SMDesign::actionAlignBottom() const
{
    return mActAlignBottom;
}

inline QAction* SMDesign::actionDistributeHorizontal() const
{
    return mActDistributeH;
}

inline QAction* SMDesign::actionDistributeVertical() const
{
    return mActDistributeV;
}

inline QAction* SMDesign::actionAddInternal() const
{
    return mActAddInternal;
}

inline QAction* SMDesign::actionSetStimulus() const
{
    return mActSetStimulus;
}

inline QAction* SMDesign::actionRaisePriority() const
{
    return mActRaisePriority;
}

inline QAction* SMDesign::actionLowerPriority() const
{
    return mActLowerPriority;
}

inline QAction* SMDesign::actionAddSubstate() const
{
    return mActAddSubstate;
}

inline QAction* SMDesign::actionEnterSubmachine() const
{
    return mActEnterSubmachine;
}

inline QAction* SMDesign::actionGoToParent() const
{
    return mActGoToParent;
}

inline QAction* SMDesign::actionAddSubmachine() const
{
    return mActAddSubmachine;
}

inline QAction* SMDesign::actionRemoveSubmachine() const
{
    return mActRemoveSubmachine;
}

inline QAction* SMDesign::actionCenterMachine() const
{
    return mActCenterMachine;
}

#endif  // LUSAN_VIEW_SM_SMDESIGN_HPP
