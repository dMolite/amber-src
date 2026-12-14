/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    level.hpp
 * Purpose: Opens level files (.grf and .scn) and reads the objects in them:
 *          the steps every tool and the viewer need before they do their work.
 * Source:  Format derived from our own analysis, see docs/formats/container.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/geometry.hpp"
#include "formats/mapping.hpp"
#include "formats/material.hpp"
#include "formats/progress.hpp"
#include "formats/triangle_model.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace amber::toolkit
{

// The container data of a level file, unpacked if the file is packed with
// SZDD. pbPacked, if given, tells whether it was. Returns nothing and a reason
// in strError.
std::optional<std::vector<std::uint8_t>> ReadLevelData(const std::filesystem::path& path, std::string& strError,
                                                       bool* pbPacked = nullptr,
                                                       formats::CProgress* pProgress = nullptr);

// Reads, unpacks and parses a level file. Returns nothing and a reason in
// strError. pProgress, if given, gets a part for each of these, and the
// reason is formats::CANCELED if it is canceled.
std::optional<formats::CContainer> OpenLevel(const std::filesystem::path& path, std::string& strError,
                                             formats::CProgress* pProgress = nullptr);

// The entry with this block ID if it has the type, else nullptr.
const formats::SContainerEntry* FindBlock(const formats::CContainer& container, std::uint32_t uId,
                                          formats::EBlockType type);

// The region of a level, nullptr if it has none. A level has one region.
const formats::SContainerEntry* FindRegion(const formats::CContainer& level);

// The model of an object, which is exactly one of the two kinds.
struct SObjectModel
{
    std::optional<formats::SGeometry> polygons;
    std::optional<formats::STriangleModel> triangles;
    // Objects without a mapping have no material, for example trigger volumes.
    std::optional<formats::SMapping> mapping;
};

// Returns nothing if the object block, its geometry or the kind of its model is
// not understood. A mapping that cannot be read is left out.
std::optional<SObjectModel> ReadObjectModel(const formats::CContainer& container,
                                            const formats::SContainerEntry& object);

// The object whose model shows entry: the object itself, or the first object
// whose geometry or mapping it is, or whose mapping uses it as material.
// nullptr for other blocks and blocks no object uses.
const formats::SContainerEntry* FindModelObject(const formats::CContainer& container,
                                                const formats::SContainerEntry& entry);

// Returns nothing if there is no material block with this ID or it cannot be
// read.
std::optional<formats::SMaterial> ReadMaterial(const formats::CContainer& container, std::uint32_t uMaterialId);

} // namespace amber::toolkit
