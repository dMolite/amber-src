/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    triangle_model.hpp
 * Purpose: Reads the second kind of geometry block: models made of triangles
 *          only, such as characters and invisible volumes.
 * Source:  Format derived from our own analysis, see docs/formats/geometry.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "math/vector.hpp"

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace amber::formats
{

struct STriangleModel
{
    // Header words 0 to 2 and 7 to 9, meaning not known yet.
    std::array<std::uint32_t, 6> uUnknownHeader{};

    std::vector<SVector3> vecPoints;
    // Positions in vecPoints, three per triangle, counter-clockwise.
    std::vector<std::uint32_t> vecIndices;
    // One per triangle.
    std::vector<SVector3> vecFaceNormals;
    // One per index. Some have length 0.
    std::vector<SVector3> vecCornerNormals;
    // Often the corners of the bounding box.
    std::vector<SVector3> vecExtraPoints;
};

// All indices in the result are valid. Returns nothing and a reason in strError
// for damaged data and for other kinds of geometry blocks.
std::optional<STriangleModel> ParseTriangleModel(std::span<const std::uint8_t> data, std::string& strError);

} // namespace amber::formats
