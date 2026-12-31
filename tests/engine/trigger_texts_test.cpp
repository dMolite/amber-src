/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    trigger_texts_test.cpp
 * Purpose: Tests of the texts that triggers show.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "engine/trigger_texts.hpp"

#include "support/trigger_fixture.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <variant>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

using amber::tests::CTriggerFixture;
using amber::tests::Properties;
using amber::tests::Speech;

constexpr double STEP = 0.05;

Properties Text(const std::string& strText)
{
    return {{"ActionType", std::int32_t{34}}, {"OverlayText", strText}};
}

Properties Wait(float flSeconds)
{
    return {{"ActionType", std::int32_t{25}}, {"Delay", flSeconds}};
}

// The text shown after so many seconds in small steps.
std::string Pass(amber::CTriggerTexts& texts, double dSeconds)
{
    for (double dTime = 0.0; dTime < dSeconds - (STEP / 2.0); dTime += STEP)
    {
        texts.Update(STEP);
    }
    return texts.GetText();
}

} // namespace

TEST_CASE("the texts of a trigger follow each other, and a wait begins after the text")
{
    const CTriggerFixture fixture({Text("One"), Text("Two"), Wait(2.0F), Text("Three")});
    amber::CTriggerTexts texts;
    CHECK(Pass(texts, 1.0).empty());
    texts.Fire(fixture.m_structure, fixture.m_triggers, 0, 0);
    CHECK(Pass(texts, 0.2) == "One");
    CHECK(Pass(texts, 2.6) == "One");
    CHECK(Pass(texts, 0.4) == "Two");
    CHECK(Pass(texts, 2.6) == "Two");
    CHECK(Pass(texts, 0.4).empty());
    CHECK(Pass(texts, 1.6).empty());
    CHECK(Pass(texts, 0.4) == "Three");
    CHECK(Pass(texts, 3.0).empty());

    texts.Fire(fixture.m_structure, fixture.m_triggers, 0, 0);
    CHECK(Pass(texts, 0.1) == "One");
    texts.Clear();
    CHECK(texts.GetText().empty());
    CHECK(Pass(texts, 10.0).empty());
}

TEST_CASE("texts of several triggers wait for each other, but their waits do not")
{
    // As measured in be, see docs/formats/triggers.md.
    const CTriggerFixture first({Text("Old")});
    const CTriggerFixture second({Text("New"), Wait(3.0F), Text("Last")});
    amber::CTriggerTexts texts;
    texts.Fire(first.m_structure, first.m_triggers, 0, 0);
    CHECK(Pass(texts, 2.0) == "Old");
    texts.Fire(second.m_structure, second.m_triggers, 0, 0);
    CHECK(Pass(texts, 0.8) == "Old");
    CHECK(Pass(texts, 0.4) == "New");
    CHECK(Pass(texts, 2.6) == "New");
    CHECK(Pass(texts, 0.4).empty());
    // 6 seconds after its trigger fired, not after the text before it began.
    CHECK(Pass(texts, 1.6).empty());
    CHECK(Pass(texts, 0.4) == "Last");
}

TEST_CASE("the actions of a trigger with a ProcessStyle of 1 take turns")
{
    CTriggerFixture fixture({Text("One"), Text("Two"), Wait(1.0F)});
    formats::SValueTable& table = fixture.m_structure.table;
    const std::uint32_t uSet = fixture.m_structure.vecPlacements[0].placement.uPropertySet;
    const std::uint32_t uStyle = amber::tests::AddValues(table, {{"ProcessStyle", std::int32_t{1}}}).front();
    std::get<formats::ValueGroup>(table.vecValues[uSet].content).push_back(uStyle);
    const auto Find = [&fixture, &table](std::uint32_t uFiredBefore)
    { return toolkit::FindTextActions(table, fixture.m_triggers.vecTriggers.at(0), uFiredBefore); };
    REQUIRE(Find(0).size() == 1);
    CHECK(Find(0)[0].strText == "One");
    REQUIRE(Find(1).size() == 1);
    CHECK(Find(1)[0].strText == "Two");
    CHECK(Find(1)[0].flDelay == 0.0F);
    CHECK(Find(2).empty());
    CHECK(Find(3).size() == 1);
}

TEST_CASE("the last hint of a trigger counts")
{
    const auto Hint = [](std::int32_t iHint)
    { return Properties{{"ActionType", std::int32_t{28}}, {"HintID", iHint}}; };
    const CTriggerFixture hints({Hint(100), Text("One"), Hint(101)});
    CHECK(toolkit::FindHintAction(hints.m_structure.table, hints.m_triggers.vecTriggers.at(0)) == 101);
    const CTriggerFixture none({Text("One")});
    CHECK_FALSE(toolkit::FindHintAction(none.m_structure.table, none.m_triggers.vecTriggers.at(0)).has_value());
}

TEST_CASE("a text holds up the sounds after it")
{
    const CTriggerFixture fixture({Speech("One"), Text("F\xFCr"), Wait(1.0F), Speech("Two")});
    const auto vecSounds = toolkit::FindSoundActions(fixture.m_structure.table, fixture.m_triggers.vecTriggers.at(0));
    REQUIRE(vecSounds.size() == 2);
    CHECK(vecSounds[0].flDelay == 0.0F);
    CHECK(vecSounds[1].flDelay == toolkit::TEXT_SECONDS + 1.0F);

    // The files hold Windows-1252.
    const auto vecTexts = toolkit::FindTextActions(fixture.m_structure.table, fixture.m_triggers.vecTriggers.at(0), 0);
    REQUIRE(vecTexts.size() == 1);
    CHECK(vecTexts[0].strText == "F\xC3\xBCr");
}
