#ifndef LUSAN_MODEL_COMMON_DOCRULES_HPP
#define LUSAN_MODEL_COMMON_DOCRULES_HPP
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
 *  \file        lusan/model/common/DocRules.hpp
 *  \ingroup     Lusan - GUI Tool for Areg SDK
 *  \author      Artak Avetyan
 *  \brief       Lusan application, the rule numbers every document kind reports under.
 *
 ************************************************************************/

//////////////////////////////////////////////////////////////////////////
// Generated from sources/lusan/res/schema/rules.xml by tools/intern/rules/rules.py.
// Do not edit by hand. A rule changes in the code generator first, and the
// registry here is a copy of the one areg-sdk publishes.
//////////////////////////////////////////////////////////////////////////

/**
 * \brief   The rule numbers, for every document kind at once.
 *
 *          A rule number is what an author reads and what the code generator files the same
 *          fault under, so one fault carries one number wherever it is found: in a state
 *          machine, in a service interface and in a data type document alike. They live here
 *          rather than in the three engines so that a number cannot mean one thing in one
 *          engine and something else in another.
 *
 *          The number below is the rule identity. The id a finding carries adds the band of
 *          its severity: an error keeps the bare number, a warning adds
 *          \a DocRuleChecks::WARNING_RULE_BASE, and information adds the information base.
 *          `4`, `104` and `204` are therefore three unrelated rules, not one rule at three
 *          severities, and a number reserved for one band is not free in another.
 **/
namespace DocRules
{
__BODY__
//////////////////////////////////////////////////////////////////////////
// The registry, and the check that keeps it honest
//////////////////////////////////////////////////////////////////////////

    /**
     * \enum    eBand
     * \brief   The severity bands a rule may be reported in. A rule number identifies one fault
     *          within one band, so the same number in two bands is two unrelated rules.
     **/
    enum eBand : unsigned int
    {
          BandError         = 1u << 0   //!< Reported as an error, under the bare number.
        , BandWarning       = 1u << 1   //!< Reported as a warning, under the number plus 100.
        , BandInformation   = 1u << 2   //!< Reported as information, under the number plus 200.
    };

    /**
     * \enum    eDocument
     * \brief   The document kinds a rule applies to. A rule may apply to more than one.
     **/
    enum eDocument : unsigned int
    {
          DocDataType       = 1u << 0   //!< Applies to a data type document.
        , DocInterface      = 1u << 1   //!< Applies to a service interface document.
        , DocStateMachine   = 1u << 2   //!< Applies to a state machine document.
    };

    /**
     * \struct  Rule
     * \brief   One rule: its number, the bands it is reported in, the documents it applies to,
     *          and the two texts a reader is shown: what is wrong, and what to change.
     **/
    struct Rule
    {
        int             number;     //!< The rule number, without any band applied.
        unsigned int    bands;      //!< The bands it is reported in, as a set of \ref eBand flags.
        unsigned int    documents;  //!< The documents it applies to, as a set of \ref eDocument flags.
        const char *    summary;    //!< What is wrong with the document.
        const char *    fix;        //!< What the author has to change.
    };

    /**
     * \brief   Every rule the three validators emit, with the bands each is reported in.
     *
     *          The numbers come from the constants above rather than being written again, so a
     *          row cannot drift from the rule it describes. The bands are read from the severity
     *          each rule is emitted at.
     **/
    constexpr Rule REGISTRY[]
    {
__TABLE__
    };

    /**
     * \brief   True when no two rules report the same number at the same severity.
     *
     *          Two rules may share a number in different bands, which is what makes `1` a
     *          missing Start state and `101` a state nothing reaches. Sharing a number within
     *          one band means one reported id stands for two faults, which no reader can tell
     *          apart.
     **/
    constexpr bool registryIsUnique()
    {
        constexpr int count = static_cast<int>(sizeof(REGISTRY) / sizeof(REGISTRY[0]));
        for (int i = 0; i < count; ++i)
        {
            for (int j = i + 1; j < count; ++j)
            {
                if ((REGISTRY[i].number == REGISTRY[j].number)
                    && ((REGISTRY[i].bands & REGISTRY[j].bands) != 0u))
                {
                    return false;
                }
            }
        }

        return true;
    }

    static_assert(registryIsUnique()
                , "Two rules report the same number at the same severity. One reported id would "
                  "stand for two different faults. Give one of them a number of its own, and give "
                  "the same number to the code generator.");

    /**
     * \brief   The wording of the rule carrying \p number in \p band.
     * \param   number  The rule number, without any band applied.
     * \param   band    The band the finding is reported in.
     * \return  The wording, or an empty string when no rule carries that pair. Never nullptr.
     **/
    inline const char * summaryOf(int number, eBand band)
    {
        for (const Rule & rule : REGISTRY)
        {
            if ((rule.number == number) && ((rule.bands & static_cast<unsigned int>(band)) != 0u))
            {
                return rule.summary;
            }
        }

        return "";
    }

    /**
     * \brief   The corrective action of the rule carrying \p number in \p band.
     * \param   number  The rule number, without any band applied.
     * \param   band    The band the finding is reported in.
     * \return  What to change, or an empty string when no rule carries that pair. Never nullptr.
     **/
    inline const char * fixOf(int number, eBand band)
    {
        for (const Rule & rule : REGISTRY)
        {
            if ((rule.number == number) && ((rule.bands & static_cast<unsigned int>(band)) != 0u))
            {
                return rule.fix;
            }
        }

        return "";
    }

    /**
     * \brief   True when the rule carrying \p number in \p band applies to \p document.
     * \param   number      The rule number, without any band applied.
     * \param   band        The band the finding is reported in.
     * \param   document    The document kind to test.
     * \return  True when the rule is declared for that document kind.
     **/
    inline bool appliesTo(int number, eBand band, eDocument document)
    {
        for (const Rule & rule : REGISTRY)
        {
            if ((rule.number == number) && ((rule.bands & static_cast<unsigned int>(band)) != 0u))
            {
                return (rule.documents & static_cast<unsigned int>(document)) != 0u;
            }
        }

        return false;
    }

//////////////////////////////////////////////////////////////////////////
// Elements a format has retired
//////////////////////////////////////////////////////////////////////////

    /**
     * \struct  Retired
     * \brief   One element a format used to define in a place it no longer defines it, and what
     *          the author writes instead.
     **/
    struct Retired
    {
        const char* tag;        //!< The element as the older document spells it.
        const char* parent;     //!< The element it used to sit in, empty when it stood anywhere.
        const char* documents;  //!< The document extensions it was retired from, space separated.
        const char* fix;        //!< What to do instead, in words the author can act on.
    };

    /**
     * \brief   Every retired element, so one mistake reads as one finding.
     *
     *          Without this an older document produces two findings that do not look related:
     *          an element nobody recognises, and then whatever that element used to supply
     *          reported as missing. Matched here, the reader gets one finding that names the fix.
     **/
    constexpr Retired RETIRED[]
    {
__RETIRED__
    };
}

#endif  // LUSAN_MODEL_COMMON_DOCRULES_HPP
