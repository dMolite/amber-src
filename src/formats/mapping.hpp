/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    mapping.hpp
 * Purpose: Reads mapping blocks, which connect a model with its material and,
 *          for triangle models, hold the texture coordinates.
 * Source:  Format derived from our own analysis, see docs/formats/mapping.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

struct SMapping
{
    // Block ID of the material.
    std::uint32_t uMaterialId = 0;

    // The following lists are empty for polygon models, which keep their
    // texture coordinates in the geometry.
    std::vector<SVector2> vecTextureCoordinates;
    // Three per triangle, positions in vecTextureCoordinates. All 0 if there
    // are no texture coordinates.
    std::vector<std::uint32_t> vecIndices;
    // Material slot of every triangle.
    std::vector<std::uint32_t> vecMaterialSlots;
};

// Returns nothing and a reason in strError for damaged data.
std::optional<SMapping> ParseMapping(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
