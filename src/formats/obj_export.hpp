/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    obj_export.hpp
 * Purpose: Writes parsed models as Wavefront OBJ text with a matching MTL file,
 *          so that other programs can open them.
 * Source:  General knowledge of the OBJ and MTL text formats; what the model
 *          data means is described in docs/formats/geometry.md and mapping.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include <array>
#include <span>
#include <string>
#include <string_view>

namespace amber::formats
{

struct SGeometry;
struct SMapping;
struct STriangleModel;

// One slot of a material, as the MTL file names it ("slot0", "slot1", ...).
struct SObjSlot
{
    // Path of the picture as it is to be written in the file, empty if the slot
    // has no texture.
    std::string strTexture;
    // Colour of the slot, 0 to 1 each. Not used for a slot with a texture, which
    // is shown as it is.
    std::array<float, 3> colour;
};

// The MTL file for the slots of a material.
std::string BuildMtl(std::span<const SObjSlot> slots);

// Writes the model as it is: the coordinates keep the axes of the game (Z up),
// the faces keep their order of corners, the texture coordinates are not
// changed. strMaterialFile is the name of the MTL file, empty for a model
// without material. The faces are grouped by material slot.
std::string BuildObj(const SGeometry& geometry, std::string_view strName, std::string_view strMaterialFile);

// pMapping may be nullptr. A mapping that does not fit the model is ignored, as
// the viewer does.
std::string BuildObj(const STriangleModel& model, const SMapping* pMapping, std::string_view strName,
                     std::string_view strMaterialFile);

} // namespace amber::formats
