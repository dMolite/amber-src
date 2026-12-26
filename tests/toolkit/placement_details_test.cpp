/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    placement_details_test.cpp
 * Purpose: Tests of the details of one placement of a level: its fields, its
 *          property set as an indented tree of values and its trigger, and of
 *          the triggers that play a sound.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/audio.hpp"
#include "support/level_region.hpp"
#include "support/object_container.hpp"
#include "toolkit/placement_details.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;
using SIds = amber::tests::SObjectContainerIds;

namespace
{

const toolkit::SEntryField* FindField(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    for (const toolkit::SEntrySection& section : details.vecSections)
    {
        for (const toolkit::SEntryField& field : section.vecFields)
        {
            if (field.strLabel == strLabel)
            {
                return &field;
            }
        }
    }
    return nullptr;
}

std::string FieldValue(const toolkit::SEntryDetails& details, const std::string& strLabel)
{
    const toolkit::SEntryField* pField = FindField(details, strLabel);
    return pField != nullptr ? pField->strValue : "(missing)";
}

} // namespace

TEST_CASE("a placement shows where it stands and what it shows")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    const toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());

    const toolkit::SEntryDetails rock = toolkit::DescribePlacement(level, structure, 0);
    REQUIRE(rock.vecSections.size() == 1);
    CHECK(rock.vecSections[0].strTitle == "Placement");
    CHECK(FieldValue(rock, "Name") == "Rock01");
    CHECK(FieldValue(rock, "Class") == "CInstance");
    CHECK(FieldValue(rock, "Position") == "1, 2, 3");
    CHECK(FieldValue(rock, "Scale") == "1");
    CHECK(FieldValue(rock, "Placements of the object") == "2");
    // The placements of the same object link to each other.
    const toolkit::SEntryField* pSharing = FindField(rock, "Placements of the object");
    REQUIRE(pSharing != nullptr);
    REQUIRE(pSharing->table == 0U);
    const toolkit::SEntryTable& sharing = rock.vecTables[0];
    CHECK(sharing.vecCells == std::vector<std::string>{"0", "Rock01", "CInstance", "2", "key 0000004D", "none"});
    CHECK(sharing.linkKind == toolkit::ETableLink::PLACEMENT);
    CHECK(sharing.linkColumn == 1U);
    CHECK(sharing.vecTargets == std::vector<std::optional<std::uint32_t>>{0U, 2U});
    const toolkit::SEntryField* pObject = FindField(rock, "Object");
    REQUIRE(pObject != nullptr);
    CHECK(pObject->target == SIds::OBJECT);
    const toolkit::SEntryField* pRegion = FindField(rock, "Region");
    REQUIRE(pRegion != nullptr);
    // The region of the test is not in the container, so it gives no link.
    CHECK_FALSE(pRegion->target.has_value());
    CHECK(FindField(rock, "Object error") == nullptr);

    const toolkit::SEntryDetails missing = toolkit::DescribePlacement(level, structure, 1);
    CHECK(FieldValue(missing, "Class") == "none");
    CHECK(FieldValue(missing, "Property set") == "none");
    CHECK(FieldValue(missing, "Object error") == "object 00000063 is not in the file");

    const toolkit::SEntryDetails nameless = toolkit::DescribePlacement(level, structure, 2);
    CHECK(FieldValue(nameless, "Name") == "key 0000004D without name");
    // An empty group gives no table, only the shared object has one.
    CHECK(FieldValue(nameless, "Property set") == "group 3, 0 values");
    REQUIRE(nameless.vecTables.size() == 1);
    CHECK(nameless.vecTables[0].strTitle == "Placements of the object");
    // An object of one placement has no list.
    CHECK(FieldValue(missing, "Placements of the object") == "1");
    CHECK(missing.vecTables.empty());
    CHECK(FieldValue(nameless, "Rotation (degrees)") == "0, 0, 0");
}

TEST_CASE("the property set of a placement is a table in tree order with the class first")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    // Set 4 holds the group Set 3, which holds the number 5, and then the class.
    structure.table.vecStrings = {{"Set", 2}, {"Class", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")},  {1, 0, std::string("CInstance")},  {0, 0, std::int32_t{5}},
        {0, 0, formats::ValueGroup{2}}, {0, 0, formats::ValueGroup{3, 1}},
    };
    structure.vecPlacements[0].placement.uPropertySet = 4;

    const toolkit::SEntryDetails details = toolkit::DescribePlacement(level, structure, 0);
    const toolkit::SEntryField* pSet = FindField(details, "Property set");
    REQUIRE(pSet != nullptr);
    CHECK(pSet->strValue == "group 4, 3 values");
    REQUIRE(pSet->table == 1U);
    const toolkit::SEntryTable& table = details.vecTables[1];
    CHECK(table.strTitle == "Property set");
    REQUIRE(table.GetRowCount() == 3);
    const std::vector<std::string> vecExpected = {
        "Class", "CInstance", "text", "1", "Set", "(1 members)", "group", "3", "  Set", "5", "int", "2",
    };
    CHECK(table.vecCells == vecExpected);
}

TEST_CASE("a trigger shows what fires it, its actions and the placements it names")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    // Placement 1 becomes a trigger with set 1 that hides Rock01 when the
    // player enters, names the player and has an expression.
    structure.table.vecStrings = {{"Set", 1},        {"Class", 1},  {"PlayerEnterTrigger", 1}, {"FireCount", 1},
                                  {"ActionType", 1}, {"Target", 1}, {"ObjectName", 1},         {"FireExpression", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")},
        {0, 0, formats::ValueGroup{2, 3, 4, 5, 6, 7, 8}},
        {1, 0, std::string("CLocationTrigger")},
        {2, 0, true},
        {3, 0, std::int32_t{-1}},
        {4, 0, std::int32_t{22}},
        {5, 0, std::string("rock01")},
        {6, 0, std::string("Player")},
        {7, 0, std::string("!@Trig-00 | Gone")},
    };
    structure.vecPlacements[0].placement.uPropertySet = 0;
    structure.vecPlacements[1].strName = "Trig-00";
    structure.vecPlacements[1].bNamed = true;
    structure.vecPlacements[1].strClass = "CLocationTrigger";
    structure.vecPlacements[1].placement.uPropertySet = 1;
    structure.vecPlacements[2].placement.uPropertySet = 0;
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);

    // Without the triggers there is no trigger section.
    CHECK(toolkit::DescribePlacement(level, structure, 1).vecSections.size() == 1);

    const toolkit::SEntryDetails trigger = toolkit::DescribePlacement(level, structure, 1, &triggers);
    REQUIRE(trigger.vecSections.size() == 2);
    CHECK(trigger.vecSections[1].strTitle == "Trigger");
    CHECK(FieldValue(trigger, "Fires when") == "the player enters");
    CHECK(FieldValue(trigger, "Fire count") == "always");
    structure.vecPlacements[1].placement.flScale = 2.5F;
    CHECK(FieldValue(toolkit::DescribePlacement(level, structure, 1, &triggers), "Volume") ==
          "a sphere with a radius of 2.50");

    // The terms of the expression are a table of their own, not in Names.
    const toolkit::SEntryField* pExpression = FindField(trigger, "Fire expression");
    REQUIRE(pExpression != nullptr);
    CHECK(pExpression->strValue == "!@Trig-00 | Gone");
    REQUIRE(pExpression->table.has_value());
    const toolkit::SEntryTable& terms = trigger.vecTables[*pExpression->table];
    CHECK(terms.linkColumn == 1U);
    CHECK(terms.vecCells == std::vector<std::string>{"", "Trig-00", "does not hold now", "CLocationTrigger", "or",
                                                     "Gone", "has fired", "no placement has the name"});
    CHECK(terms.vecTargets == std::vector<std::optional<std::uint32_t>>{1U, std::nullopt});

    const toolkit::SEntryField* pActions = FindField(trigger, "Actions");
    REQUIRE(pActions != nullptr);
    REQUIRE(pActions->table.has_value());
    CHECK(trigger.vecTables[*pActions->table].vecCells ==
          std::vector<std::string>{"-", "22", "show or hide an object"});

    const toolkit::SEntryField* pNames = FindField(trigger, "Names");
    REQUIRE(pNames != nullptr);
    REQUIRE(pNames->table.has_value());
    const toolkit::SEntryTable& names = trigger.vecTables[*pNames->table];
    CHECK(names.linkKind == toolkit::ETableLink::PLACEMENT);
    CHECK(names.linkColumn == 2U);
    CHECK(names.vecCells ==
          std::vector<std::string>{"Target", "-", "rock01", "CInstance", "ObjectName", "-", "Player", "the player"});
    CHECK(names.vecTargets == std::vector<std::optional<std::uint32_t>>{0U, std::nullopt});
    // A trigger without sounds has no Sounds field.
    CHECK(FindField(trigger, "Sounds") == nullptr);

    // The rock links back to the trigger.
    const toolkit::SEntryDetails rock = toolkit::DescribePlacement(level, structure, 0, &triggers);
    REQUIRE(rock.vecSections.size() == 2);
    CHECK(rock.vecSections[1].strTitle == "Triggered by");
    CHECK(FieldValue(rock, "Triggers") == "1");
    const toolkit::SEntryField* pTriggers = FindField(rock, "Triggers");
    REQUIRE(pTriggers != nullptr);
    REQUIRE(pTriggers->table.has_value());
    const toolkit::SEntryTable& by = rock.vecTables[*pTriggers->table];
    CHECK(by.vecCells == std::vector<std::string>{"1", "Trig-00", "CLocationTrigger"});
    CHECK(by.vecTargets == std::vector<std::optional<std::uint32_t>>{1U});
}

TEST_CASE("names of sound materials and body parts are told from missing placements")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    structure.table.vecStrings = {{"Set", 1},    {"Element1", 1}, {"SoundMaterial1", 1}, {"TriggerActivate", 1},
                                  {"Target", 1}, {"BoundVol", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")},
        {0, 0, formats::ValueGroup{2, 3, 4, 5, 6}},
        {1, 0, std::string("Fence")},
        {2, 0, true},
        {3, 0, std::string("$AnneHand+Anne")},
        {4, 0, std::string("Gone")},
        {5, 0, std::int32_t{1}},
    };
    structure.vecPlacements[0].placement.uPropertySet = 0;
    structure.vecPlacements[1].strClass = "CLocationTrigger";
    structure.vecPlacements[1].placement.uPropertySet = 1;
    structure.vecPlacements[2].placement.uPropertySet = 0;
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);

    const toolkit::SEntryDetails trigger = toolkit::DescribePlacement(level, structure, 1, &triggers);
    CHECK(FieldValue(trigger, "Volume") == "the box of the model");
    const toolkit::SEntryField* pNames = FindField(trigger, "Names");
    REQUIRE(pNames != nullptr);
    REQUIRE(pNames->table.has_value());
    CHECK(trigger.vecTables[*pNames->table].vecCells ==
          std::vector<std::string>{"Element1", "-", "Fence", "a sound material", "TriggerActivate", "-",
                                   "$AnneHand+Anne", "a body part", "Target", "-", "Gone",
                                   "no placement has the name"});
}

TEST_CASE("a trigger links to its sounds, and a sound to the triggers that play it")
{
    const formats::CContainer level = amber::tests::MakeObjectContainer();
    toolkit::SLevelStructure structure = toolkit::BuildLevelStructure(level, amber::tests::MakeLevelRegion());
    // Placement 1 becomes a trigger that plays a sound.
    structure.table.vecStrings = {{"Set", 1}, {"Class", 1}, {"ActionType", 1}, {"Sample", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")}, {0, 0, formats::ValueGroup{2, 3, 4}}, {1, 0, std::string("CLocationTrigger")},
        {2, 0, std::int32_t{0}},       {3, 0, std::string("Rex Roar")},
    };
    structure.vecPlacements[0].placement.uPropertySet = 0;
    structure.vecPlacements[1].strName = "Trig-Roar";
    structure.vecPlacements[1].bNamed = true;
    structure.vecPlacements[1].strClass = "CLocationTrigger";
    structure.vecPlacements[1].placement.uPropertySet = 1;
    structure.vecPlacements[2].placement.uPropertySet = 0;
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    const std::uint32_t uRoar = formats::SoundNameId("Rex Roar");

    const toolkit::SEntryDetails trigger = toolkit::DescribePlacement(level, structure, 1, &triggers);
    const toolkit::SEntryField* pSounds = FindField(trigger, "Sounds");
    REQUIRE(pSounds != nullptr);
    CHECK(pSounds->strValue == "1");
    REQUIRE(pSounds->table.has_value());
    const toolkit::SEntryTable& sounds = trigger.vecTables[*pSounds->table];
    CHECK(sounds.linkKind == toolkit::ETableLink::SOUND);
    CHECK(sounds.linkColumn == 2U);
    CHECK(sounds.vecCells.size() == 4);
    CHECK(sounds.vecCells[0] == "Sample");
    CHECK(sounds.vecCells[1] == "-");
    CHECK(sounds.vecCells[2] == "Rex Roar");
    CHECK(sounds.vecTargets == std::vector<std::optional<std::uint32_t>>{uRoar});

    toolkit::SEntryDetails sound;
    toolkit::AddSoundTriggers(structure, triggers, uRoar, sound);
    REQUIRE(sound.vecSections.size() == 1);
    CHECK(sound.vecSections[0].strTitle == "Played by");
    const toolkit::SEntryField* pBy = FindField(sound, "Triggers");
    REQUIRE(pBy != nullptr);
    REQUIRE(pBy->table.has_value());
    CHECK(sound.vecTables[*pBy->table].vecCells == std::vector<std::string>{"1", "Trig-Roar", "CLocationTrigger"});
    CHECK(sound.vecTables[*pBy->table].vecTargets == std::vector<std::optional<std::uint32_t>>{1U});

    // A sound no trigger plays gets no section.
    toolkit::SEntryDetails silent;
    toolkit::AddSoundTriggers(structure, triggers, formats::SoundNameId("Wind"), silent);
    CHECK(silent.vecSections.empty());
}
