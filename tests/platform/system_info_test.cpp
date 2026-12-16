/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    system_info_test.cpp
 * Purpose: Tests of what SDL and the CPU tell about the computer.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/system_info.hpp"

#include <doctest/doctest.h>

TEST_CASE("the computer tells its CPU and memory")
{
    const amber::SSystemInfo info = amber::QuerySystemInfo();
    CHECK_FALSE(info.strPlatform.empty());
    CHECK(info.iLogicalCores > 0);
    CHECK(info.iMemory > 0);
    CHECK_FALSE(info.strSdlVersion.empty());
#if defined(_M_X64) || defined(_M_IX86) || defined(__x86_64__) || defined(__i386__)
    // Every x86 CPU of the last twenty years has a brand string.
    REQUIRE_FALSE(info.strCpuName.empty());
    CHECK(info.strCpuName.front() != ' ');
    CHECK(info.strCpuName.back() != ' ');
    MESSAGE("CPU: " << info.strCpuName << ", " << info.strCpuFeature);
#endif
}
