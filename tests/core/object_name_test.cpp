/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object_name_test.cpp
 * Purpose: Tests of the ownership of named objects, with a release function
 *          that only records what it was given.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "core/object_name.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <utility>
#include <vector>

namespace
{

std::vector<std::uint32_t> g_vecReleased;

void RecordRelease(std::uint32_t uName)
{
    g_vecReleased.push_back(uName);
}

using CTestName = amber::CObjectName<&RecordRelease>;

} // namespace

TEST_CASE("CObjectName releases its name once")
{
    g_vecReleased.clear();
    {
        const CTestName name(7);
        CHECK(name.Get() == 7);
    }
    CHECK(g_vecReleased == std::vector<std::uint32_t>{7});
}

TEST_CASE("CObjectName releases nothing while empty")
{
    g_vecReleased.clear();
    {
        CTestName name;
        CHECK(name.Get() == 0);
        name.Reset();
    }
    CHECK(g_vecReleased.empty());
}

TEST_CASE("CObjectName hands its name over when moved")
{
    g_vecReleased.clear();
    {
        CTestName first(3);
        CTestName second(std::move(first));
        CHECK(first.Get() == 0); // NOLINT(bugprone-use-after-move): the move leaves it empty
        CHECK(second.Get() == 3);
        CHECK(g_vecReleased.empty());

        // The name it held before is released, the moved one is kept.
        CTestName third(5);
        third = std::move(second);
        CHECK(g_vecReleased == std::vector<std::uint32_t>{5});
        CHECK(third.Get() == 3);

        third.Reset();
        CHECK(third.Get() == 0);
    }
    CHECK(g_vecReleased == std::vector<std::uint32_t>{5, 3});
}
