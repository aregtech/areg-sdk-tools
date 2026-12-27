#ifndef LUSAN_DATA_SM_STATEMACHINEDATA_HPP
#define LUSAN_DATA_SM_STATEMACHINEDATA_HPP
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
 *  \file        lusan/data/sm/StateMachineData.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, FSML document root.
 *
 ************************************************************************/

/************************************************************************
 * Includes
 ************************************************************************/
#include "lusan/common/ElementBase.hpp"
#include "lusan/common/NELusanCommon.hpp"
#include "lusan/common/VersionNumber.hpp"

#include "lusan/data/sm/SMOverviewData.hpp"
#include "lusan/data/common/DataTypeDataSection.hpp"
#include "lusan/data/common/AttributeDataSection.hpp"
#include "lusan/data/sm/SMEventData.hpp"
#include "lusan/data/sm/SMTimerData.hpp"
#include "lusan/data/sm/SMMethodKind.hpp"
#include "lusan/data/common/ConstantDataSection.hpp"
#include "lusan/data/common/IncludeDataSection.hpp"
#include "lusan/data/sm/SMState.hpp"
#include "lusan/data/sm/SMLayoutData.hpp"
#include "lusan/model/common/DocUnknownScan.hpp"

#include <QList>
#include <QString>
#include <QVector>
#include <memory>

/**
 * \class   StateMachineData
 * \brief   The in-memory root of an `.fsml` document, the FSM sibling of
 *          ServiceInterfaceData. It owns one member per XML section, is the parent of the
 *          ElementBase chain and therefore owns the document-wide, monotonically
 *          increasing ID counter. It carries the editor-owned
 *          `FormatVersion` separately from the user's `Overview@Version`.
 **/
class StateMachineData  : protected QObject
                        , public    ElementBase
{
    Q_OBJECT

//////////////////////////////////////////////////////////////////////////
// Internal types and constants
//////////////////////////////////////////////////////////////////////////
public:
    //!< The name length every editor field caps at, one value for every document kind.
    static constexpr int MAX_IDENTIFIER_LENGTH { NELusanCommon::MAX_IDENTIFIER_LENGTH };

    /**
     * \enum    eStimulusType
     * \brief   The kind of a stimulus found in the shared stimulus name space.
     **/
    enum class eStimulusType
    {
          None      //!< No stimulus of that name exists.
        , Trigger   //!< A trigger method.
        , Event     //!< An internal event.
        , Timer     //!< A timer.
    };

    /**
     * \struct  StimulusRef
     * \brief   A resolved stimulus: its kind and the referenced element (or nullptr).
     **/
    struct StimulusRef
    {
        eStimulusType   type    { eStimulusType::None };
        DocumentElem*   element { nullptr };
    };

    static constexpr const char* const  XML_FORMAT_100      { "1.0.0" };
    static constexpr const char* const  XML_FORMAT_110      { "1.1.0" };
    static constexpr const char* const  XML_FORMAT_120      { "1.2.0" };
    static constexpr const char* const  XML_FORMAT_130      { "1.3.0" };
    static constexpr const char* const  XML_FORMAT_DEFAULT  { XML_FORMAT_130 };

    /**
     * \struct  IdRepair
     * \brief   One element ID that two elements claimed, and the ID the later one carries now.
     **/
    struct IdRepair
    {
        uint32_t duplicated;
        uint32_t assigned;
    };

private:
    static constexpr const uint32_t     MINIMUM_ID          { 50u };    //!< Reserved-low-ID floor (as in .siml).

//////////////////////////////////////////////////////////////////////////
// Constructors / Destructor
//////////////////////////////////////////////////////////////////////////
public:
    StateMachineData();
    virtual ~StateMachineData() = default;

    /**
     * \brief   Creates the skeleton for a new document:
     *          Overview with machine name, one root Start state and default layout entries.
     * \param   machineName  The machine name to set in Overview.
     * \return  A newly initialized document root.
     **/
    static std::unique_ptr<StateMachineData> createNewDocument(const QString& machineName);

//////////////////////////////////////////////////////////////////////////
// Attributes and operations
//////////////////////////////////////////////////////////////////////////
public:
    inline const QString& getFilePath() const;
    inline void setFilePath(const QString& filePath);

    inline const VersionNumber& getFormatVersion() const;
    inline void setFormatVersion(const VersionNumber& version);

    inline bool openSucceeded() const;

    /**
     * \brief   Returns the reason why the document was not opened. Empty if it was opened.
     **/
    inline const QString& getOpenError() const;
    inline void setOpenSucceeded(bool succeeded);

    /**
     * \brief   Every element of the opened document that the format does not define, in
     *          document order. Empty for a document written by this build.
     **/
    inline const QList<DocUnknownElement>& getUnknownElements() const;

    /**
     * \brief   Every attribute of the opened document that the format does not define, in
     *          document order. Empty for a document written by this build.
     **/
    inline const QList<DocUnknownAttribute>& getUnknownAttributes() const;

    /**
     * \brief   Every ID that was claimed twice in the opened document, with the ID the later
     *          claimant carries now. Empty when nothing had to be renumbered.
     **/
    inline const QList<IdRepair>& getRepairedIds() const;

    /**
     * \brief   Gives every element after the first claimant of an ID a free ID of its own, so
     *          one ID never stands for two elements.
     * \return  True when at least one element was renumbered.
     * \note    Call it once the whole document is read and before anything is shown.
     **/
    bool repairDuplicateIds();

    /**
     * \brief   Hands the method list's own IDs back out so they ascend with document order, and
     *          points every guard call at the method it was already calling. A guard binds a
     *          condition by ID, so the two happen together or not at all.
     * \return  True when at least one method was renumbered.
     * \note    Call it once the whole document is read and before anything is shown. It is a load
     *          step and never an edit: an open session holds IDs of its own.
     **/
    bool compactMethodIds();

    inline const SMOverviewData& getOverview() const;
    inline SMOverviewData& getOverview();

    inline const DataTypeDataSection& getDataTypes() const;
    inline DataTypeDataSection& getDataTypes();

    inline const AttributeDataSection& getAttributes() const;
    inline AttributeDataSection& getAttributes();

    inline const SMEventData& getEvents() const;
    inline SMEventData& getEvents();

    inline const SMTimerData& getTimers() const;
    inline SMTimerData& getTimers();

    inline const MethodDataSection& getMethods() const;
    inline MethodDataSection& getMethods();

    inline const ConstantDataSection& getConstants() const;
    inline ConstantDataSection& getConstants();

    inline const IncludeDataSection& getIncludes() const;
    inline IncludeDataSection& getIncludes();

    /**
     * \brief   The include entries that name another state machine, in document order.
     *          Computed on each call -- the entries live in the include list, so there is no
     *          container to hand back a reference to.
     **/
    QList<const IncludeEntry*> machineImports() const;

    /**
     * \brief   The machine import registered under \p alias, or nullptr. Aliases are matched
     *          by an explicit scan: the container is keyed by location, not by alias.
     **/
    const IncludeEntry* findImportByAlias(const QString& alias) const;

    inline const SMStateData& getStates() const;
    inline SMStateData& getStates();

    inline const SMLayoutData& getLayout() const;
    inline SMLayoutData& getLayout();

//////////////////////////////////////////////////////////////////////////
// XML persistence
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Reads the whole `.fsml` document from a file, replacing the model content.
     *          On any parse error the document is marked not-opened (openSucceeded() ==
     *          false) so the window can refuse it and never overwrite the original.
     * \param   filePath    The path of the `.fsml` document to read.
     * \return  True if the document parsed without error, false otherwise.
     **/
    bool readFromFile(const QString& filePath);

    /**
     * \brief   Writes the whole `.fsml` document to a file (deterministic, UTF-8,
     *          4-space indentation). When \p filePath is empty the last read/written path
     *          is used.
     * \param   filePath    The destination path, or empty to reuse the document's path.
     * \return  True on success, false otherwise.
     **/
    bool writeToFile(const QString& filePath = QString());

    /**
     * \brief   Writes autosave content without changing the document's current file path.
     * \param   autosavePath The autosave destination path.
     * \return  True on success, false otherwise.
     **/
    bool writeToAutosaveFile(const QString& autosavePath) const;

    /**
     * \brief   Returns the autosave sibling path for a document path.
     **/
    static QString autosavePathForDocument(const QString& documentPath);

    /**
     * \brief   True if a recoverable autosave exists for \p documentPath.
     *          Recovery is offered when autosave exists and is newer than the document.
     **/
    static bool hasRecoverableAutosave(const QString& documentPath, QString* autosavePath = nullptr);

    /**
     * \brief   Removes the autosave sibling file if it exists.
     * \return  True if no autosave exists or it was removed.
     **/
    static bool removeAutosave(const QString& documentPath);

    /**
     * \brief   Reads the `StateMachine` root element and every section from the stream.
     * \return  True if the root element was recognized, false otherwise.
     **/
    bool readFromXml(QXmlStreamReader& xml);

    /**
     * \brief   Writes the `StateMachine` root element and every non-empty section in the fixed order.
     **/
    void writeToXml(QXmlStreamWriter& xml) const;

//////////////////////////////////////////////////////////////////////////
// Cross-registry lookups
//////////////////////////////////////////////////////////////////////////
public:
    /**
     * \brief   Resolves a name in the shared stimulus name space -- trigger methods,
     *          events and timers. One function so the "one name space" rule
     *          has a single implementation used by validation, pickers and rename.
     * \param   name    The stimulus name to resolve.
     * \return  The stimulus kind and the referenced element.
     **/
    StimulusRef findStimulus(const QString& name) const;

    /**
     * \brief   True if the name is used by any stimulus (trigger/event/timer).
     **/
    bool isStimulusName(const QString& name) const;

    /**
     * \brief   Finds a state by name anywhere in the document (state names are document-unique).
     **/
    SMStateEntry* findState(const QString& name) const;

    /**
     * \brief   Finds a state by element ID anywhere in the document.
     **/
    SMStateEntry* findStateById(uint32_t id) const;

    /**
     * \brief   Finds the state that owns the transition with the given ID (a transition is
     *          nested inside its source state), anywhere in the document; nullptr if none.
     **/
    SMStateEntry* findTransitionOwner(uint32_t transitionId) const;

    /**
     * \brief   Finds a transition by element ID anywhere in the document; nullptr if none.
     **/
    SMTransitionEntry* findTransitionById(uint32_t transitionId) const;

    /**
     * \brief   Resolves a guard address to the guard itself: a transition's `<Guard>`. THE one
     *          resolver, so the editing surface, the undo commands and the validators can never
     *          disagree about which value an address names. Returns nullptr when the ref
     *          addresses nothing or its owning element no longer exists.
     **/
    SMGuard* findGuard(const SMGuardRef& ref) const;

    /**
     * \brief   Returns the StateList of a machine level: the root list when \p levelId is
     *          the Overview ID, otherwise the nested list of the composite state with that
     *          ID; nullptr when the ID names no level.
     **/
    SMStateData* findLevel(uint32_t levelId);
    const SMStateData* findLevel(uint32_t levelId) const;

    /**
     * \brief   Returns the level owner IDs from the root level down to the given level,
     *          both inclusive; the root level is the Overview ID, every deeper entry is
     *          a composite state ID. Empty when the ID names no level.
     **/
    QList<uint32_t> getLevelPath(uint32_t levelId) const;

    /**
     * \brief   True if the name is a valid element identifier: a letter or underscore
     *          followed by letters, digits, or underscores, with length capped at 0xFF.
     **/
    static bool isValidIdentifier(const QString& name);

    /**
     * \brief   The regular-expression pattern (anchored) of a valid element identifier.
     *          Shared with the in-place editors so their input validators reject spaces and
     *          other non-identifier characters as the user types, matching isValidIdentifier().
     **/
    static const QString& identifierPattern();

    /**
     * \brief   The total number of states across every machine level.
     **/
    int getStateCount() const;

//////////////////////////////////////////////////////////////////////////
// hidden methods
//////////////////////////////////////////////////////////////////////////
private:
    bool writeToPathAtomic(const QString& path, bool updateFilePath);
    
    bool writeToPathAtomicConst(const QString& path) const;
    
    bool migrateFromVersion(const VersionNumber& sourceVersion);

    bool migrateTo100(const VersionNumber& sourceVersion);

    bool migrateTo110(const VersionNumber& sourceVersion);

    /**
     * \brief   True when any state anywhere in the machine is a Kind="History" pseudo-state.
     **/
    bool usesHistoryPseudoState() const;

    /**
     * \brief   True when an attribute, an event or a trigger keeps its values out of the logs.
     **/
    bool hasHiddenLogValue() const;

    /**
     * \brief   Returns the lowest format version that carries the content of the document:
     *          1.3.0 with a value kept out of the logs, 1.2.0 with a History pseudo-state,
     *          1.1.0 otherwise. Recomputed on every save.
     **/
    const char* neededFormatVersion() const;

    //!< Reads a pre-1.1.0 `<ImportList>` and folds each `MachineImport` into the include list.
    void readLegacyImportList(QXmlStreamReader& xml);

    void clearUnknownContent();

//////////////////////////////////////////////////////////////////////////
// Member variables
//////////////////////////////////////////////////////////////////////////
private:

    QString         mFilePath;      //!< The document file path.
    VersionNumber   mFormatVersion; //!< The editor-owned file format version.
    SMOverviewData  mOverview;      //!< The Overview section.
    DataTypeDataSection  mDataTypes;     //!< The DataTypeList section.
    AttributeDataSection mAttributes;    //!< The AttributeList section.
    SMEventData     mEvents;        //!< The EventList section.
    SMTimerData     mTimers;        //!< The TimerList section.
    MethodDataSection    mMethods;       //!< The MethodList section.
    ConstantDataSection  mConstants;     //!< The ConstantList section.
    IncludeDataSection mIncludes;   //!< The IncludeList section, machine imports included.
    SMStateData     mStates;        //!< The root StateList (level 0).
    SMLayoutData    mLayout;        //!< The Layout section.
    QList<DocUnknownAttribute> mUnknownAttributes;    //!< Every root attribute the format does not define.
    QList<DocUnknownElement>  mUnknownElements;       //!< Every element the format does not define, with its line and text.
    QList<IdRepair>           mRepairedIds;           //!< Every ID renumbered while the document was read.
    bool            mOpenSuccess;   //!< Whether the document opened successfully.
    QString         mOpenError;     //!< The reason why the document was not opened.
};

//////////////////////////////////////////////////////////////////////////
// StateMachineData inline methods
//////////////////////////////////////////////////////////////////////////

inline const QString& StateMachineData::getFilePath() const
{
    return mFilePath;
}

inline void StateMachineData::setFilePath(const QString& filePath)
{
    mFilePath = filePath;
}

inline const VersionNumber& StateMachineData::getFormatVersion() const
{
    return mFormatVersion;
}

inline void StateMachineData::setFormatVersion(const VersionNumber& version)
{
    mFormatVersion = version;
}

inline const QString& StateMachineData::getOpenError() const
{
    return mOpenError;
}

inline bool StateMachineData::openSucceeded() const
{
    return mOpenSuccess;
}

inline void StateMachineData::setOpenSucceeded(bool succeeded)
{
    mOpenSuccess = succeeded;
}

inline const QList<DocUnknownElement>& StateMachineData::getUnknownElements() const
{
    return mUnknownElements;
}

inline const QList<DocUnknownAttribute>& StateMachineData::getUnknownAttributes() const
{
    return mUnknownAttributes;
}

inline const QList<StateMachineData::IdRepair>& StateMachineData::getRepairedIds() const
{
    return mRepairedIds;
}

inline const SMOverviewData& StateMachineData::getOverview() const
{
    return mOverview;
}

inline SMOverviewData& StateMachineData::getOverview()
{
    return mOverview;
}

inline const DataTypeDataSection& StateMachineData::getDataTypes() const
{
    return mDataTypes;
}

inline DataTypeDataSection& StateMachineData::getDataTypes()
{
    return mDataTypes;
}

inline const AttributeDataSection& StateMachineData::getAttributes() const
{
    return mAttributes;
}

inline AttributeDataSection& StateMachineData::getAttributes()
{
    return mAttributes;
}

inline const SMEventData& StateMachineData::getEvents() const
{
    return mEvents;
}

inline SMEventData& StateMachineData::getEvents()
{
    return mEvents;
}

inline const SMTimerData& StateMachineData::getTimers() const
{
    return mTimers;
}

inline SMTimerData& StateMachineData::getTimers()
{
    return mTimers;
}

inline const MethodDataSection& StateMachineData::getMethods() const
{
    return mMethods;
}

inline MethodDataSection& StateMachineData::getMethods()
{
    return mMethods;
}

inline const ConstantDataSection& StateMachineData::getConstants() const
{
    return mConstants;
}

inline ConstantDataSection& StateMachineData::getConstants()
{
    return mConstants;
}

inline const IncludeDataSection& StateMachineData::getIncludes() const
{
    return mIncludes;
}

inline IncludeDataSection& StateMachineData::getIncludes()
{
    return mIncludes;
}

inline const SMStateData& StateMachineData::getStates() const
{
    return mStates;
}

inline SMStateData& StateMachineData::getStates()
{
    return mStates;
}

inline const SMLayoutData& StateMachineData::getLayout() const
{
    return mLayout;
}

inline SMLayoutData& StateMachineData::getLayout()
{
    return mLayout;
}

#endif  // LUSAN_DATA_SM_STATEMACHINEDATA_HPP
