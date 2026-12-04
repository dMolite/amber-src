/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    recent_files_test.cpp
 * Purpose: Tests of the list of the files opened last.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/recent_files.hpp"

#include <doctest/doctest.h>

#include <string>
#include <vector>

using amber::toolkit::CRecentFiles;

TEST_CASE("recent files keep the newest first and move a file again to the front")
{
    CRecentFiles recent;
    recent.Add("a.grf");
    recent.Add("b.grf");
    recent.Add("");
    CHECK(recent.Get() == std::vector<std::string>{"b.grf", "a.grf"});
    recent.Add("a.grf");
    CHECK(recent.Get() == std::vector<std::string>{"a.grf", "b.grf"});
    recent.Remove("b.grf");
    CHECK(recent.Get() == std::vector<std::string>{"a.grf"});
    recent.Clear();
    CHECK(recent.Get().empty());
}

TEST_CASE("recent files drop the oldest beyond the limit")
{
    CRecentFiles recent;
    for (std::size_t i = 0; i < CRecentFiles::MAX_FILES + 2; ++i)
    {
        recent.Add(std::to_string(i) + ".grf");
    }
    REQUIRE(recent.Get().size() == CRecentFiles::MAX_FILES);
    CHECK(recent.Get().front() == std::to_string(CRecentFiles::MAX_FILES + 1) + ".grf");
    CHECK(recent.Get().back() == "2.grf");
}

TEST_CASE("a stored list is read back in its order without doubles")
{
    CRecentFiles recent;
    recent.Append("first.grf");
    recent.Append("second.scn");
    recent.Append("first.grf");
    recent.Append("");
    CHECK(recent.Get() == std::vector<std::string>{"first.grf", "second.scn"});
}

#ifdef _WIN32
TEST_CASE("recent files compare Windows paths without case")
{
    CRecentFiles recent;
    recent.Add("F:\\TrespasserCD\\as.GRF");
    recent.Add("f:\\trespassercd\\AS.grf");
    CHECK(recent.Get() == std::vector<std::string>{"f:\\trespassercd\\AS.grf"});
}
#endif
