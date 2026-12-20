/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    audio_archive.hpp
 * Purpose: Builds synthetic audio archives (.tpa) for tests.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "support/byte_builder.hpp"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace amber::tests::audio
{

inline constexpr std::size_t HEADER = 24;
inline constexpr std::size_t ENTRY = 56;
inline constexpr std::size_t BLOCK_HEADER = 36;

struct SBlockSpec
{
    std::uint32_t uCompression = 0;
    std::uint32_t uSampleRate = 22050;
    std::uint8_t uBits = 16;
    std::uint8_t uChannels = 1;
    std::uint32_t uStoredSize = 8;
    std::uint32_t uUnpackedSize = 8;
    // Each line: duration and text.
    std::vector<std::pair<std::uint32_t, std::string>> vecLines{};
    // The stored sound data; filler bytes of uStoredSize if empty.
    std::vector<std::uint8_t> vecSoundData{};
};

inline std::vector<std::uint8_t> MakeBlock(const SBlockSpec& spec)
{
    std::vector<std::uint8_t> vecSubtitles;
    if (!spec.vecLines.empty())
    {
        AppendU32(vecSubtitles, 0); // size, set below
        AppendU32(vecSubtitles, static_cast<std::uint32_t>(spec.vecLines.size()));
        for (const auto& [uDuration, strText] : spec.vecLines)
        {
            AppendU32(vecSubtitles, uDuration);
            AppendText(vecSubtitles, strText);
            vecSubtitles.push_back(0);
        }
        AppendU32(vecSubtitles, 0x000B0033); // the bytes after the lines
        SetU32(vecSubtitles, 0, static_cast<std::uint32_t>(vecSubtitles.size() - 4));
    }
    const auto uHeaderSize = static_cast<std::uint32_t>(BLOCK_HEADER + vecSubtitles.size());

    std::vector<std::uint8_t> vecBlock;
    AppendText(vecBlock, "WBOR");
    for (const std::uint32_t uValue :
         {110U, uHeaderSize, spec.uCompression, spec.uStoredSize, spec.uUnpackedSize, spec.uSampleRate})
    {
        AppendU32(vecBlock, uValue);
    }
    vecBlock.push_back(spec.uBits);
    vecBlock.push_back(spec.uChannels);
    vecBlock.push_back(spec.uCompression != 0 ? 1 : 0);
    vecBlock.push_back(0);
    AppendU32(vecBlock, vecSubtitles.empty() ? 0U : 36U);
    vecBlock.insert(vecBlock.end(), vecSubtitles.begin(), vecSubtitles.end());
    if (spec.vecSoundData.empty())
    {
        vecBlock.resize(vecBlock.size() + spec.uStoredSize, 0x11);
    }
    else
    {
        SetU32(vecBlock, 16, static_cast<std::uint32_t>(spec.vecSoundData.size()));
        vecBlock.insert(vecBlock.end(), spec.vecSoundData.begin(), spec.vecSoundData.end());
    }
    return vecBlock;
}

// An archive with the blocks and one entry per block, IDs 100, 101 and so on,
// and an optional sound material table.
inline std::vector<std::uint8_t> MakeArchive(const std::vector<std::vector<std::uint8_t>>& vecBlocks,
                                             std::uint32_t uMaterialRecords = 0)
{
    const auto uCount = static_cast<std::uint32_t>(vecBlocks.size());
    std::size_t uOffset = HEADER + (uCount * ENTRY);
    std::size_t uDataEnd = uOffset;
    for (const auto& vecBlock : vecBlocks)
    {
        uDataEnd += vecBlock.size();
    }

    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue :
         {0x150U, uCount, 24U, uMaterialRecords, static_cast<std::uint32_t>(uDataEnd), uCount})
    {
        AppendU32(vecData, uValue);
    }
    for (std::uint32_t i = 0; i < uCount; ++i)
    {
        AppendU32(vecData, 100 + i);
        AppendU32(vecData, static_cast<std::uint32_t>(uOffset));
        AppendU32(vecData, static_cast<std::uint32_t>(vecBlocks[i].size()));
        AppendF32(vecData, 0.25F);
        AppendF32(vecData, -6.0F);
        vecData.insert(vecData.end(), vecBlocks[i].begin(), vecBlocks[i].begin() + BLOCK_HEADER);
        uOffset += vecBlocks[i].size();
    }
    for (const auto& vecBlock : vecBlocks)
    {
        vecData.insert(vecData.end(), vecBlock.begin(), vecBlock.end());
    }
    vecData.resize(vecData.size() + (uMaterialRecords * 152), 0);
    return vecData;
}

} // namespace amber::tests::audio
