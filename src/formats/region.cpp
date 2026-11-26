/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    region.cpp
 * Purpose: Parsing and validation of region blocks.
 * Source:  Format derived from our own analysis, see docs/formats/region.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#include "formats/region.hpp"

#include "formats/binary_read.hpp"

#include <cmath>

namespace amber::formats
{

namespace
{

// The count in front of the records and the value table behind them.
constexpr std::size_t FRAME_SIZE = 8;
constexpr std::size_t RECORD_SIZE = 44;

SVector3 ReadVector(std::span<const std::uint8_t> data, std::size_t uOffset)
{
    return {ReadF32(data, uOffset), ReadF32(data, uOffset + 4), ReadF32(data, uOffset + 8)};
}

bool IsFinite(const SVector3& vector)
{
    return std::isfinite(vector.flX) && std::isfinite(vector.flY) && std::isfinite(vector.flZ);
}

} // namespace

std::optional<SRegion> ParseRegion(std::span<const std::uint8_t> data, std::string& strError)
{
    const auto Fail = [&strError](const char* szReason)
    {
        strError = szReason;
        return std::nullopt;
    };

    if (data.size() < FRAME_SIZE)
    {
        return Fail("region block is too small");
    }
    const std::uint32_t uCount = ReadU32(data, 0);
    if (FRAME_SIZE + std::uint64_t{uCount} * RECORD_SIZE != data.size())
    {
        return Fail("region size does not match its count");
    }

    SRegion region;
    region.vecPlacements.reserve(uCount);
    std::size_t uPos = 4;
    for (std::uint32_t i = 0; i < uCount; ++i, uPos += RECORD_SIZE)
    {
        SPlacement placement{};
        placement.uObjectId = ReadU32(data, uPos);
        placement.uNameKey = ReadU32(data, uPos + 4);
        placement.position = ReadVector(data, uPos + 8);
        placement.rotation = ReadVector(data, uPos + 20);
        placement.flScale = ReadF32(data, uPos + 32);
        placement.uPropertySet = ReadU32(data, uPos + 36);

        if (!IsFinite(placement.position) || !IsFinite(placement.rotation))
        {
            return Fail("placement has an invalid position or rotation");
        }
        if (!std::isfinite(placement.flScale) || placement.flScale <= 0.0F)
        {
            return Fail("placement has an invalid scale");
        }
        // The last value only repeats whether there is a property set.
        if (ReadU32(data, uPos + 40) != (placement.uPropertySet != 0 ? 1U : 0U))
        {
            return Fail("placement contradicts itself about its property set");
        }
        region.vecPlacements.push_back(placement);
    }
    region.uValueTableId = ReadU32(data, uPos);
    return region;
}

} // namespace amber::formats
