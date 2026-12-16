/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    system_info.hpp
 * Purpose: What SDL and the CPU tell about the computer, for reports of
 *          problems.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <string>

namespace amber
{

struct SSystemInfo
{
    // The name SDL gives the operating system, such as "Windows".
    std::string strPlatform;
    // The name the CPU gives itself, such as its maker and model; empty if
    // it has none.
    std::string strCpuName;
    int iLogicalCores = 0;
    // Main memory in MiB.
    int iMemory = 0;
    // The newest extension of the instruction set the CPU has, such as
    // "AVX2"; empty if it has none of those SDL knows.
    std::string strCpuFeature;
    std::string strSdlVersion;
    // Empty before the video part of SDL is started.
    std::string strVideoDriver;
};

SSystemInfo QuerySystemInfo();

} // namespace amber
