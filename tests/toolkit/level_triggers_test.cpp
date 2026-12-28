/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level_triggers_test.cpp
 * Purpose: Tests of reading the triggers of a level: actions, the names of
 *          placements and sounds in their properties and the expression that
 *          fires them.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/level_triggers.hpp"

#include "formats/audio.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <ostream>
#include <string>
#include <utility>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

// Strings of the value table.
enum EString : std::uint32_t
{
    SET,
    CLASS,
    ACTION_TYPE,
    TARGET,
    FIRE_EXPRESSION,
    ACTION00,
    ACTION01,
    OBJECT_NAME,
    LISTEN,
    A00,
    A01,
    STRING_COUNT
};

void AddPlacement(toolkit::SLevelStructure& structure, std::string strName, std::string strClass, std::uint32_t uSet)
{
    toolkit::SLevelPlacement placement;
    placement.strName = std::move(strName);
    placement.bNamed = true;
    placement.strClass = std::move(strClass);
    placement.placement.uPropertySet = uSet;
    structure.vecPlacements.push_back(std::move(placement));
}

// Placements: 0 rock, 1 trigger with one action naming the rock, 2 trigger
// with two action groups and an expression, 3 sequence trigger.
toolkit::SLevelStructure MakeTriggerLevel()
{
    toolkit::SLevelStructure structure;
    structure.table.vecStrings.resize(STRING_COUNT);
    for (const auto& [uString, strText] :
         std::vector<std::pair<std::uint32_t, std::string>>{{SET, "Set"},
                                                            {CLASS, "Class"},
                                                            {ACTION_TYPE, "ActionType"},
                                                            {TARGET, "Target"},
                                                            {FIRE_EXPRESSION, "FireExpression"},
                                                            {ACTION00, "Action00"},
                                                            {ACTION01, "Action01"},
                                                            {OBJECT_NAME, "ObjectName"},
                                                            {LISTEN, "SequenceListenNames"},
                                                            {A00, "A00"},
                                                            {A01, "A01"}})
    {
        structure.table.vecStrings[uString].strText = strText;
    }
    std::vector<formats::SValue>& vecValues = structure.table.vecValues;
    vecValues = {
        {SET, 0, std::string("unused")},
        // 1: the first trigger.
        {SET, 0, formats::ValueGroup{2, 3, 4}},
        {CLASS, 0, std::string("CLocationTrigger")},
        {ACTION_TYPE, 0, std::int32_t{22}},
        {TARGET, 0, std::string("rock")},
        // 5: the second trigger.
        {SET, 0, formats::ValueGroup{6, 7, 8, 11}},
        {CLASS, 0, std::string("CBooleanTrigger")},
        {FIRE_EXPRESSION, 0, std::string("!@Trig-A & Unknown | Trig-B ")},
        {ACTION00, 0, formats::ValueGroup{9, 10}},
        {ACTION_TYPE, 0, std::int32_t{0}},
        {OBJECT_NAME, 0, std::string("Player")},
        {ACTION01, 0, formats::ValueGroup{12, 13}},
        {ACTION_TYPE, 0, std::int32_t{17}},
        {TARGET, 0, std::string("Rock")},
        // 14: the sequence trigger.
        {SET, 0, formats::ValueGroup{15, 16}},
        {CLASS, 0, std::string("CSequenceTrigger")},
        {LISTEN, 0, formats::ValueGroup{17, 18}},
        {A00, 0, std::string("Trig-A")},
        {A01, 0, std::string("Trig-B")},
    };
    AddPlacement(structure, "Rock", "CInstance", 0);
    AddPlacement(structure, "Trig-A", "CLocationTrigger", 1);
    AddPlacement(structure, "Trig-B", "CBooleanTrigger", 5);
    AddPlacement(structure, "Trig-C", "CSequenceTrigger", 14);
    return structure;
}

// Placements: 0 a trigger that plays a sound and a sequence of two, 1 a
// trigger that plays one of them again, with properties that look like sounds
// but are none.
toolkit::SLevelStructure MakeSoundLevel()
{
    enum ESoundString : std::uint32_t
    {
        S_SET,
        S_ACTION_TYPE,
        S_ACTION00,
        S_ACTION01,
        S_SAMPLE,
        S_A00,
        S_A15,
        S_A16,
        S_SOUND_STRING_COUNT
    };
    toolkit::SLevelStructure structure;
    structure.table.vecStrings.resize(S_SOUND_STRING_COUNT);
    for (const auto& [uString, strText] :
         std::vector<std::pair<std::uint32_t, std::string>>{{S_SET, "Set"},
                                                            {S_ACTION_TYPE, "ActionType"},
                                                            {S_ACTION00, "Action00"},
                                                            {S_ACTION01, "Action01"},
                                                            {S_SAMPLE, "Sample"},
                                                            {S_A00, "A00"},
                                                            {S_A15, "A15"},
                                                            {S_A16, "A16"}})
    {
        structure.table.vecStrings[uString].strText = strText;
    }
    structure.table.vecValues = {
        {S_SET, 0, std::string("unused")},
        // 1: the first trigger.
        {S_SET, 0, formats::ValueGroup{2, 5}},
        {S_ACTION00, 0, formats::ValueGroup{3, 4}},
        {S_ACTION_TYPE, 0, std::int32_t{0}},
        {S_SAMPLE, 0, std::string("Rex Roar")},
        {S_ACTION01, 0, formats::ValueGroup{6, 7, 8, 9}},
        {S_ACTION_TYPE, 0, std::int32_t{1}},
        {S_A00, 0, std::string("Wind")},
        {S_A15, 0, std::string("Rex Roar")},
        {S_A16, 0, std::string("Not a sound")},
        // 10: the second trigger.
        {S_SET, 0, formats::ValueGroup{11, 12, 13}},
        {S_ACTION_TYPE, 0, std::int32_t{23}},
        {S_SAMPLE, 0, std::string("wind")},
        {S_A00, 0, std::string("")},
    };
    AddPlacement(structure, "Trig-Sound", "CLocationTrigger", 1);
    AddPlacement(structure, "Trig-Wind", "CLocationTrigger", 10);
    return structure;
}

} // namespace

TEST_CASE("trigger classes are told by their name")
{
    CHECK(toolkit::IsTriggerClass("CLocationTrigger"));
    CHECK(toolkit::IsTriggerClass("CVariableTrigger"));
    CHECK_FALSE(toolkit::IsTriggerClass("CInstance"));
}

TEST_CASE("actions are described by their number")
{
    CHECK(toolkit::DescribeTriggerAction(22) == "show or hide an object");
    CHECK(toolkit::DescribeTriggerAction(3).empty());
}

TEST_CASE("the triggers of a level are read with their actions")
{
    const toolkit::SLevelStructure structure = MakeTriggerLevel();
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    REQUIRE(triggers.vecTriggers.size() == 3);
    CHECK(triggers.byPlacement.at(1) == 0);
    CHECK(triggers.byPlacement.at(3) == 2);
    CHECK_FALSE(triggers.byPlacement.contains(0));

    const toolkit::SLevelTrigger& first = triggers.vecTriggers[0];
    REQUIRE(first.vecActions.size() == 1);
    CHECK(first.vecActions[0].iType == 22);
    CHECK(first.vecActions[0].uGroup == 1);
    CHECK(first.vecActions[0].strGroup.empty());

    const toolkit::SLevelTrigger& second = triggers.vecTriggers[1];
    REQUIRE(second.vecActions.size() == 2);
    CHECK(second.vecActions[0].iType == 0);
    CHECK(second.vecActions[0].strGroup == "Action00");
    CHECK(second.vecActions[1].iType == 17);
    CHECK(second.vecActions[1].uGroup == 11);
}

TEST_CASE("names in the properties of triggers are matched to placements")
{
    const toolkit::SLevelStructure structure = MakeTriggerLevel();
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);

    // Case does not matter.
    const std::vector<toolkit::STriggerReference>& vecFirst = triggers.vecTriggers[0].vecReferences;
    REQUIRE(vecFirst.size() == 1);
    CHECK(vecFirst[0].strProperty == "Target");
    CHECK(vecFirst[0].placement == 0U);

    const std::vector<toolkit::STriggerReference>& vecSecond = triggers.vecTriggers[1].vecReferences;
    REQUIRE(vecSecond.size() == 5);
    CHECK(vecSecond[0].strProperty == "FireExpression");
    CHECK(vecSecond[0].placement == 1U);
    CHECK_FALSE(vecSecond[1].placement);
    CHECK_FALSE(vecSecond[1].bPlayer);
    CHECK(vecSecond[3].strProperty == "ObjectName");
    CHECK(vecSecond[3].strAction == "Action00");
    CHECK(vecSecond[3].bPlayer);
    CHECK_FALSE(vecSecond[3].placement);
    CHECK(vecSecond[4].strAction == "Action01");
    CHECK(vecSecond[4].placement == 0U);

    const std::vector<toolkit::STriggerReference>& vecThird = triggers.vecTriggers[2].vecReferences;
    REQUIRE(vecThird.size() == 2);
    CHECK(vecThird[0].strProperty == "SequenceListenNames");
    CHECK(vecThird[1].placement == 2U);

    // Each trigger once, in their order.
    CHECK(triggers.referencedBy.at(0) == std::vector<std::size_t>{0, 1});
    CHECK(triggers.referencedBy.at(1) == std::vector<std::size_t>{1, 2});
    CHECK(triggers.referencedBy.at(2) == std::vector<std::size_t>{1, 2});
    CHECK_FALSE(triggers.referencedBy.contains(3));
}

TEST_CASE("the fire expression is split into terms")
{
    const toolkit::SLevelStructure structure = MakeTriggerLevel();
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    const std::vector<toolkit::SExpressionTerm>& vecTerms = triggers.vecTriggers[1].vecExpression;
    REQUIRE(vecTerms.size() == 3);
    CHECK(vecTerms[0].cOperator == 0);
    CHECK(vecTerms[0].bNot);
    CHECK(vecTerms[0].bNow);
    CHECK(vecTerms[0].strName == "Trig-A");
    CHECK(vecTerms[0].placement == 1U);
    CHECK(vecTerms[1].cOperator == '&');
    CHECK_FALSE(vecTerms[1].bNot);
    CHECK(vecTerms[1].strName == "Unknown");
    CHECK_FALSE(vecTerms[1].placement);
    CHECK(vecTerms[2].cOperator == '|');
    CHECK(vecTerms[2].strName == "Trig-B");
    CHECK(vecTerms[2].placement == 2U);
}

TEST_CASE("the action search finds nothing outside the table")
{
    const toolkit::SLevelStructure structure = MakeTriggerLevel();
    CHECK(toolkit::FindTriggerActions(structure.table, 99).empty());
    CHECK(toolkit::FindTriggerActions(structure.table, 0).empty());
}

TEST_CASE("the links of a placement lead from triggers to what they name")
{
    const toolkit::SLevelStructure structure = MakeTriggerLevel();
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    using Links = std::vector<std::pair<std::size_t, std::size_t>>;
    // The rock is named by the first two triggers.
    CHECK(toolkit::FindTriggerLinks(triggers, 0) == Links{{1, 0}, {2, 0}});
    // The second trigger names itself, which gives no link, and is named by
    // the sequence.
    CHECK(toolkit::FindTriggerLinks(triggers, 2) == Links{{2, 1}, {2, 0}, {3, 2}});
    CHECK(toolkit::FindTriggerLinks(triggers, 99).empty());
}

TEST_CASE("Sample and A00 to A15 name sounds")
{
    CHECK(toolkit::IsSoundProperty("Sample"));
    CHECK(toolkit::IsSoundProperty("A00"));
    CHECK(toolkit::IsSoundProperty("A15"));
    CHECK_FALSE(toolkit::IsSoundProperty("A16"));
    CHECK_FALSE(toolkit::IsSoundProperty("A1"));
    CHECK_FALSE(toolkit::IsSoundProperty("B00"));
    CHECK_FALSE(toolkit::IsSoundProperty("Samples"));
}

TEST_CASE("the sounds of triggers are read with their actions and IDs")
{
    const toolkit::SLevelStructure structure = MakeSoundLevel();
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    REQUIRE(triggers.vecTriggers.size() == 2);

    const std::vector<toolkit::STriggerSound>& first = triggers.vecTriggers[0].vecSounds;
    REQUIRE(first.size() == 3);
    CHECK(first[0].strProperty == "Sample");
    CHECK(first[0].strAction == "Action00");
    CHECK(first[0].strName == "Rex Roar");
    CHECK(first[0].uSoundId == formats::SoundNameId("Rex Roar"));
    CHECK(first[1].strProperty == "A00");
    CHECK(first[1].strAction == "Action01");
    CHECK(first[1].strName == "Wind");
    CHECK(first[2].strProperty == "A15");

    // An empty name is no sound.
    const std::vector<toolkit::STriggerSound>& second = triggers.vecTriggers[1].vecSounds;
    REQUIRE(second.size() == 1);
    CHECK(second[0].strAction.empty());
    CHECK(second[0].uSoundId == formats::SoundNameId("Wind"));

    // Each trigger once per sound, in the order of the triggers.
    CHECK(triggers.playedBy.at(formats::SoundNameId("Rex Roar")) == std::vector<std::size_t>{0});
    CHECK(triggers.playedBy.at(formats::SoundNameId("Wind")) == std::vector<std::size_t>{0, 1});
    CHECK(triggers.playedBy.size() == 2);
}

TEST_CASE("the names of a sequence trigger are no sounds")
{
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(MakeTriggerLevel());
    REQUIRE(triggers.vecTriggers.size() == 3);
    CHECK(triggers.vecTriggers[2].vecSounds.empty());
    CHECK(triggers.playedBy.empty());
}

TEST_CASE("location triggers are spheres, or boxes with BoundVol")
{
    toolkit::SLevelStructure structure;
    structure.table.vecStrings = {{"Set", 1}, {"BoundVol", 1}, {"BoundBol", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")},  {0, 0, formats::ValueGroup{}},  {0, 0, formats::ValueGroup{3}},
        {1, 0, std::int32_t{1}},        {0, 0, formats::ValueGroup{5}}, {2, 0, std::int32_t{1}},
        {0, 0, formats::ValueGroup{7}}, {1, 0, std::int32_t{1}},
    };
    AddPlacement(structure, "Trig-Sphere", "CLocationTrigger", 1);
    AddPlacement(structure, "Trig-Box", "CLocationTrigger", 2);
    AddPlacement(structure, "Trig-Typo", "CLocationTrigger", 4);
    AddPlacement(structure, "Trig-Boolean", "CBooleanTrigger", 6);
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    REQUIRE(triggers.vecTriggers.size() == 4);
    CHECK((triggers.vecTriggers[0].volume == toolkit::ETriggerVolume::SPHERE));
    CHECK((triggers.vecTriggers[1].volume == toolkit::ETriggerVolume::BOX));
    // A typing error in the files of the game.
    CHECK((triggers.vecTriggers[2].volume == toolkit::ETriggerVolume::SPHERE));
    CHECK_FALSE(triggers.vecTriggers[3].volume.has_value());
}

TEST_CASE("only PointTrigger set to false lets the whole body count")
{
    formats::SValueTable table;
    table.vecStrings = {{"Set", 1}, {"PointTrigger", 1}};
    table.vecValues = {{1, 0, false},
                       {1, 0, true},
                       {0, 0, formats::ValueGroup{0}},
                       {0, 0, formats::ValueGroup{1}},
                       {0, 0, formats::ValueGroup{}}};
    CHECK(toolkit::ReactsToWholeBody(table, 2));
    CHECK_FALSE(toolkit::ReactsToWholeBody(table, 3));
    CHECK_FALSE(toolkit::ReactsToWholeBody(table, 4));
}

TEST_CASE("an element of a collision trigger can name a sound material")
{
    toolkit::SLevelStructure structure;
    structure.table.vecStrings = {{"Set", 1},      {"Element1", 1},       {"SoundMaterial1", 1},
                                  {"Element2", 1}, {"SoundMaterial2", 1}, {"TriggerActivate", 1}};
    structure.table.vecValues = {
        {0, 0, std::string("unused")}, {0, 0, formats::ValueGroup{2, 3, 4, 5, 6}},
        {1, 0, std::string("Fence")},  {2, 0, true},
        {3, 0, std::string("fence")},  {4, 0, false},
        {5, 0, std::string("Fence")},
    };
    // A placement with the name of the material must not be taken for it.
    AddPlacement(structure, "Fence", "CInstance", 0);
    AddPlacement(structure, "Trig-Fence", "CCollisionTrigger", 1);
    const toolkit::SLevelTriggers triggers = toolkit::ReadLevelTriggers(structure);
    REQUIRE(triggers.vecTriggers.size() == 1);
    const std::vector<toolkit::STriggerReference>& vecReferences = triggers.vecTriggers[0].vecReferences;
    REQUIRE(vecReferences.size() == 3);
    CHECK(vecReferences[0].bSoundMaterial);
    CHECK_FALSE(vecReferences[0].placement);
    CHECK_FALSE(vecReferences[1].bSoundMaterial);
    CHECK(vecReferences[1].placement == 0U);
    CHECK(vecReferences[2].strProperty == "TriggerActivate");
    CHECK(vecReferences[2].placement == 0U);
}
