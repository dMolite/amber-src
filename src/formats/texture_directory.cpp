/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    texture_directory.cpp
 * Purpose: Parsing and validation of texture directories.
 * Source:  Format derived from our own analysis, see docs/formats/texture.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/texture_directory.hpp"

#include "formats/binary_read.hpp"

namespace amber::formats
{

namespace
{

constexpr std::size_t HEADER_SIZE = 32;
// First value of every file, probably the version of the format.
constexpr std::uint32_t VERSION = 0x130;
constexpr std::size_t RECORD_SIZE = 56;
// Size, number of colours and ID in front of the colours, one value behind.
constexpr std::size_t PALETTE_HEAD = 12;
constexpr std::size_t PALETTE_FRAME = 16;

STextureRecord ReadRecord(std::span<const std::uint8_t> data, std::size_t uPos)
{
    const auto Value = [&](std::size_t uIndex) { return ReadU32(data, uPos + uIndex * 4); };
    return {Value(1), Value(2), Value(3), Value(4), Value(5), Value(6), Value(10), Value(12), Value(13)};
}

} // namespace

std::optional<STextureDirectory> ParseTextureDirectory(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() < HEADER_SIZE)
    {
        return Fail("texture directory is too small");
    }
    if (ReadU32(data, 0) != VERSION)
    {
        return Fail("texture directory has an unknown version");
    }
    const std::uint32_t uRecordOffset = ReadU32(data, 8);
    const std::uint32_t uRecordCount = ReadU32(data, 12);
    const std::uint32_t uPaletteOffset = ReadU32(data, 16);
    const std::uint32_t uPaletteCount = ReadU32(data, 20);
    if (uRecordOffset > data.size() || std::uint64_t{uRecordCount} * RECORD_SIZE != data.size() - uRecordOffset)
    {
        return Fail("texture records do not match the file size");
    }
    if (uPaletteOffset < HEADER_SIZE || uPaletteOffset > uRecordOffset)
    {
        return Fail("palettes lie outside their area");
    }

    STextureDirectory directory;
    std::size_t uPos = uPaletteOffset;
    for (std::uint32_t i = 0; i < uPaletteCount; ++i)
    {
        // The palettes end where the records start.
        if (uRecordOffset - uPos < PALETTE_FRAME)
        {
            return Fail("palettes lie outside their area");
        }
        const std::uint32_t uSize = ReadU32(data, uPos);
        const std::uint32_t uColourCount = ReadU32(data, uPos + 4);
        if (uSize > uRecordOffset - uPos || uSize != PALETTE_FRAME + std::uint64_t{uColourCount} * 4)
        {
            return Fail("palette size does not match its colours");
        }
        SPalette palette{ReadU32(data, uPos + 8), std::vector<std::uint32_t>(uColourCount)};
        for (std::uint32_t j = 0; j < uColourCount; ++j)
        {
            palette.vecColours[j] = ReadU32(data, uPos + PALETTE_HEAD + std::size_t{j} * 4);
        }
        directory.vecPalettes.push_back(std::move(palette));
        uPos += uSize;
    }

    directory.vecRecords.reserve(uRecordCount);
    for (std::uint32_t i = 0; i < uRecordCount; ++i)
    {
        const std::size_t uRecord = uRecordOffset + std::size_t{i} * RECORD_SIZE;
        if (ReadU32(data, uRecord) != RECORD_SIZE)
        {
            return Fail("texture record has an unknown size");
        }
        directory.vecRecords.push_back(ReadRecord(data, uRecord));
    }
    return directory;
}

} // namespace amber::formats
