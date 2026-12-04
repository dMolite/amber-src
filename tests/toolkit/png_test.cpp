/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    png_test.cpp
 * Purpose: Tests of the PNG writer: the files are read back with stb_image and
 *          the pixels compared.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "toolkit/png.hpp"

#include <doctest/doctest.h>

#include <cstddef>
#include <cstdint>
#include <vector>

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_STATIC
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wpedantic"
#endif
#include <stb_image.h>
#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif

namespace
{

struct SDecoded
{
    int iWidth = 0;
    int iHeight = 0;
    int iChannels = 0;
    std::vector<std::uint8_t> vecPixels;
};

SDecoded Decode(const std::vector<std::uint8_t>& vecPng)
{
    SDecoded decoded;
    stbi_uc* pPixels = stbi_load_from_memory(vecPng.data(), static_cast<int>(vecPng.size()), &decoded.iWidth,
                                             &decoded.iHeight, &decoded.iChannels, 4);
    if (pPixels != nullptr)
    {
        decoded.vecPixels.assign(pPixels, pPixels + static_cast<std::size_t>(decoded.iWidth) * decoded.iHeight * 4);
        stbi_image_free(pPixels);
    }
    return decoded;
}

} // namespace

TEST_CASE("PNG gives the pixels back unchanged, transparency included")
{
    const std::vector<std::uint8_t> vecPixels = {255, 0, 0, 255, 0, 255, 0, 128, 0, 0, 255, 0, 1, 2, 3, 4};
    const auto png = amber::toolkit::BuildPng(2, 2, vecPixels);
    REQUIRE(png.has_value());
    const std::vector<std::uint8_t> vecSignature(png->begin(), png->begin() + 8);
    CHECK(vecSignature == std::vector<std::uint8_t>{0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A});

    const SDecoded decoded = Decode(*png);
    CHECK(decoded.iWidth == 2);
    CHECK(decoded.iHeight == 2);
    CHECK(decoded.iChannels == 4);
    CHECK(decoded.vecPixels == vecPixels);
}

TEST_CASE("PNG compresses large pictures")
{
    // A smooth gradient as textures have it.
    constexpr std::uint32_t SIZE = 256;
    std::vector<std::uint8_t> vecPixels;
    for (std::uint32_t uY = 0; uY < SIZE; ++uY)
    {
        for (std::uint32_t uX = 0; uX < SIZE; ++uX)
        {
            vecPixels.insert(vecPixels.end(), {static_cast<std::uint8_t>(uX), static_cast<std::uint8_t>(uY),
                                               static_cast<std::uint8_t>(uX ^ uY), 255});
        }
    }
    const auto png = amber::toolkit::BuildPng(SIZE, SIZE, vecPixels);
    REQUIRE(png.has_value());
    CHECK(png->size() < vecPixels.size() / 4);
    const SDecoded decoded = Decode(*png);
    // Without transparency the file has no alpha channel.
    CHECK(decoded.iChannels == 3);
    CHECK(decoded.vecPixels == vecPixels);
}

TEST_CASE("PNG refuses sizes that do not fit the pixels")
{
    const std::vector<std::uint8_t> vecPixels(16, 0);
    CHECK_FALSE(amber::toolkit::BuildPng(0, 2, vecPixels).has_value());
    CHECK_FALSE(amber::toolkit::BuildPng(2, 0, vecPixels).has_value());
    CHECK_FALSE(amber::toolkit::BuildPng(2, 3, vecPixels).has_value());
    CHECK_FALSE(amber::toolkit::BuildPng(1, 1, vecPixels).has_value());
}
