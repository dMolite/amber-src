/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    system_info.cpp
 * Purpose: What SDL and the CPU tell about the computer, see
 *          system_info.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "platform/system_info.hpp"

#include <SDL3/SDL_cpuinfo.h>
#include <SDL3/SDL_platform.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>

#if defined(_MSC_VER) && (defined(_M_X64) || defined(_M_IX86))
#include <intrin.h>
#define AMBER_HAS_CPUID 1
#elif defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#define AMBER_HAS_CPUID 1
#endif

#include <array>
#include <cstring>
#include <format>
#include <utility>

namespace amber
{

namespace
{

#ifdef AMBER_HAS_CPUID
// EAX, EBX, ECX and EDX of the CPUID instruction for uLeaf.
std::array<unsigned int, 4> Cpuid(unsigned int uLeaf)
{
    std::array<unsigned int, 4> registers{};
#ifdef _MSC_VER
    std::array<int, 4> values{};
    __cpuid(values.data(), static_cast<int>(uLeaf));
    std::memcpy(registers.data(), values.data(), sizeof(registers));
#else
    __cpuid(uLeaf, registers[0], registers[1], registers[2], registers[3]);
#endif
    return registers;
}
#endif

// The brand string of an x86 CPU, 48 characters in three leaves of CPUID.
std::string QueryCpuName()
{
#ifdef AMBER_HAS_CPUID
    constexpr unsigned int FIRST_BRAND_LEAF = 0x80000002U;
    constexpr unsigned int LAST_BRAND_LEAF = 0x80000004U;
    if (Cpuid(0x80000000U)[0] < LAST_BRAND_LEAF)
    {
        return {};
    }
    std::string strName;
    for (unsigned int uLeaf = FIRST_BRAND_LEAF; uLeaf <= LAST_BRAND_LEAF; ++uLeaf)
    {
        const std::array<unsigned int, 4> registers = Cpuid(uLeaf);
        std::array<char, sizeof(registers)> text{};
        std::memcpy(text.data(), registers.data(), sizeof(registers));
        strName.append(text.data(), text.size());
    }
    // Padded with zeros, and with spaces at the front by some makers.
    strName.resize(std::strlen(strName.c_str()));
    const std::size_t uFirst = strName.find_first_not_of(' ');
    const std::size_t uLast = strName.find_last_not_of(' ');
    return uFirst == std::string::npos ? std::string() : strName.substr(uFirst, uLast - uFirst + 1);
#else
    return {};
#endif
}

} // namespace

SSystemInfo QuerySystemInfo()
{
    SSystemInfo info;
    info.strPlatform = SDL_GetPlatform();
    info.strCpuName = QueryCpuName();
    info.iLogicalCores = SDL_GetNumLogicalCPUCores();
    info.iMemory = SDL_GetSystemRAM();

    // The newest first; it implies most of the older ones.
    const std::pair<bool, const char*> features[] = {
        {SDL_HasAVX512F(), "AVX-512"}, {SDL_HasAVX2(), "AVX2"}, {SDL_HasAVX(), "AVX"},
        {SDL_HasSSE42(), "SSE4.2"},    {SDL_HasNEON(), "NEON"},
    };
    for (const auto& [bHas, szName] : features)
    {
        if (bHas)
        {
            info.strCpuFeature = szName;
            break;
        }
    }

    const int iVersion = SDL_GetVersion();
    info.strSdlVersion = std::format("{}.{}.{}", SDL_VERSIONNUM_MAJOR(iVersion), SDL_VERSIONNUM_MINOR(iVersion),
                                     SDL_VERSIONNUM_MICRO(iVersion));
    if (const char* szDriver = SDL_GetCurrentVideoDriver(); szDriver != nullptr)
    {
        info.strVideoDriver = szDriver;
    }
    return info;
}

} // namespace amber
