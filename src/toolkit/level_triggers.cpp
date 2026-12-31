/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers.cpp
 * Purpose: The triggers of a level, see level_triggers.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/level_triggers.hpp"

#include "formats/audio.hpp"
#include "formats/text.hpp"
#include "toolkit/trigger_rules.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>
#include <variant>

namespace amber::toolkit
{

namespace
{

struct SActionMeaning
{
    std::int32_t iType;
    std::string_view strMeaning;
};

// From the table in docs/formats/triggers.md.
constexpr std::array<SActionMeaning, 24> ACTION_MEANINGS = {{
    {0, "play a sound"},
    {1, "play ambient sounds"},
    {2, "play music"},
    {5, "set the fog"},
    {6, "set the ambient light"},
    {7, "set terrain detail distances"},
    {9, "control where a creature stays"},
    {10, "push or release an object"},
    {11, "exchange the player's hand"},
    {13, "set up the clouds"},
    {16, "change the level"},
    {17, "damage an object"},
    {18, "move an object to another one"},
    {20, "switch the guidance of an object"},
    {21, "set or run an animation"},
    {22, "show or hide an object"},
    {23, "play a sound at an object"},
    {24, "not known"},
    {25, "wait"},
    {27, "set a trigger or variable"},
    {28, "show a hint"},
    {29, "set the reverb"},
    {31, "not known"},
    {34, "show a text"},
}};

// Properties whose text is the name of one placement.
constexpr std::array<std::string_view, 12> NAME_PROPERTIES = {
    "Target",         "ObjectName",     "TriggerName",     "Element1",
    "Element2",       "Emitter",        "MasterObject",    "TeleportDestObjectName",
    "StayNearTarget", "StayAwayTarget", "TriggerActivate", "SequenceFalseTriggerName"};

// Properties that are groups of texts, each the name of one placement.
constexpr std::array<std::string_view, 3> NAME_LIST_PROPERTIES = {"SequenceListenNames", "SequenceOrderNames",
                                                                  "SequenceEvalNowNames"};

// The first property names a sound material instead of a placement if the
// second one, in the same group, is true.
constexpr std::array<std::pair<std::string_view, std::string_view>, 2> SOUND_MATERIAL_FLAGS = {
    {{"Element1", "SoundMaterial1"}, {"Element2", "SoundMaterial2"}}};

constexpr std::string_view LOCATION_TRIGGER = "CLocationTrigger";

constexpr std::string_view FIRE_EXPRESSION = "FireExpression";

constexpr std::string_view SAMPLE = "Sample";
// The numbers of actions, see ACTION_MEANINGS.
constexpr std::int32_t ACTION_WAIT = 25;
constexpr std::int32_t ACTION_HINT = 28;
constexpr std::int32_t ACTION_REVERB = 29;
constexpr std::int32_t ACTION_TEXT = 34;
// The ProcessStyle of a trigger whose actions take turns, one each time it fires.
constexpr std::int32_t STYLE_IN_TURN = 1;
// The ProcessStyle of a sequence of sounds; the others have 6, by chance.
constexpr std::int32_t STYLE_IN_ORDER = 5;
constexpr std::array<std::pair<std::int32_t, SSoundAction::EKind>, 4> SOUND_ACTIONS = {
    {{0, SSoundAction::EKind::SPEECH},
     {1, SSoundAction::EKind::AMBIENT},
     {2, SSoundAction::EKind::MUSIC},
     {23, SSoundAction::EKind::AT_OBJECT}}};

// A00 to A15: the sounds of a sequence of ambient sounds.
constexpr int SEQUENCE_SOUNDS = 16;
constexpr int DECIMAL = 10;

// Leaves flValue as it is if the group has no such property.
void ReadFloatInto(const formats::SValueTable& table, std::uint32_t uGroup, std::string_view strName, float& flValue)
{
    const float* pValue = formats::FindMemberAs<float>(table, uGroup, strName);
    if (pValue != nullptr && std::isfinite(*pValue))
    {
        flValue = *pValue;
    }
}

// The files hold the groups in any order; their names number them.
std::vector<STriggerAction> SortActions(const SLevelTrigger& trigger)
{
    std::vector<STriggerAction> vecActions = trigger.vecActions;
    std::ranges::stable_sort(vecActions, {}, &STriggerAction::strGroup);
    return vecActions;
}

// So long the action holds up those after it. Sounds do not.
float GetActionSeconds(const formats::SValueTable& table, const STriggerAction& action)
{
    switch (action.iType)
    {
        case ACTION_WAIT:
            return ReadSeconds(table, action.uGroup, "Delay");
        case ACTION_TEXT:
            return TEXT_SECONDS;
        default:
            return 0.0F;
    }
}

bool IsActionGroup(const formats::SValueTable& table, const formats::SValue& value)
{
    const std::string& strName = table.vecStrings[value.uName].strText;
    return strName.size() > 6 && strName.starts_with("Action") &&
           std::holds_alternative<formats::ValueGroup>(value.content);
}

void AddActions(const formats::SValueTable& table, std::uint32_t uGroup, const std::string& strGroup,
                std::vector<STriggerAction>& vecActions)
{
    if (const auto* pType = formats::FindMemberAs<std::int32_t>(table, uGroup, "ActionType"))
    {
        vecActions.push_back({*pType, uGroup, strGroup});
    }
    const auto* pGroup = std::get_if<formats::ValueGroup>(&table.vecValues[uGroup].content);
    if (pGroup == nullptr)
    {
        return;
    }
    for (const std::uint32_t uMember : *pGroup)
    {
        const formats::SValue& value = table.vecValues[uMember];
        if (IsActionGroup(table, value))
        {
            AddActions(table, uMember, table.vecStrings[value.uName].strText, vecActions);
        }
    }
}

// Placement positions by their names in lower case.
using NameIndex = std::unordered_map<std::string, std::size_t>;

class CReferenceReader
{
public:
    CReferenceReader(const formats::SValueTable& table, const NameIndex& names, SLevelTrigger& trigger)
        : m_table(table), m_names(names), m_trigger(trigger)
    {
    }

    // Reads the names in the group and in its Action groups.
    void Read(std::uint32_t uGroup, const std::string& strAction)
    {
        const auto* pGroup = std::get_if<formats::ValueGroup>(&m_table.vecValues[uGroup].content);
        if (pGroup == nullptr)
        {
            return;
        }
        for (const std::uint32_t uMember : *pGroup)
        {
            const formats::SValue& value = m_table.vecValues[uMember];
            const std::string& strProperty = m_table.vecStrings[value.uName].strText;
            if (IsActionGroup(m_table, value))
            {
                Read(uMember, strProperty);
            }
            else if (const auto* pText = std::get_if<std::string>(&value.content))
            {
                ReadText(uGroup, strProperty, strAction, *pText);
            }
            else if (std::ranges::find(NAME_LIST_PROPERTIES, strProperty) != NAME_LIST_PROPERTIES.end())
            {
                ReadList(uGroup, strProperty, strAction, std::get_if<formats::ValueGroup>(&value.content));
            }
        }
    }

private:
    void ReadText(std::uint32_t uGroup, const std::string& strProperty, const std::string& strAction,
                  const std::string& strText)
    {
        if (strProperty == FIRE_EXPRESSION)
        {
            ReadExpression(uGroup, strAction, strText);
        }
        else if (std::ranges::find(NAME_PROPERTIES, strProperty) != NAME_PROPERTIES.end())
        {
            if (NamesSoundMaterial(uGroup, strProperty))
            {
                m_trigger.vecReferences.push_back({.strProperty = strProperty,
                                                   .strAction = strAction,
                                                   .strName = strText,
                                                   .placement = std::nullopt,
                                                   .bSoundMaterial = true,
                                                   .uGroup = uGroup});
                return;
            }
            Add(uGroup, strProperty, strAction, strText);
        }
        else if (IsSoundProperty(strProperty) && !strText.empty())
        {
            m_trigger.vecSounds.push_back({strProperty, strAction, strText, formats::SoundNameId(strText), uGroup});
        }
    }

    bool NamesSoundMaterial(std::uint32_t uGroup, const std::string& strProperty) const
    {
        const auto it =
            std::ranges::find(SOUND_MATERIAL_FLAGS, strProperty, [](const auto& flag) { return flag.first; });
        if (it == SOUND_MATERIAL_FLAGS.end())
        {
            return false;
        }
        const bool* pFlag = formats::FindMemberAs<bool>(m_table, uGroup, it->second);
        return pFlag != nullptr && *pFlag;
    }

    void ReadList(std::uint32_t uGroup, const std::string& strProperty, const std::string& strAction,
                  const formats::ValueGroup* pGroup)
    {
        if (pGroup == nullptr)
        {
            return;
        }
        for (const std::uint32_t uMember : *pGroup)
        {
            if (const auto* pText = std::get_if<std::string>(&m_table.vecValues[uMember].content))
            {
                Add(uGroup, strProperty, strAction, *pText);
            }
        }
    }

    // Terms such as "!@Name", joined by & or |.
    void ReadExpression(std::uint32_t uGroup, const std::string& strAction, const std::string& strText)
    {
        SExpressionTerm term;
        std::string strName;
        const auto Finish = [&]
        {
            // Spaces before an operator end up in the name.
            while (!strName.empty() && strName.back() == ' ')
            {
                strName.pop_back();
            }
            if (!strName.empty())
            {
                term.strName = std::move(strName);
                term.placement = Find(term.strName);
                Add(uGroup, std::string(FIRE_EXPRESSION), strAction, term.strName);
                m_trigger.vecExpression.push_back(std::move(term));
            }
            term = {};
            strName.clear();
        };
        for (const char cChar : strText)
        {
            if (cChar == '&' || cChar == '|')
            {
                Finish();
                term.cOperator = cChar;
            }
            else if (cChar == '!' && strName.empty())
            {
                term.bNot = true;
            }
            else if (cChar == '@' && strName.empty())
            {
                term.bNow = true;
            }
            else if (cChar != ' ' || !strName.empty())
            {
                strName += cChar;
            }
        }
        Finish();
    }

    void Add(std::uint32_t uGroup, const std::string& strProperty, const std::string& strAction,
             const std::string& strName)
    {
        STriggerReference reference;
        reference.uGroup = uGroup;
        reference.strProperty = strProperty;
        reference.strAction = strAction;
        reference.strName = strName;
        reference.placement = Find(strName);
        reference.bPlayer = !reference.placement && formats::EqualsIgnoringCase(strName, PLAYER_REFERENCE);
        m_trigger.vecReferences.push_back(std::move(reference));
    }

    std::optional<std::size_t> Find(const std::string& strName) const
    {
        const auto it = m_names.find(formats::ToLower(strName));
        if (it != m_names.end())
        {
            return it->second;
        }
        return std::nullopt;
    }

    const formats::SValueTable& m_table;
    const NameIndex& m_names;
    SLevelTrigger& m_trigger;
};

} // namespace

bool IsTriggerClass(std::string_view strClass)
{
    return strClass.find("Trigger") != std::string_view::npos;
}

bool IsSoundProperty(std::string_view strProperty)
{
    if (strProperty == SAMPLE)
    {
        return true;
    }
    if (strProperty.size() != 3 || strProperty[0] != 'A' || strProperty[1] < '0' || strProperty[1] > '9' ||
        strProperty[2] < '0' || strProperty[2] > '9')
    {
        return false;
    }
    return (strProperty[1] - '0') * DECIMAL + (strProperty[2] - '0') < SEQUENCE_SOUNDS;
}

std::vector<STriggerAction> FindTriggerActions(const formats::SValueTable& table, std::uint32_t uSet)
{
    std::vector<STriggerAction> vecActions;
    if (uSet < table.vecValues.size())
    {
        AddActions(table, uSet, {}, vecActions);
    }
    return vecActions;
}

std::optional<ETriggerVolume> ReadTriggerVolume(const formats::SValueTable& table, std::uint32_t uSet,
                                                std::string_view strClass)
{
    if (strClass != LOCATION_TRIGGER)
    {
        return std::nullopt;
    }
    const auto* pBox = formats::FindMemberAs<std::int32_t>(table, uSet, "BoundVol");
    return pBox != nullptr && *pBox != 0 ? ETriggerVolume::BOX : ETriggerVolume::SPHERE;
}

bool ReactsToWholeBody(const formats::SValueTable& table, std::uint32_t uSet)
{
    const bool* pPoint = formats::FindMemberAs<bool>(table, uSet, "PointTrigger");
    return pPoint != nullptr && !*pPoint;
}

std::vector<SSoundAction> FindSoundActions(const formats::SValueTable& table, const SLevelTrigger& trigger)
{
    const std::vector<STriggerAction> vecActions = SortActions(trigger);
    std::vector<SSoundAction> vecFound;
    float flDelay = 0.0F;
    for (const STriggerAction& action : vecActions)
    {
        const float flStart = flDelay;
        flDelay += GetActionSeconds(table, action);
        const auto kind = std::ranges::find(SOUND_ACTIONS, action.iType, [](const auto& entry) { return entry.first; });
        if (kind == SOUND_ACTIONS.end())
        {
            continue;
        }
        SSoundAction found;
        found.eKind = kind->second;
        found.flDelay = flStart;
        std::vector<const STriggerSound*> vecNamed;
        for (const STriggerSound& sound : trigger.vecSounds)
        {
            // In other actions A00 names an object.
            const bool bSample = sound.strProperty == SAMPLE;
            if (sound.uGroup == action.uGroup && (bSample || found.eKind == SSoundAction::EKind::AMBIENT))
            {
                vecNamed.push_back(&sound);
                found.bSequence = found.bSequence || !bSample;
            }
        }
        // The files hold A00 and so on in any order as well.
        std::ranges::stable_sort(vecNamed, {}, &STriggerSound::strProperty);
        for (const STriggerSound* pSound : vecNamed)
        {
            found.vecSounds.push_back(pSound->strName);
        }
        if (found.vecSounds.empty())
        {
            continue;
        }
        const bool* pLooped = formats::FindMemberAs<bool>(table, action.uGroup, "Looped");
        found.bLooped = pLooped != nullptr && *pLooped && !found.bSequence;
        const auto* pStyle = formats::FindMemberAs<std::int32_t>(table, action.uGroup, "ProcessStyle");
        found.bInOrder = found.bSequence && pStyle != nullptr && *pStyle == STYLE_IN_ORDER;
        found.flMinPause = ReadSeconds(table, action.uGroup, "SequenceDelayMin");
        found.flMaxPause = std::max(ReadSeconds(table, action.uGroup, "SequenceDelayMax"), found.flMinPause);
        if (const float* pShare = formats::FindMemberAs<float>(table, action.uGroup, "MaxVolDistance"))
        {
            found.fullVolumeShare = *pShare;
        }
        // Without these properties the defaults count, also in the game.
        const auto ReadInto = [&table, &action](std::string_view strName, float& flValue)
        { ReadFloatInto(table, action.uGroup, strName, flValue); };
        ReadInto("Attenuation", found.flAttenuation);
        if (found.eKind == SSoundAction::EKind::SPEECH)
        {
            ReadInto("Volume", found.flMinVolume);
            found.flMaxVolume = found.flMinVolume;
        }
        else if (found.eKind == SSoundAction::EKind::AMBIENT)
        {
            ReadInto("MasterVolumeMin", found.flMinVolume);
            ReadInto("MasterVolumeMax", found.flMaxVolume);
        }
        const auto emitter =
            std::ranges::find_if(trigger.vecReferences, [&action](const STriggerReference& reference)
                                 { return reference.strProperty == "Emitter" && reference.uGroup == action.uGroup; });
        if (emitter != trigger.vecReferences.end())
        {
            found.emitter = emitter->placement;
            found.bFromPlayer = emitter->bPlayer;
        }
        vecFound.push_back(std::move(found));
    }
    return vecFound;
}

std::vector<STextAction> FindTextActions(const formats::SValueTable& table, const SLevelTrigger& trigger,
                                         std::uint32_t uFiredBefore)
{
    std::vector<STriggerAction> vecActions = SortActions(trigger);
    const auto* pStyle = formats::FindMemberAs<std::int32_t>(table, trigger.uPropertySet, "ProcessStyle");
    if (pStyle != nullptr && *pStyle == STYLE_IN_TURN && !vecActions.empty())
    {
        vecActions = {vecActions[uFiredBefore % vecActions.size()]};
    }
    std::vector<STextAction> vecFound;
    float flDelay = 0.0F;
    for (const STriggerAction& action : vecActions)
    {
        const auto* pText = action.iType == ACTION_TEXT
                                ? formats::FindMemberAs<std::string>(table, action.uGroup, "OverlayText")
                                : nullptr;
        if (pText != nullptr && !pText->empty())
        {
            vecFound.push_back({.strText = formats::Windows1252ToUtf8(*pText), .flDelay = flDelay});
        }
        flDelay += GetActionSeconds(table, action);
    }
    return vecFound;
}

std::optional<std::int32_t> FindHintAction(const formats::SValueTable& table, const SLevelTrigger& trigger)
{
    std::optional<std::int32_t> hint;
    for (const STriggerAction& action : SortActions(trigger))
    {
        const auto* pHint =
            action.iType == ACTION_HINT ? formats::FindMemberAs<std::int32_t>(table, action.uGroup, "HintID") : nullptr;
        if (pHint != nullptr)
        {
            hint = *pHint;
        }
    }
    return hint;
}

std::optional<SReverbAction> FindReverbAction(const formats::SValueTable& table, const SLevelTrigger& trigger)
{
    const auto action = std::ranges::find(trigger.vecActions, ACTION_REVERB, &STriggerAction::iType);
    if (action == trigger.vecActions.end())
    {
        return std::nullopt;
    }
    SReverbAction found;
    if (const auto* pRoom = formats::FindMemberAs<std::int32_t>(table, action->uGroup, "AudioEnvironment"))
    {
        found.iEnvironment = *pRoom;
    }
    const auto* pVolume = formats::FindMemberAs<float>(table, action->uGroup, "ReverbVolume");
    if (pVolume != nullptr && std::isfinite(*pVolume))
    {
        found.flVolume = *pVolume;
    }
    ReadFloatInto(table, action->uGroup, "ReverbDecay", found.flDecay);
    ReadFloatInto(table, action->uGroup, "ReverbDamping", found.flDamping);
    return found;
}

std::string_view DescribeTriggerAction(std::int32_t iType)
{
    const auto it = std::ranges::find(ACTION_MEANINGS, iType, &SActionMeaning::iType);
    return it != ACTION_MEANINGS.end() ? it->strMeaning : std::string_view();
}

std::vector<std::pair<std::size_t, std::size_t>> FindTriggerLinks(const SLevelTriggers& triggers,
                                                                  std::size_t uPlacement)
{
    std::vector<std::pair<std::size_t, std::size_t>> vecLinks;
    const auto Add = [&vecLinks](std::size_t uFrom, std::size_t uTo)
    {
        const std::pair<std::size_t, std::size_t> link(uFrom, uTo);
        if (uFrom != uTo && std::ranges::find(vecLinks, link) == vecLinks.end())
        {
            vecLinks.push_back(link);
        }
    };
    if (const auto it = triggers.byPlacement.find(uPlacement); it != triggers.byPlacement.end())
    {
        for (const STriggerReference& reference : triggers.vecTriggers[it->second].vecReferences)
        {
            if (reference.placement)
            {
                Add(uPlacement, *reference.placement);
            }
        }
    }
    if (const auto it = triggers.referencedBy.find(uPlacement); it != triggers.referencedBy.end())
    {
        for (const std::size_t uTrigger : it->second)
        {
            Add(triggers.vecTriggers[uTrigger].uPlacement, uPlacement);
        }
    }
    return vecLinks;
}

SLevelTriggers ReadLevelTriggers(const SLevelStructure& structure)
{
    SLevelTriggers triggers;
    NameIndex names;
    for (std::size_t i = 0; i < structure.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = structure.vecPlacements[i];
        if (placement.bNamed)
        {
            names.emplace(formats::ToLower(placement.strName), i);
        }
    }
    for (std::size_t i = 0; i < structure.vecPlacements.size(); ++i)
    {
        const SLevelPlacement& placement = structure.vecPlacements[i];
        const std::uint32_t uSet = placement.placement.uPropertySet;
        if (!IsTriggerClass(placement.strClass) || uSet == 0 || uSet >= structure.table.vecValues.size())
        {
            continue;
        }
        SLevelTrigger trigger;
        trigger.uPlacement = i;
        trigger.volume = ReadTriggerVolume(structure.table, uSet, placement.strClass);
        trigger.uPropertySet = uSet;
        trigger.vecActions = FindTriggerActions(structure.table, uSet);
        CReferenceReader(structure.table, names, trigger).Read(uSet, {});

        const std::size_t uTrigger = triggers.vecTriggers.size();
        for (const STriggerReference& reference : trigger.vecReferences)
        {
            if (!reference.placement)
            {
                continue;
            }
            std::vector<std::size_t>& vecBy = triggers.referencedBy[*reference.placement];
            if (vecBy.empty() || vecBy.back() != uTrigger)
            {
                vecBy.push_back(uTrigger);
            }
        }
        for (const STriggerSound& sound : trigger.vecSounds)
        {
            std::vector<std::size_t>& vecBy = triggers.playedBy[sound.uSoundId];
            if (vecBy.empty() || vecBy.back() != uTrigger)
            {
                vecBy.push_back(uTrigger);
            }
        }
        triggers.byPlacement.emplace(i, uTrigger);
        triggers.vecTriggers.push_back(std::move(trigger));
    }
    return triggers;
}

} // namespace amber::toolkit
