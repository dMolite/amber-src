/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement_details.cpp
 * Purpose: One placement of a level as labelled text and tables, see
 *          placement_details.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/placement_details.hpp"

#include "toolkit/entry_fields.hpp"

#include <algorithm>
#include <array>
#include <format>
#include <iterator>
#include <numbers>
#include <string>
#include <string_view>
#include <utility>
#include <variant>

namespace amber::toolkit
{

namespace
{

using fields::AddTable;
using fields::Float;
using fields::Number;
using fields::Reference;
using fields::VectorText;

void AddField(SEntrySection& section, std::string strLabel, std::string strValue)
{
    section.vecFields.push_back({std::move(strLabel), std::move(strValue), std::nullopt});
}

std::string ValueName(const formats::SValueTable& table, const formats::SValue& value)
{
    return value.uName < table.vecStrings.size() ? table.vecStrings[value.uName].strText
                                                 : std::format("string {} (not in the table)", value.uName);
}

// The value as text and the name of its type.
std::pair<std::string, std::string> ValueText(const formats::SValue& value)
{
    struct SVisitor
    {
        std::pair<std::string, std::string> operator()(bool bValue) const
        {
            return {bValue ? "true" : "false", "bool"};
        }
        std::pair<std::string, std::string> operator()(std::int32_t iValue) const
        {
            return {std::to_string(iValue), "int"};
        }
        std::pair<std::string, std::string> operator()(float flValue) const
        {
            return {Float(flValue), "float"};
        }
        std::pair<std::string, std::string> operator()(const std::string& strValue) const
        {
            return {strValue, "text"};
        }
        std::pair<std::string, std::string> operator()(const formats::ValueGroup& group) const
        {
            return {std::format("({} members)", group.size()), "group"};
        }
    };
    return std::visit(SVisitor{}, value.content);
}

// One row per member of the group uGroup and, below each group, its members,
// the names indented by their depth. The member Class comes first, the others
// in the order of the group.
void AddMembers(const formats::SValueTable& table, std::uint32_t uGroup, std::size_t uDepth, SEntryTable& rows)
{
    const auto* pGroup = std::get_if<formats::ValueGroup>(&table.vecValues[uGroup].content);
    if (pGroup == nullptr)
    {
        return;
    }
    std::vector<std::uint32_t> vecMembers(pGroup->begin(), pGroup->end());
    std::stable_partition(vecMembers.begin(), vecMembers.end(), [&table](std::uint32_t uMember)
                          { return ValueName(table, table.vecValues[uMember]) == "Class"; });
    for (const std::uint32_t uMember : vecMembers)
    {
        const formats::SValue& value = table.vecValues[uMember];
        auto [strValue, strType] = ValueText(value);
        rows.vecCells.push_back(std::string(uDepth * 2, ' ') + ValueName(table, value));
        rows.vecCells.push_back(std::move(strValue));
        rows.vecCells.push_back(std::move(strType));
        rows.vecCells.push_back(std::to_string(uMember));
        AddMembers(table, uMember, uDepth + 1, rows);
    }
}

std::size_t CountMembers(const formats::SValueTable& table, std::uint32_t uGroup)
{
    std::size_t uCount = 0;
    if (const auto* pGroup = std::get_if<formats::ValueGroup>(&table.vecValues[uGroup].content))
    {
        for (const std::uint32_t uMember : *pGroup)
        {
            uCount += 1 + CountMembers(table, uMember);
        }
    }
    return uCount;
}

void AddPropertySet(const SLevelStructure& structure, std::uint32_t uSet, SEntrySection& section,
                    std::vector<SEntryTable>& vecTables)
{
    const formats::SValueTable& table = structure.table;
    if (uSet == 0)
    {
        AddField(section, "Property set", "none");
        return;
    }
    if (uSet >= table.vecValues.size() || !std::holds_alternative<formats::ValueGroup>(table.vecValues[uSet].content))
    {
        AddField(section, "Property set", std::format("value {} (no group)", uSet));
        return;
    }
    const std::size_t uRows = CountMembers(table, uSet);
    SEntryField field{"Property set", std::format("group {}, {} values", uSet, uRows), std::nullopt};
    if (SEntryTable* pRows = AddTable(vecTables, "Property set", {"Name", "Value", "Type", "#"}, uRows))
    {
        AddMembers(table, uSet, 0, *pRows);
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

// The name of the placement, or its key if it has none.
std::string PlacementName(const SLevelPlacement& placement)
{
    return placement.bNamed ? placement.strName : "key " + fields::Hex(placement.placement.uNameKey);
}

// The placements that show the same object, which link to each other.
void AddSharingPlacements(const SLevelStructure& structure, const SLevelObject& object, SEntrySection& section,
                          std::vector<SEntryTable>& vecTables)
{
    SEntryField field = Number("Placements of the object", object.vecPlacements.size());
    const std::size_t uRows = object.vecPlacements.size() > 1 ? object.vecPlacements.size() : 0;
    if (SEntryTable* pRows = AddTable(vecTables, "Placements of the object", {"#", "Name", "Class"}, uRows))
    {
        pRows->linkColumn = 1;
        pRows->linkKind = ETableLink::PLACEMENT;
        pRows->vecTargets.reserve(uRows);
        for (const std::size_t uPlacement : object.vecPlacements)
        {
            const SLevelPlacement& placement = structure.vecPlacements[uPlacement];
            pRows->vecCells.push_back(std::to_string(uPlacement));
            pRows->vecCells.push_back(PlacementName(placement));
            pRows->vecCells.push_back(placement.strClass.empty() ? "none" : placement.strClass);
            pRows->vecTargets.emplace_back(static_cast<std::uint32_t>(uPlacement));
        }
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

// Properties that are true when the trigger fires for them, and their reading.
constexpr std::array<std::pair<std::string_view, std::string_view>, 12> FIRE_FLAGS = {{
    {"PlayerEnterTrigger", "the player enters"},
    {"PlayerInTrigger", "the player is inside"},
    {"PlayerLeaveTrigger", "the player leaves"},
    {"CreatureEnterTrigger", "a creature enters"},
    {"CreatureInTrigger", "a creature is inside"},
    {"CreatureDie", "a creature dies"},
    {"ObjectEnterTrigger", "an object enters"},
    {"ObjectInTrigger", "an object is inside"},
    {"ObjectLeaveTrigger", "an object leaves"},
    {"PickUpObject", "an object is picked up"},
    {"PutDownObject", "an object is put down"},
    {"UseObject", "an object is used"},
}};

// Readings by class for triggers that no flag fires.
constexpr std::array<std::pair<std::string_view, std::string_view>, 4> FIRE_CLASSES = {{
    {"CStartTrigger", "the level starts"},
    {"CCollisionTrigger", "Element1 and Element2 collide"},
    {"CBooleanTrigger", "the fire expression holds"},
    {"CSequenceTrigger", "the triggers fire in the order of SequenceOrderNames"},
}};

// What fires the trigger, by our reading of its properties.
std::string FireText(const formats::SValueTable& table, const SLevelPlacement& placement)
{
    std::string strText;
    for (const auto& [strProperty, strReading] : FIRE_FLAGS)
    {
        const bool* pFlag = formats::FindMemberAs<bool>(table, placement.placement.uPropertySet, strProperty);
        if (pFlag != nullptr && *pFlag)
        {
            strText += strText.empty() ? "" : ", ";
            strText += strReading;
        }
    }
    if (!strText.empty())
    {
        return strText;
    }
    for (const auto& [strClass, strReading] : FIRE_CLASSES)
    {
        if (placement.strClass == strClass)
        {
            return std::string(strReading);
        }
    }
    return "not known, see the property set";
}

void AddActions(const SLevelTrigger& trigger, SEntrySection& section, std::vector<SEntryTable>& vecTables)
{
    SEntryField field = Number("Actions", trigger.vecActions.size());
    if (SEntryTable* pRows = AddTable(vecTables, "Actions", {"Group", "Type", "Meaning"}, trigger.vecActions.size()))
    {
        for (const STriggerAction& action : trigger.vecActions)
        {
            pRows->vecCells.push_back(action.strGroup.empty() ? "-" : action.strGroup);
            pRows->vecCells.push_back(std::to_string(action.iType));
            const std::string_view strMeaning = DescribeTriggerAction(action.iType);
            pRows->vecCells.push_back(strMeaning.empty() ? "not known" : std::string(strMeaning));
        }
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

// What a term of a fire expression asks, by our reading of "!" and "@".
std::string TermQuestion(const SExpressionTerm& term)
{
    if (term.bNow)
    {
        return term.bNot ? "does not hold now" : "holds now";
    }
    return term.bNot ? "has not fired" : "has fired";
}

// The expression as text, its terms as a table that links to their triggers.
void AddExpression(const SLevelStructure& structure, const SLevelTrigger& trigger, const std::string& strExpression,
                   SEntrySection& section, std::vector<SEntryTable>& vecTables)
{
    SEntryField field{"Fire expression", strExpression, std::nullopt};
    const std::size_t uRows = trigger.vecExpression.size();
    if (SEntryTable* pRows =
            AddTable(vecTables, "Fire expression", {"Join", "Trigger", "Asks whether it", "Class"}, uRows))
    {
        pRows->linkColumn = 1;
        pRows->linkKind = ETableLink::PLACEMENT;
        pRows->vecTargets.reserve(uRows);
        for (const SExpressionTerm& term : trigger.vecExpression)
        {
            pRows->vecCells.emplace_back(term.cOperator == '&' ? "and" : term.cOperator == '|' ? "or" : "");
            pRows->vecCells.push_back(term.strName);
            pRows->vecCells.push_back(TermQuestion(term));
            if (term.placement)
            {
                pRows->vecCells.push_back(structure.vecPlacements[*term.placement].strClass);
                pRows->vecTargets.emplace_back(static_cast<std::uint32_t>(*term.placement));
            }
            else
            {
                pRows->vecCells.emplace_back("no placement has the name");
                pRows->vecTargets.emplace_back(std::nullopt);
            }
        }
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

// What a name stands for that no placement has.
std::string_view UnmatchedNameText(const STriggerReference& reference)
{
    if (reference.bPlayer)
    {
        return "the player";
    }
    if (reference.bSoundMaterial)
    {
        return "a sound material";
    }
    // Such as "$AnneHand+Anne": the part, then the one it belongs to.
    if (reference.strName.starts_with('$') && reference.strName.find('+') != std::string::npos)
    {
        return "a body part";
    }
    return "no placement has the name";
}

// The placements the trigger names, linked; the terms of the fire expression
// have a table of their own.
void AddReferences(const SLevelStructure& structure, const SLevelTrigger& trigger, SEntrySection& section,
                   std::vector<SEntryTable>& vecTables)
{
    std::vector<const STriggerReference*> vecShown;
    for (const STriggerReference& reference : trigger.vecReferences)
    {
        if (reference.strProperty != "FireExpression")
        {
            vecShown.push_back(&reference);
        }
    }
    SEntryField field = Number("Names", vecShown.size());
    if (SEntryTable* pRows = AddTable(vecTables, "Names", {"Property", "Group", "Name", "Class"}, vecShown.size()))
    {
        pRows->linkColumn = 2;
        pRows->linkKind = ETableLink::PLACEMENT;
        pRows->vecTargets.reserve(vecShown.size());
        for (const STriggerReference* pReference : vecShown)
        {
            const STriggerReference& reference = *pReference;
            pRows->vecCells.push_back(reference.strProperty);
            pRows->vecCells.push_back(reference.strAction.empty() ? "-" : reference.strAction);
            pRows->vecCells.push_back(reference.strName);
            if (reference.placement)
            {
                const std::string& strClass = structure.vecPlacements[*reference.placement].strClass;
                pRows->vecCells.push_back(strClass.empty() ? "none" : strClass);
                pRows->vecTargets.emplace_back(static_cast<std::uint32_t>(*reference.placement));
            }
            else
            {
                pRows->vecCells.emplace_back(UnmatchedNameText(reference));
                pRows->vecTargets.emplace_back(std::nullopt);
            }
        }
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

// The sounds the trigger names, linked to the sound archive; nothing for a
// trigger without sounds.
void AddSounds(const SLevelTrigger& trigger, SEntrySection& section, std::vector<SEntryTable>& vecTables)
{
    if (trigger.vecSounds.empty())
    {
        return;
    }
    SEntryField field = Number("Sounds", trigger.vecSounds.size());
    if (SEntryTable* pRows =
            AddTable(vecTables, "Sounds", {"Property", "Group", "Name", "ID"}, trigger.vecSounds.size()))
    {
        pRows->linkColumn = 2;
        pRows->linkKind = ETableLink::SOUND;
        pRows->vecTargets.reserve(trigger.vecSounds.size());
        for (const STriggerSound& sound : trigger.vecSounds)
        {
            pRows->vecCells.push_back(sound.strProperty);
            pRows->vecCells.push_back(sound.strAction.empty() ? "-" : sound.strAction);
            pRows->vecCells.push_back(sound.strName);
            pRows->vecCells.push_back(fields::Hex(sound.uSoundId));
            pRows->vecTargets.emplace_back(sound.uSoundId);
        }
        field.table = vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

void AddTrigger(const SLevelStructure& structure, const SLevelTrigger& trigger, SEntryDetails& details)
{
    const SLevelPlacement& placement = structure.vecPlacements[trigger.uPlacement];
    const std::uint32_t uSet = placement.placement.uPropertySet;
    SEntrySection& section = details.vecSections.emplace_back();
    section.strTitle = "Trigger";
    AddField(section, "Fires when", FireText(structure.table, placement));
    if (trigger.volume)
    {
        AddField(section, "Volume",
                 *trigger.volume == ETriggerVolume::BOX
                     ? std::string("the box of the model")
                     : std::format("a sphere with a radius of {:.2f}", placement.placement.flScale));
    }
    if (const auto* pCount = formats::FindMemberAs<std::int32_t>(structure.table, uSet, "FireCount"))
    {
        AddField(section, "Fire count", *pCount < 0 ? "always" : std::to_string(*pCount));
    }
    if (const auto* pExpression = formats::FindMemberAs<std::string>(structure.table, uSet, "FireExpression"))
    {
        AddExpression(structure, trigger, *pExpression, section, details.vecTables);
    }
    AddActions(trigger, section, details.vecTables);
    AddReferences(structure, trigger, section, details.vecTables);
    AddSounds(trigger, section, details.vecTables);
}

// The section strTitle with the triggers, linked.
void AddTriggerList(const SLevelStructure& structure, const SLevelTriggers& triggers,
                    const std::vector<std::size_t>& vecTriggers, std::string strTitle, SEntryDetails& details)
{
    SEntrySection& section = details.vecSections.emplace_back();
    section.strTitle = std::move(strTitle);
    SEntryField field = Number("Triggers", vecTriggers.size());
    if (SEntryTable* pRows = AddTable(details.vecTables, "Triggers", {"#", "Name", "Class"}, vecTriggers.size()))
    {
        pRows->linkColumn = 1;
        pRows->linkKind = ETableLink::PLACEMENT;
        pRows->vecTargets.reserve(vecTriggers.size());
        for (const std::size_t uTrigger : vecTriggers)
        {
            const std::size_t uPlacement = triggers.vecTriggers[uTrigger].uPlacement;
            const SLevelPlacement& placement = structure.vecPlacements[uPlacement];
            pRows->vecCells.push_back(std::to_string(uPlacement));
            pRows->vecCells.push_back(PlacementName(placement));
            pRows->vecCells.push_back(placement.strClass);
            pRows->vecTargets.emplace_back(static_cast<std::uint32_t>(uPlacement));
        }
        field.table = details.vecTables.size() - 1;
    }
    section.vecFields.push_back(std::move(field));
}

SVector3 InDegrees(const SVector3& radians)
{
    constexpr float DEGREES = 180.0F / std::numbers::pi_v<float>;
    return {radians.flX * DEGREES, radians.flY * DEGREES, radians.flZ * DEGREES};
}

} // namespace

SEntryDetails DescribePlacement(const formats::CContainer& level, const SLevelStructure& structure,
                                std::size_t uPlacement, const SLevelTriggers* pTriggers)
{
    SEntryDetails details;
    const SLevelPlacement& placement = structure.vecPlacements[uPlacement];
    const SLevelObject& object = structure.vecObjects[placement.uObject];
    SEntrySection& section = details.vecSections.emplace_back();
    section.strTitle = "Placement";

    AddField(section, "Name",
             placement.bNamed ? placement.strName
                              : std::format("key {} without name", fields::Hex(placement.placement.uNameKey)));
    AddField(section, "Class", placement.strClass.empty() ? "none" : placement.strClass);
    section.vecFields.push_back(Number("Number", uPlacement));
    section.vecFields.push_back(Reference(level, "Region", structure.uRegionId));
    section.vecFields.push_back(Reference(level, "Object", object.uObjectId));
    if (!object.strError.empty())
    {
        AddField(section, "Object error", object.strError);
    }
    AddSharingPlacements(structure, object, section, details.vecTables);
    AddField(section, "Position", VectorText(placement.placement.position));
    AddField(section, "Rotation (radians)", VectorText(placement.placement.rotation));
    AddField(section, "Rotation (degrees)", VectorText(InDegrees(placement.placement.rotation)));
    AddField(section, "Scale", Float(placement.placement.flScale));
    AddPropertySet(structure, placement.placement.uPropertySet, section, details.vecTables);
    if (pTriggers == nullptr)
    {
        return details;
    }
    if (const auto it = pTriggers->byPlacement.find(uPlacement); it != pTriggers->byPlacement.end())
    {
        AddTrigger(structure, pTriggers->vecTriggers[it->second], details);
    }
    if (const auto it = pTriggers->referencedBy.find(uPlacement); it != pTriggers->referencedBy.end())
    {
        // A trigger that names itself is not listed.
        std::vector<std::size_t> vecOthers;
        std::ranges::copy_if(it->second, std::back_inserter(vecOthers), [&](std::size_t uTrigger)
                             { return pTriggers->vecTriggers[uTrigger].uPlacement != uPlacement; });
        if (!vecOthers.empty())
        {
            AddTriggerList(structure, *pTriggers, vecOthers, "Triggered by", details);
        }
    }
    return details;
}

void AddSoundTriggers(const SLevelStructure& structure, const SLevelTriggers& triggers, std::uint32_t uSoundId,
                      SEntryDetails& details)
{
    if (const auto it = triggers.playedBy.find(uSoundId); it != triggers.playedBy.end())
    {
        AddTriggerList(structure, triggers, it->second, "Played by", details);
    }
}

} // namespace amber::toolkit
