/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    entry_details.hpp
 * Purpose: What the parsers read from one entry of a container, as labelled
 *          text for the properties of the explorer, with the references to
 *          other blocks (object -> geometry and mapping, mapping and polygon
 *          model -> material, region -> objects and value table) in both
 *          directions.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace amber::toolkit
{

struct SEntryField
{
    std::string strLabel;
    std::string strValue;
    // Block ID of the entry the field refers to, if it is in the container.
    std::optional<std::uint32_t> target;
    // Set for a colour (red, green, blue, 0 to 255 each), which the explorer
    // shows as a swatch beside the value.
    std::optional<std::array<std::uint8_t, 3>> colour;
};

struct SEntrySection
{
    std::string strTitle;
    std::vector<SEntryField> vecFields;
};

struct SEntryDetails
{
    // "Entry" with the directory fields, then one section for the content of
    // the block, then "Used by" if other blocks refer to it.
    std::vector<SEntrySection> vecSections;
    // Why the content could not be read; empty if it was read or the type has
    // no parser.
    std::string strError;
};

// For each block, the blocks that refer to it. Reads every object, mapping,
// geometry and region block once.
class CReferenceIndex
{
public:
    explicit CReferenceIndex(const formats::CContainer& container);

    // Block IDs in directory order, each once; empty if nothing refers to uId.
    std::span<const std::uint32_t> GetReferrers(std::uint32_t uId) const;

private:
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> m_referrers;
};

SEntryDetails DescribeEntry(const formats::CContainer& container, const formats::SContainerEntry& entry,
                            const CReferenceIndex& references);

} // namespace amber::toolkit
