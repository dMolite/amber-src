/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_names_test.cpp
 * Purpose: Tests of finding names of sounds and sound materials, and the uses
 *          of the sounds, in value tables and in the levels of a folder.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/audio.hpp"
#include "formats/value_table.hpp"
#include "support/temporary_folder.hpp"
#include "toolkit/sound_names.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <unordered_set>
#include <vector>

namespace formats = amber::formats;
namespace toolkit = amber::toolkit;

namespace
{

const std::uint32_t TEAR_ID = formats::SoundNameId("rapt-tear-01");
const std::uint32_t CRATE_ID = formats::SoundNameId("wood crate small");
const std::uint32_t AMMO_ID = formats::SoundNameId("anneammo1");

formats::SValue Text(std::uint32_t uName, const std::string& strText)
{
    return {uName, 0, strText};
}

formats::SValue Group(std::uint32_t uName, formats::ValueGroup members)
{
    return {uName, 0, std::move(members)};
}

// Three property sets: a voice that names a sound in A00, a crate whose sound
// material is also the name of a sound and which names a sound in Sample, and a
// set that names a sound one group deeper.
formats::SValueTable MakeTable()
{
    formats::SValueTable table;
    for (const char* szText :
         {"VocalRaptorTear", "A00", "A01", "Class", "PcrateA-00", "SoundMaterial", "Sample", "Ammo", "VocalAnne"})
    {
        table.vecStrings.push_back({szText, 1});
    }
    table.vecValues = {
        Text(3, "AI Command"), Text(1, "RAPT-TEAR-01"),     Text(2, "Unrelated"),
        Group(0, {0, 1, 2}),   Text(5, "Wood Crate Small"), Text(6, "rapt-tear-01"),
        Group(4, {4, 5}),      Text(1, "AnneAmmo1"),        Group(7, {7}),
        Group(8, {8}),
    };
    return table;
}

std::vector<std::string> Uses(const toolkit::SNamedId& named)
{
    std::vector<std::string> vecUses;
    for (const toolkit::SNameUse& use : named.vecUses)
    {
        vecUses.push_back(use.strLevel + ":" + use.strProperty);
    }
    return vecUses;
}

} // namespace

TEST_CASE("text values name sounds and give the properties that use them")
{
    toolkit::SSoundNames names;
    toolkit::AddSoundNames(MakeTable(), "jr", {TEAR_ID, CRATE_ID, AMMO_ID}, {CRATE_ID}, names);

    REQUIRE(names.sounds.size() == 3);
    const toolkit::SNamedId& tear = names.sounds.at(TEAR_ID);
    CHECK(tear.strName == "rapt-tear-01");
    CHECK(Uses(tear) == std::vector<std::string>{"jr:VocalRaptorTear.A00", "jr:PcrateA-00.Sample"});
    CHECK(Uses(names.sounds.at(AMMO_ID)) == std::vector<std::string>{"jr:VocalAnne.Ammo.A00"});

    // The sound material names the sound of the same name without using it.
    const toolkit::SNamedId& crateSound = names.sounds.at(CRATE_ID);
    CHECK(crateSound.strName == "wood crate small");
    CHECK(crateSound.vecUses.empty());
    REQUIRE(names.materials.size() == 1);
    CHECK(names.materials.at(CRATE_ID) == "wood crate small");
}

TEST_CASE("each place that uses a sound is listed once")
{
    toolkit::SSoundNames names;
    const formats::SValueTable table = MakeTable();
    toolkit::AddSoundNames(table, "jr", {TEAR_ID}, {}, names);
    toolkit::AddSoundNames(table, "jr", {TEAR_ID}, {}, names);
    toolkit::AddSoundNames(table, "be", {TEAR_ID}, {}, names);
    CHECK(Uses(names.sounds.at(TEAR_ID)) == std::vector<std::string>{"jr:VocalRaptorTear.A00", "jr:PcrateA-00.Sample",
                                                                     "be:VocalRaptorTear.A00", "be:PcrateA-00.Sample"});
    // Only the IDs asked for are collected.
    CHECK(names.sounds.size() == 1);
    CHECK(names.materials.empty());
}

TEST_CASE("levels of a folder that cannot be read are reported")
{
    const amber::tests::CTemporaryFolder folder("sound_names");
    amber::tests::WriteText(folder.Get() / "broken.GRF", "not a level");
    amber::tests::WriteText(folder.Get() / "notes.txt", "not a level either");
    std::vector<std::string> vecWarnings;
    const toolkit::SSoundNames names = toolkit::CollectSoundNames(folder.Get(), {TEAR_ID}, {}, vecWarnings);
    CHECK(names.sounds.empty());
    REQUIRE(vecWarnings.size() == 1);
    CHECK(vecWarnings[0].starts_with("broken.GRF: "));

    vecWarnings.clear();
    toolkit::CollectSoundNames(folder.Get() / "missing", {TEAR_ID}, {}, vecWarnings);
    CHECK(vecWarnings.size() == 1);
}
