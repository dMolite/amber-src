/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png.cpp
 * Purpose: PNG output through stb_image_write, see png.hpp.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/png.hpp"

#include <cstddef>
#include <limits>

// The implementation stays inside this file: static functions, no file output.
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_STATIC
#define STBI_WRITE_NO_STDIO
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include <stb_image_write.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace amber::toolkit
{

namespace
{

constexpr int CHANNELS = 4;
constexpr std::uint8_t FULL_ALPHA = 255;

void AppendToVector(void* pContext, void* pData, int iSize)
{
    auto& vecOut = *static_cast<std::vector<std::uint8_t>*>(pContext);
    const auto* pBytes = static_cast<const std::uint8_t*>(pData);
    vecOut.insert(vecOut.end(), pBytes, pBytes + iSize);
}

} // namespace

std::optional<std::vector<std::uint8_t>> BuildPng(std::uint32_t uWidth, std::uint32_t uHeight,
                                                  std::span<const std::uint8_t> rgba)
{
    // stb counts in int, the rows of the raw data included.
    constexpr std::uint64_t MAX_SIZE = static_cast<std::uint64_t>(std::numeric_limits<int>::max()) / 2;
    const std::uint64_t uRowBytes = static_cast<std::uint64_t>(uWidth) * CHANNELS;
    if (uWidth == 0 || uHeight == 0 || rgba.size() != uRowBytes * uHeight || (uRowBytes + 1) * uHeight > MAX_SIZE)
    {
        return std::nullopt;
    }
    // A picture without transparency is stored without alpha, which makes the
    // file smaller.
    bool bOpaque = true;
    for (std::size_t i = CHANNELS - 1; i < rgba.size() && bOpaque; i += CHANNELS)
    {
        bOpaque = rgba[i] == FULL_ALPHA;
    }
    std::vector<std::uint8_t> vecRgb;
    if (bOpaque)
    {
        vecRgb.reserve(rgba.size() / CHANNELS * 3);
        for (std::size_t i = 0; i < rgba.size(); i += CHANNELS)
        {
            vecRgb.insert(vecRgb.end(), rgba.begin() + static_cast<std::ptrdiff_t>(i),
                          rgba.begin() + static_cast<std::ptrdiff_t>(i + 3));
        }
    }
    const int iChannels = bOpaque ? 3 : CHANNELS;
    const std::uint8_t* pPixels = bOpaque ? vecRgb.data() : rgba.data();

    std::vector<std::uint8_t> vecPng;
    if (stbi_write_png_to_func(&AppendToVector, &vecPng, static_cast<int>(uWidth), static_cast<int>(uHeight), iChannels,
                               pPixels, static_cast<std::ptrdiff_t>(uWidth) * iChannels) == 0)
    {
        return std::nullopt;
    }
    return vecPng;
}

} // namespace amber::toolkit
