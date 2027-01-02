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
 *  \file        lusan/view/sm/StateMachine.cpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, State Machine MDI window.
 *
 ************************************************************************/

#include "lusan/view/sm/StateMachine.hpp"

#include "lusan/app/LusanApplication.hpp"
#include "lusan/data/sm/SMImportResolver.hpp"
#include "lusan/data/sm/StateMachineData.hpp"
#include "lusan/model/sm/SMIncludeModel.hpp"
#include "lusan/model/sm/SMSelectionModel.hpp"
#include "lusan/model/sm/SMStateCommands.hpp"
#include "lusan/model/sm/SMValidator.hpp"
#include "lusan/view/common/IEditCommit.hpp"
#include "lusan/view/common/MdiMainWindow.hpp"
#include "lusan/view/common/NavigationDock.hpp"
#include "lusan/view/sm/SMAttribute.hpp"
#include "lusan/view/common/AttributeListView.hpp"
#include "lusan/view/sm/SMConstant.hpp"
#include "lusan/view/common/ConstantListView.hpp"
#include "lusan/view/common/DataTypePage.hpp"
#include "lusan/view/common/DataTypeListView.hpp"
#include "lusan/view/sm/SMDesign.hpp"
#include "lusan/view/sm/SMEvent.hpp"
#include "lusan/view/sm/SMEventList.hpp"
#include "lusan/view/sm/SMInclude.hpp"
#include "lusan/view/sm/SMMethod.hpp"
#include "lusan/view/common/MethodListView.hpp"
#include "lusan/view/sm/SMOverview.hpp"

#include <QAction>
#include <QDir>
#include <QFileInfo>
#include <QLabel>
#include <QMessageBox>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

namespace
{
    constexpr int TabInitStartDelayMs{ 200 };
    constexpr int TabInitDelayMs{ 50 };
}

const QString& StateMachine::fileExtension()
{
    static const QString _extFSM{ "fsml" };
    return _extFSM;
}

StateMachine::StateMachine(MdiMainWindow* wndMain, const QString& filePath /*= QString()*/, const QString& sourcePath /*= QString()*/, QWidget* parent /*= nullptr*/)
    : MdiChild           (MdiChild::eMdiWindow::MdiStateMachine, wndMain, parent)
    , mModel             (this)
    , mPendingEdits      (mModel.getNotifier(), this)
    , mTabWidget         (this)
    , mOverview          (nullptr)
    , mPages             (pageCount(), nullptr)
    , mPendingInitTabs   ( )
    , mToolbarVisible    (true)
{
    if (filePath.isEmpty() == false)
    {
        mIsUntitled = false;
        if (loadDocument(filePath, sourcePath))
        {
            setCurrentFile(filePath);
        }
    }

    mTabWidget.setTabPosition(QTabWidget::South);
    mTabWidget.setTabShape(QTabWidget::Rounded);
    mTabWidget.setTabsClosable(false);
    mTabWidget.setMovable(false);
    for (int i = 0; i < pageCount(); ++i)
    {
        QWidget* holder = new QWidget(&mTabWidget);
        QVBoxLayout* holderLayout = new QVBoxLayout(holder);
        holderLayout->setContentsMargins(0, 0, 0, 0);
        mTabWidget.addTab(holder, tabTitle(i));
        if (i != static_cast<int>(PageOverview))
            mPendingInitTabs.append(i);
    }

    connect(&mTabWidget, &QTabWidget::currentChanged, this, [this](int index) {
        ensureTabInitialized(index);
        // The toolbar and the Properties/Outline panels are active only on the Design page. Hosted
        // in the Navigation Window they must bind and unbind as the user enters or leaves it.
        if (mMainWindow != nullptr)
        {
            mMainWindow->syncDesignWidgets();
        }

        emit signalEditActionsChanged();
    });

    ensureTabInitialized(static_cast<int>(PageOverview));
    QTimer::singleShot(TabInitStartDelayMs, this, &StateMachine::processQueuedTabInitialization);

    QVBoxLayout* layout = new QVBoxLayout(this);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(&mTabWidget);
    setLayout(layout);

    // The title mark follows two things: how far the history stands from the point the document was
    // last saved at, and whether the field the caret sits in still holds text of its own.
    connect(&mModel, &StateMachineModel::signalDirtyChanged, this, &StateMachine::refreshModified);
    connect(&mPendingEdits, &PendingEditWatcher::signalPendingEditChanged, this, &StateMachine::refreshModified);
    // A reload replaces what the pages show, so whatever a field holds afterwards came from the file.
    connect(&mModel.getNotifier(), &DocModelNotifier::documentReloaded, this, [this]() { mPendingEdits.acceptPendingEdit(); });
    connect(&mModel.getUndoStack(), &QUndoStack::canUndoChanged, this, &MdiChild::signalCanUndoChanged);
    connect(&mModel.getUndoStack(), &QUndoStack::canRedoChanged, this, &MdiChild::signalCanRedoChanged);
    connect(&mModel.getSelectionModel(), &SMSelectionModel::signalSelectionChanged, this, &MdiChild::signalEditActionsChanged);

    // Where-used navigation (from any registry page) reveals the referencing element: bring the
    // Design page forward and let the canvas navigate to and select it.
    connect(&mModel.getSelectionModel(), &SMSelectionModel::signalRevealRequested, this, [this](uint32_t elementId, bool isState) {
        ensureTabInitialized(static_cast<int>(PageDesign));
        if (SMDesign* design = designPageIfBuilt())
        {
            mTabWidget.setCurrentIndex(static_cast<int>(PageDesign));
            design->revealReference(elementId, isState);
        }
    });

    setAttribute(Qt::WA_DeleteOnClose);
}

void StateMachine::newFile()
{
    MdiChild::newFile();
    if (mModel.createNewDocument(mDocName) == false)
    {
        setModified(false);
    }
}

QString StateMachine::openError() const
{
    return mModel.getOpenError();
}

bool StateMachine::openSucceeded() const
{
    return mModel.openSucceeded();
}

QTabWidget* StateMachine::pageTabWidget()
{
    return &mTabWidget;
}

void StateMachine::undo()
{
    mModel.getUndoStack().undo();
}

void StateMachine::redo()
{
    mModel.getUndoStack().redo();
}

bool StateMachine::canUndo() const
{
    return mModel.getUndoStack().canUndo();
}

bool StateMachine::canRedo() const
{
    return mModel.getUndoStack().canRedo();
}

void StateMachine::cut()
{
    SMDesign* design = designPageIfBuilt();
    if ((design != nullptr) && isDesignPageCurrent())
    {
        design->cutSelection();
    }
}

void StateMachine::copy()
{
    SMDesign* design = designPageIfBuilt();
    if ((design != nullptr) && isDesignPageCurrent())
    {
        design->copySelection();
    }
}

void StateMachine::paste()
{
    SMDesign* design = designPageIfBuilt();
    if ((design != nullptr) && isDesignPageCurrent())
    {
        design->pasteClipboard();
    }
}

bool StateMachine::canCut() const
{
    const SMDesign* design = designPageIfBuilt();
    return (design != nullptr) && isDesignPageCurrent() && design->canCutSelection();
}

bool StateMachine::canCopy() const
{
    const SMDesign* design = designPageIfBuilt();
    return (design != nullptr) && isDesignPageCurrent() && design->canCopySelection();
}

bool StateMachine::canPaste() const
{
    const SMDesign* design = designPageIfBuilt();
    return (design != nullptr) && isDesignPageCurrent() && design->canPasteClipboard();
}

bool StateMachine::canFind() const
{
    return true;
}

void StateMachine::find()
{
    // Resolve the seed from the page in front before switching tabs: a selected entry makes Ctrl+F
    // search that entry's usages by id and kind. With no selection it is a plain Find.
    SMReferences::eTarget target = SMReferences::eTarget::State;
    uint32_t id = 0;
    QString name;
    const bool seeded = currentSearchSeed(target, id, name);

    ensureTabInitialized(static_cast<int>(PageDesign));
    SMDesign* design = designPageIfBuilt();
    if (design == nullptr)
        return;

    if (isDesignPageCurrent() == false)
    {
        mTabWidget.setCurrentIndex(static_cast<int>(PageDesign));
    }

    if (seeded)
        design->beginSearch(name, target, id);
    else
        design->beginSearch();
}

void StateMachine::findNext()
{
    if (SMDesign* design = designPageIfBuilt())
        design->advanceSearch(1);
}

void StateMachine::findPrevious()
{
    if (SMDesign* design = designPageIfBuilt())
        design->advanceSearch(-1);
}

bool StateMachine::populateDesignMenu(QMenu& menu)
{
    SMDesign* design = designPageIfBuilt();
    if (design == nullptr)
        return false;

    design->populateDesignMenu(menu);
    return true;
}

bool StateMachine::currentSearchSeed(SMReferences::eTarget& target, uint32_t& id, QString& name)
{
    const int index = mTabWidget.currentIndex();
    if (isTabInitialized(index) == false)
        return false;

    QWidget* page = mPages.at(index);
    switch (index)
    {
    case PageAttributes:
        return static_cast<SMAttribute*>(page)->currentReference(target, id, name);
    case PageEvents:
        return static_cast<SMEvent*>(page)->currentReference(target, id, name);
    case PageMethods:
        return static_cast<SMMethod*>(page)->currentReference(target, id, name);
    case PageConstants:
        return static_cast<SMConstant*>(page)->currentReference(target, id, name);
    case PageDesign:
    {
        const QList<uint32_t>& selection = mModel.getSelectionModel().getSelection();
        if (selection.size() != 1)
            return false;

        SMStateEntry* state = mModel.getData().findStateById(selection.first());
        if (state == nullptr)
            return false;

        target = SMReferences::eTarget::State;
        id   = state->getId();
        name = state->getName();
        return true;
    }
    default:
        return false;
    }
}

void StateMachine::findUsages()
{
    const int index = mTabWidget.currentIndex();
    if (isTabInitialized(index) == false)
        return;

    QWidget* page = mPages.at(index);
    switch (index)
    {
    case PageAttributes:
        static_cast<SMAttribute*>(page)->whereUsedForCurrent();
        break;
    case PageEvents:
        static_cast<SMEvent*>(page)->whereUsedForCurrent();
        break;
    case PageMethods:
        static_cast<SMMethod*>(page)->whereUsedForCurrent();
        break;
    case PageConstants:
        static_cast<SMConstant*>(page)->whereUsedForCurrent();
        break;
    case PageDesign:
        static_cast<SMDesign*>(page)->whereUsedForSelection();
        break;
    default:
        // Overview, Data Types, Includes have no referenceable registry entry of their own.
        break;
    }
}

void StateMachine::gotoDefinition()
{
    // Go to Declaration navigates from a canvas use to the page that declares it, so it means
    // something only while the Design page is in front.
    ensureTabInitialized(static_cast<int>(PageDesign));
    SMDesign* design = designPageIfBuilt();
    if (design == nullptr)
        return;

    if (isDesignPageCurrent() == false)
    {
        QMessageBox::information(this, tr("Go to Declaration"),
            tr("Go to Declaration works on a state or transition selected in the Design view."));
        return;
    }

    design->gotoDefinitionForSelection();
}

void StateMachine::navigateToDefinition(SMReferences::eTarget kind, uint32_t declId)
{
    int pageIndex = static_cast<int>(PageOverview);
    switch (kind)
    {
    case SMReferences::eTarget::Trigger:
    case SMReferences::eTarget::Action:
    case SMReferences::eTarget::Condition:  pageIndex = static_cast<int>(PageMethods);      break;
    case SMReferences::eTarget::Event:
    case SMReferences::eTarget::Timer:      pageIndex = static_cast<int>(PageEvents);        break;
    case SMReferences::eTarget::Attribute:  pageIndex = static_cast<int>(PageAttributes);    break;
    case SMReferences::eTarget::Constant:   pageIndex = static_cast<int>(PageConstants);     break;
    case SMReferences::eTarget::Import:     pageIndex = static_cast<int>(PageIncludes);      break;
    case SMReferences::eTarget::State:      return;     // states are revealed on the canvas, not here.
    }

    ensureTabInitialized(pageIndex);
    mTabWidget.setCurrentIndex(pageIndex);

    QWidget* page = mPages.at(pageIndex);
    switch (kind)
    {
    case SMReferences::eTarget::Trigger:
    case SMReferences::eTarget::Action:
    case SMReferences::eTarget::Condition:  static_cast<SMMethod*>(page)->revealElement(declId);     break;
    case SMReferences::eTarget::Event:      static_cast<SMEvent*>(page)->revealEvent(declId);        break;
    case SMReferences::eTarget::Timer:      static_cast<SMEvent*>(page)->revealTimer(declId);        break;
    case SMReferences::eTarget::Attribute:  static_cast<SMAttribute*>(page)->revealElement(declId);  break;
    case SMReferences::eTarget::Constant:   static_cast<SMConstant*>(page)->revealElement(declId);   break;
    case SMReferences::eTarget::Import:     static_cast<SMInclude*>(page)->revealElement(declId);    break;
    default:                                                                                         break;
    }
}

void StateMachine::onAddSubmachineRequested(uint32_t hostStateId)
{
    SMIncludeModel& includes = mModel.getIncludeModel();
    const QString picked = SMInclude::browseForMachine(includes, this);
    if (picked.isEmpty())
    {
        return;
    }

    // One registration per file, hosted by as many states as the user likes -- so a file that is
    // already in the list is linked, not registered again under a second alias.
    const QString location = includes.storableLocation(picked);
    const IncludeEntry* existing = includes.findInclude(location);
    if ((existing != nullptr) && (hostStateId == 0))
    {
        QMessageBox::information(this, tr("Already Imported")
                                , tr("'%1' is already registered as '%2'. Select a plain state to host it.")
                                  .arg(QFileInfo(picked).fileName(), existing->getAlias()));
        return;
    }

    // Registering and hosting are one gesture, so they are one undo entry. Without the link the
    // button would be a tab shortcut wearing a misleading name.
    mModel.getUndoStack().beginMacro(tr("Add submachine"));
    const IncludeEntry* entry = (existing != nullptr ? existing : includes.createInclude(location));
    if ((entry != nullptr) && (hostStateId != 0))
    {
        SMSetSubmachineCommand* link = new SMSetSubmachineCommand(mModel.getData(), mModel.getNotifier(), hostStateId
                                                                 , entry->getAlias()
                                                                 , tr("Host submachine %1").arg(entry->getAlias()));
        if (link->isEffective())
        {
            mModel.getUndoStack().push(link);
        }
        else
        {
            delete link;
        }
    }

    mModel.getUndoStack().endMacro();
}

void StateMachine::onOpenImport(uint32_t stateId, const QString& alias)
{
    const IncludeEntry* entry = mModel.getData().findImportByAlias(alias);
    if (entry == nullptr)
    {
        QMessageBox::warning(this, tr("Submachine")
                            , tr("This state names the machine '%1', which is not in the import list.").arg(alias));
        return;
    }

    const SMImportResolver::Resolution resolution = SMImportResolver::resolve(mModel.getData(), *entry);
    if (resolution.isResolved() == false)
    {
        QMessageBox::warning(this, tr("Submachine")
                            , tr("The machine '%1' cannot be opened:\n%2").arg(alias, entry->getLocation()));
        return;
    }

    const SMStateEntry* state = mModel.getData().findStateById(stateId);
    const QString host = mModel.getData().getOverview().getName();
    const QString origin = tr("%1 : %2").arg(host.isEmpty() ? userFriendlyCurrentFile() : host
                                            , state != nullptr ? state->getName() : alias);
    if (mMainWindow != nullptr)
    {
        mMainWindow->openStateMachineReadOnly(resolution.absolutePath, origin);
    }
}

IEDocumentModel* StateMachine::documentModel()
{
    return &mModel;
}

void StateMachine::navigateToIssue(uint32_t elementId, eDocElementKind kind, int rule)
{
    // A registry finding is answered by its own page. Sending it through the canvas first would
    // build the design view for nothing and flick the author past a page they never asked for.
    if (revealIssueOnPage(kind, elementId, rule))
    {
        return;
    }

    const int pageIndex = static_cast<int>(PageDesign);
    ensureTabInitialized(pageIndex);
    mTabWidget.setCurrentIndex(pageIndex);

    SMDesign* design = designPageIfBuilt();
    if (design != nullptr)
    {
        design->navigateToIssue(elementId, kind, rule);
    }
}

void StateMachine::setToolbarVisible(bool visible)
{
    mToolbarVisible = visible;
    if (isTabInitialized(static_cast<int>(PageDesign)))
    {
        SMDesign* design = qobject_cast<SMDesign*>(mPages.at(static_cast<int>(PageDesign)));
        if (design != nullptr)
        {
            design->setToolbarVisible(visible);
        }
    }
}

bool StateMachine::isToolbarVisible() const
{
    return mToolbarVisible;
}

SMDesign* StateMachine::designPageIfBuilt() const
{
    return isTabInitialized(static_cast<int>(PageDesign))
            ? qobject_cast<SMDesign*>(mPages.at(static_cast<int>(PageDesign)))
            : nullptr;
}

bool StateMachine::isDesignPageCurrent() const
{
    return (mTabWidget.currentIndex() == static_cast<int>(PageDesign));
}

void StateMachine::onDeclareRequested(SMDesign::eDeclareKind kind)
{
    int pageIndex = static_cast<int>(PageOverview);
    switch (kind)
    {
    case SMDesign::eDeclareKind::Trigger:
    case SMDesign::eDeclareKind::Action:
    case SMDesign::eDeclareKind::Condition:
        pageIndex = static_cast<int>(PageMethods);
        break;

    case SMDesign::eDeclareKind::Event:
    case SMDesign::eDeclareKind::Timer:
        pageIndex = static_cast<int>(PageEvents);
        break;

    case SMDesign::eDeclareKind::Attribute:
        pageIndex = static_cast<int>(PageAttributes);
        break;

    case SMDesign::eDeclareKind::Constant:
        pageIndex = static_cast<int>(PageConstants);
        break;

    case SMDesign::eDeclareKind::DataType:
        pageIndex = static_cast<int>(PageDataTypes);
        break;
    }

    ensureTabInitialized(pageIndex);
    mTabWidget.setCurrentIndex(pageIndex);

    QWidget* page = mPages.at(pageIndex);
    switch (kind)
    {
    case SMDesign::eDeclareKind::Trigger:
    {
        MethodListView* list = static_cast<SMMethod*>(page)->getList();
        if (list->typeAction(0) != nullptr) list->typeAction(0)->trigger();
        break;
    }
    case SMDesign::eDeclareKind::Action:
    {
        MethodListView* list = static_cast<SMMethod*>(page)->getList();
        if (list->typeAction(1) != nullptr) list->typeAction(1)->trigger();
        break;
    }
    case SMDesign::eDeclareKind::Condition:
    {
        MethodListView* list = static_cast<SMMethod*>(page)->getList();
        if (list->typeAction(2) != nullptr) list->typeAction(2)->trigger();
        break;
    }
    case SMDesign::eDeclareKind::Event:
    {
        SMEventList* list = static_cast<SMEvent*>(page)->getList();
        if (list->actionNewEvent() != nullptr) list->actionNewEvent()->trigger();
        break;
    }
    case SMDesign::eDeclareKind::Timer:
    {
        SMEventList* list = static_cast<SMEvent*>(page)->getList();
        if (list->actionNewTimer() != nullptr) list->actionNewTimer()->trigger();
        break;
    }
    case SMDesign::eDeclareKind::Attribute:
    {
        QToolButton* button = static_cast<SMAttribute*>(page)->getList()->ctrlButtonAdd();
        if (button != nullptr) button->click();
        break;
    }
    case SMDesign::eDeclareKind::Constant:
    {
        QToolButton* button = static_cast<SMConstant*>(page)->getList()->ctrlButtonAdd();
        if (button != nullptr) button->click();
        break;
    }
    case SMDesign::eDeclareKind::DataType:
    {
        QToolButton* button = static_cast<DataTypePage*>(page)->getList()->ctrlButtonAdd();
        if (button != nullptr) button->click();
        break;
    }
    }
}

void StateMachine::onNavigateToPage(eDocElementKind kind, uint32_t elementId, int rule)
{
    revealIssueOnPage(kind, elementId, rule);
}

bool StateMachine::revealIssueOnPage(eDocElementKind kind, uint32_t elementId, int rule)
{
    int pageIndex = static_cast<int>(PageDesign);
    switch (kind)
    {
    case eDocElementKind::Overview:     pageIndex = static_cast<int>(PageOverview);     break;
    case eDocElementKind::DataType:     pageIndex = static_cast<int>(PageDataTypes);    break;
    case eDocElementKind::Attribute:    pageIndex = static_cast<int>(PageAttributes);   break;
    case eDocElementKind::Event:
    case eDocElementKind::Timer:        pageIndex = static_cast<int>(PageEvents);        break;
    case eDocElementKind::Method:       pageIndex = static_cast<int>(PageMethods);       break;
    case eDocElementKind::Constant:     pageIndex = static_cast<int>(PageConstants);     break;
    case eDocElementKind::Import:
    case eDocElementKind::Include:      pageIndex = static_cast<int>(PageIncludes);      break;
    default:                            return false;   // canvas-owned; the Design page answers it.
    }

    ensureTabInitialized(pageIndex);
    mTabWidget.setCurrentIndex(pageIndex);

    // The element alone says which entry to fix; the check often also says which of its fields.
    const eIssueField field = SMValidator::fieldOfRule(rule);
    QWidget* page = mPages.at(pageIndex);
    switch (kind)
    {
    case eDocElementKind::Overview:     static_cast<SMOverview*>(page)->revealField(field);                  break;
    case eDocElementKind::DataType:     static_cast<DataTypePage*>(page)->revealElement(elementId, field);     break;
    case eDocElementKind::Attribute:    static_cast<SMAttribute*>(page)->revealElement(elementId, field);    break;
    case eDocElementKind::Event:        static_cast<SMEvent*>(page)->revealEvent(elementId, field);          break;
    case eDocElementKind::Timer:        static_cast<SMEvent*>(page)->revealTimer(elementId, field);          break;
    case eDocElementKind::Method:       static_cast<SMMethod*>(page)->revealElement(elementId, field);       break;
    case eDocElementKind::Constant:     static_cast<SMConstant*>(page)->revealElement(elementId, field);     break;
    case eDocElementKind::Import:
    case eDocElementKind::Include:      static_cast<SMInclude*>(page)->revealElement(elementId);             break;
    default:                                                                                                break;
    }

    return true;
}

QString StateMachine::newDocumentName()
{
    static uint32_t _seqNr{ 0 };
    mDocName = newDocument() + QString::number(++_seqNr);
    return mDocName + newDocumentExt();
}

const QString& StateMachine::newDocument() const
{
    static const QString _newFSMDoc{ "NewStateMachine" };
    return _newFSMDoc;
}

const QString& StateMachine::newDocumentExt() const
{
    static const QString _extFSM{ ".fsml" };
    return _extFSM;
}

const QString& StateMachine::fileSuffix() const
{
    static const QString _suffixFSM{ "fsml" };
    return _suffixFSM;
}

const QString& StateMachine::fileFilter() const
{
    static const QString _filterFSM{ "State Machine document (*.fsml)\nAll Files (*.*)" };
    return _filterFSM;
}

QString StateMachine::suggestedSaveName() const
{
    // A titled document already lives on disk -- keep its path as the default.
    if ((mIsUntitled == false) && (mCurFile.isEmpty() == false))
    {
        return mCurFile;
    }

    // On the first save of an untitled FSM, offer "<MachineName>.fsml" derived from
    // the Overview -> Details -> Name field instead of the auto-generated placeholder.
    const QString baseName{ mModel.getData().getOverview().getName().trimmed() };
    if (baseName.isEmpty())
    {
        // No name entered yet -- fall back to the auto-generated NewStateMachineN.fsml.
        return mCurFile;
    }

    QString dirPath{ LusanApplication::getWorkspaceSources() };
    if (dirPath.isEmpty())
    {
        dirPath = LusanApplication::getWorkspaceRoot();
    }

    // If the target directory already holds a FSM with this name, append a sequence
    // number: "TrafficLight.fsml" -> "TrafficLight1.fsml" -> "TrafficLight2.fsml" ...
    const QDir dir{ dirPath };
    const QString suffix{ fileSuffix() };
    QString fileName{ baseName + "." + suffix };
    for (uint32_t seq = 1; (dirPath.isEmpty() == false) && dir.exists(fileName); ++ seq)
    {
        fileName = baseName + QString::number(seq) + "." + suffix;
    }

    return dirPath.isEmpty() ? fileName : dir.filePath(fileName);
}

bool StateMachine::writeToFile(const QString& filePath)
{
    if (mModel.isReadOnly())
    {
        QMessageBox::information(this, tr("Read Only")
                                , tr("This is a read only view of an imported machine. Open the file as its own document to change it."));
        return false;
    }

    return mModel.saveToFile(filePath);
}

void StateMachine::commitPendingEdits(void)
{
    // A description box gives its text to the document on focus loss, and Ctrl+S leaves the caret
    // where it is. Collect from every page, so the file gets the text the author already wrote.
    const QList<QWidget*> widgets = findChildren<QWidget*>();
    for (QWidget* widget : widgets)
    {
        IEditCommit* editor = dynamic_cast<IEditCommit*>(widget);
        if (editor != nullptr)
        {
            editor->commitPendingEdits();
        }
    }

    // What the caret still sits in has just been handed over with the rest.
    mPendingEdits.acceptPendingEdit();
}

void StateMachine::refreshModified(void)
{
    setModified(mModel.isDirty() || mPendingEdits.hasPendingEdit());
}

void StateMachine::openReadOnly(const QString& origin)
{
    mModel.setReadOnly(true, origin);
    setWindowTitle(tr("%1 [read only]").arg(userFriendlyCurrentFile()));
}

void StateMachine::allowEdit()
{
    if (mModel.isReadOnly())
    {
        mModel.setReadOnly(false);
        setWindowTitle(userFriendlyCurrentFile());
        refreshModified();
    }
}

bool StateMachine::maybeSave()
{
    if (isModified() == false)
    {
        return true;
    }

    const QMessageBox::StandardButton ret
        = QMessageBox::warning(this, tr("MDI"),
                               tr("'%1' has been modified.\nDo you want to save your changes?")
                                   .arg(userFriendlyCurrentFile()),
                               QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    switch (ret)
    {
    case QMessageBox::Save:
        return save();
    case QMessageBox::Discard:
        mModel.removeAutosave();
        return true;
    case QMessageBox::Cancel:
        return false;
    default:
        return true;
    }
}

void StateMachine::onWindowClosing(bool isActive)
{
    Q_UNUSED(isActive);
    if (isModified() == false)
    {
        mModel.removeAutosave();
    }
}

bool StateMachine::loadDocument(const QString& documentPath, const QString& sourcePath /*= QString()*/)
{
    return mModel.loadFromFile(documentPath, sourcePath);
}

bool StateMachine::isValidTabIndex(int index)
{
    return (index >= 0) && (index < pageCount());
}

bool StateMachine::isTabInitialized(int index) const
{
    return isValidTabIndex(index) && (mPages.at(index) != nullptr);
}

QString StateMachine::tabTitle(int index) const
{
    switch (static_cast<eSMPages>(index))
    {
    case PageOverview:   return tr("Overview");
    case PageDataTypes:  return tr("Data Types");
    case PageAttributes: return tr("Attributes");
    case PageEvents:     return tr("Events");
    case PageMethods:    return tr("Methods");
    case PageConstants:  return tr("Constants");
    case PageIncludes:   return tr("Includes");
    case PageDesign:     return tr("Design");
    default:             return QString();
    }
}

void StateMachine::processQueuedTabInitialization()
{
    if (mPendingInitTabs.isEmpty())
        return;

    ensureTabInitialized(mPendingInitTabs.first());
    if (mPendingInitTabs.isEmpty() == false)
    {
        QTimer::singleShot(TabInitDelayMs, this, &StateMachine::processQueuedTabInitialization);
    }
}

void StateMachine::ensureTabInitialized(int index)
{
    if (isValidTabIndex(index) == false)
        return;

    mPendingInitTabs.removeAll(index);
    if (isTabInitialized(index))
        return;

    QWidget* page = nullptr;
    if (index == static_cast<int>(PageOverview))
    {
        mOverview = new SMOverview(mModel.getOverviewModel(), &mTabWidget);
        connect(mOverview, &SMOverview::signalPageLinkClicked, this, [this](int page) {
            mTabWidget.setCurrentIndex(page);
        });
        page = mOverview;
    }
    else if (index == static_cast<int>(PageDataTypes))
    {
        page = new DataTypePage(mModel.getDataTypeModel(), tr("State Machine Data Type Editor ..."), &mTabWidget);
    }
    else if (index == static_cast<int>(PageAttributes))
    {
        page = new SMAttribute(mModel.getAttributeModel(), mModel, &mTabWidget);
    }
    else if (index == static_cast<int>(PageEvents))
    {
        page = new SMEvent(mModel.getEventModel(), mModel.getTimerModel(), &mTabWidget);
    }
    else if (index == static_cast<int>(PageMethods))
    {
        page = new SMMethod(mModel.getMethodModel(), mModel, &mTabWidget);
    }
    else if (index == static_cast<int>(PageConstants))
    {
        page = new SMConstant(mModel.getConstantModel(), mModel, &mTabWidget);
    }
    else if (index == static_cast<int>(PageIncludes))
    {
        page = new SMInclude(mModel.getIncludeModel(), &mTabWidget);
    }
    else if (index == static_cast<int>(PageDesign))
    {
        SMDesign* design = new SMDesign(mModel, &mTabWidget);
        design->setToolbarVisible(mToolbarVisible);
        connect(design, &SMDesign::signalDeclareRequested, this, &StateMachine::onDeclareRequested);
        connect(design, &SMDesign::signalAddSubmachineRequested, this, &StateMachine::onAddSubmachineRequested);
        connect(design, &SMDesign::signalNavigateToPage, this, &StateMachine::onNavigateToPage);
        connect(design, &SMDesign::signalNavigateToDefinition, this, &StateMachine::navigateToDefinition);
        // The canvas View submenu moves the toolbar / Properties / Outline between the Design
        // page and the Navigation Window; the main window owns that global placement.
        connect(design, &SMDesign::signalPlaceDesignWidget, this, [this](int widget, int place) {
            if (mMainWindow != nullptr)
            {
                mMainWindow->setDesignWidgetPlacement(static_cast<MdiMainWindow::eDesignWidget>(widget)
                                                    , static_cast<MdiMainWindow::eDesignPlace>(place));
            }
        });
        // The findings list is a tab of the shared output window, so the page can only ask for it.
        connect(design, &SMDesign::signalShowValidation, this, [this](int step) {
            if (mMainWindow != nullptr)
            {
                mMainWindow->showValidationOutput(step);
            }
        });
        connect(design, &SMDesign::signalOpenImport, this, &StateMachine::onOpenImport);
        page = design;
    }
    else
    {
        // Placeholder until the owning task builds the page.
        page = new QLabel(tabTitle(index), &mTabWidget);
    }

    mPages[index] = page;
    attachPage(index, page);
}

void StateMachine::attachPage(int index, QWidget* page)
{
    QWidget* holder = mTabWidget.widget(index);
    if ((holder != nullptr) && (holder->layout() != nullptr) && (page != nullptr))
    {
        holder->layout()->addWidget(page);
    }
}
