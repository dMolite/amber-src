/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    sound_cache_test.cpp
 * Purpose: Tests of the sound cache: writing and reading it again, joining and
 *          replacing levels, and dropping levels that have changed.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "support/temporary_folder.hpp"
#include "toolkit/sound_cache.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <string>
#include <vector>

namespace toolkit = amber::toolkit;

namespace
{

toolkit::SCachedLevel MakeLevel(const std::string& strName, std::uintmax_t uSize)
{
    toolkit::SCachedLevel level;
    level.strPath = "F:/Game/" + strName + ".GRF";
    level.strName = strName;
    level.uSize = uSize;
    level.iModified = 1234567890123;
    return level;
}

void AddSound(toolkit::SCachedLevel& level, std::uint32_t uId, const std::string& strName,
              const std::vector<std::string>& vecProperties)
{
    toolkit::SNamedId& named = level.names.sounds[uId];
    named.strName = strName;
    for (const std::string& strProperty : vecProperties)
    {
        named.vecUses.push_back({level.strName, strProperty});
    }
}

std::vector<std::string> Uses(const toolkit::SSoundNames& names, std::uint32_t uId)
{
    std::vector<std::string> vecUses;
    for (const toolkit::SNameUse& use : names.sounds.at(uId).vecUses)
    {
        vecUses.push_back(use.strLevel + ":" + use.strProperty);
    }
    return vecUses;
}

} // namespace

TEST_CASE("the sound cache reads back what it wrote")
{
    toolkit::SSoundCache cache;
    toolkit::SCachedLevel as = MakeLevel("as", 1000);
    AddSound(as, 0xA1, "trex-roar-01", {"VocalTrexAttack.A01", "VocalTrexRoar.A00"});
    as.names.materials[0xB2] = "metal soft";
    toolkit::SCachedLevel be = MakeLevel("be", 2000);
    AddSound(be, 0xA1, "trex-roar-01", {"VocalTrexAttack.A01"});
    AddSound(be, 0xC3, "vh2", {});
    cache.vecLevels = {as, be};

    const amber::tests::CTemporaryFolder folder("sound_cache_roundtrip");
    const auto path = folder.Get() / "soundcache.ae";
    std::string strError;
    REQUIRE_MESSAGE(toolkit::WriteSoundCache(path, cache, strError), strError);
    const auto read = toolkit::ReadSoundCache(path, strError);
    REQUIRE_MESSAGE(read.has_value(), strError);
    REQUIRE(read->vecLevels.size() == 2);
    CHECK(read->vecLevels[0].strPath == "F:/Game/as.GRF");
    CHECK(read->vecLevels[0].uSize == 1000);
    CHECK(read->vecLevels[0].iModified == 1234567890123);
    CHECK(read->vecLevels[0].names.materials.at(0xB2) == "metal soft");
    CHECK(read->vecLevels[1].names.sounds.at(0xC3).strName == "vh2");

    const toolkit::SSoundNames names = toolkit::MergeSoundCache(*read);
    CHECK(names.sounds.at(0xA1).strName == "trex-roar-01");
    CHECK(Uses(names, 0xA1) ==
          std::vector<std::string>{"as:VocalTrexAttack.A01", "as:VocalTrexRoar.A00", "be:VocalTrexAttack.A01"});
}

TEST_CASE("a missing sound cache is empty and a damaged one is rejected")
{
    const amber::tests::CTemporaryFolder folder("sound_cache_damaged");
    std::string strError;
    const auto missing = toolkit::ReadSoundCache(folder.Get() / "soundcache.ae", strError);
    REQUIRE(missing.has_value());
    CHECK(missing->vecLevels.empty());

    const auto ErrorOf = [&folder](const std::string& strText)
    {
        const auto path = folder.Get() / "damaged.ae";
        amber::tests::WriteText(path, strText);
        std::string strReason;
        return toolkit::ReadSoundCache(path, strReason) ? "" : strReason;
    };
    CHECK(ErrorOf("Amber Explorer sound cache 1\n").empty());
    CHECK(ErrorOf("") == "the sound cache is empty");
    CHECK(ErrorOf("Amber Explorer sound cache 9\n") == "line 1 of the sound cache: not a sound cache of this version");
    CHECK(ErrorOf("Amber Explorer sound cache 1\nS\t000000A1\tx\n") ==
          "line 2 of the sound cache: names before the first level");
    CHECK(ErrorOf("Amber Explorer sound cache 1\nL\tbig\t0\tas\tF:/as.grf\n") ==
          "line 2 of the sound cache: damaged level");
    CHECK(ErrorOf("Amber Explorer sound cache 1\nL\t1\t0\tas\tF:/as.grf\nX\t000000A1\tx\n") ==
          "line 3 of the sound cache: unknown kind of line");
    CHECK(ErrorOf("Amber Explorer sound cache 1\nL\t1\t0\tas\tF:/as.grf\nS\tnothex\tx\n") ==
          "line 3 of the sound cache: damaged line");
}

TEST_CASE("the same level joins its names and a changed one replaces them")
{
    toolkit::SSoundCache cache;
    toolkit::SCachedLevel first = MakeLevel("as", 1000);
    AddSound(first, 0xA1, "trex-roar-01", {"VocalTrexAttack.A01"});
    toolkit::AddToSoundCache(cache, first);

    // Opened again with another archive: other sounds of the same level.
    toolkit::SCachedLevel again = MakeLevel("as", 1000);
    AddSound(again, 0xA1, "trex-roar-01", {"VocalTrexAttack.A01"});
    AddSound(again, 0xC3, "amb-wind-02", {"Trig_Amb_Wind03.A01"});
    toolkit::AddToSoundCache(cache, again);
    REQUIRE(cache.vecLevels.size() == 1);
    CHECK(cache.vecLevels[0].names.sounds.size() == 2);
    CHECK(Uses(cache.vecLevels[0].names, 0xA1) == std::vector<std::string>{"as:VocalTrexAttack.A01"});

    toolkit::SCachedLevel changed = MakeLevel("as", 1001);
    AddSound(changed, 0xD4, "steg-roar-01", {});
    toolkit::AddToSoundCache(cache, changed);
    REQUIRE(cache.vecLevels.size() == 1);
    CHECK(cache.vecLevels[0].names.sounds.size() == 1);
    CHECK(cache.vecLevels[0].names.sounds.contains(0xD4));

    toolkit::AddToSoundCache(cache, MakeLevel("be", 2000));
    CHECK(cache.vecLevels.size() == 2);
}

TEST_CASE("levels whose file changed or is gone are dropped")
{
    const amber::tests::CTemporaryFolder folder("sound_cache_changed");
    amber::tests::WriteText(folder.Get() / "as.GRF", "level");
    amber::tests::WriteText(folder.Get() / "be.GRF", "level");
    const auto as = toolkit::StampLevel(folder.Get() / "as.GRF");
    const auto be = toolkit::StampLevel(folder.Get() / "be.GRF");
    REQUIRE(as.has_value());
    REQUIRE(be.has_value());
    CHECK(as->strName == "as");
    CHECK(as->uSize == 5);
    CHECK_FALSE(toolkit::StampLevel(folder.Get() / "missing.GRF"));

    toolkit::SSoundCache cache;
    cache.vecLevels = {*as, *be, MakeLevel("gone", 1)};
    amber::tests::WriteText(folder.Get() / "be.GRF", "a longer level");
    CHECK(toolkit::DropChangedLevels(cache) == 2);
    REQUIRE(cache.vecLevels.size() == 1);
    CHECK(cache.vecLevels[0].strName == "as");
}
