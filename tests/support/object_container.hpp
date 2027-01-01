/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    object_container.hpp
 * Purpose: A small container with one complete object: its triangle model,
 *          mapping and material, for the tests of everything that follows the
 *          references between these blocks.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "support/byte_builder.hpp"
#include "support/triangle_block.hpp"

#include <doctest/doctest.h>

#include <cstdint>
#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace amber::tests
{

// Block IDs and keys of MakeObjectContainer.
struct SObjectContainerIds
{
    static constexpr std::uint32_t OBJECT = 1;
    static constexpr std::uint32_t GEOMETRY = 2;
    static constexpr std::uint32_t MAPPING = 3;
    static constexpr std::uint32_t MATERIAL = 4;
    // A material that no mapping uses.
    static constexpr std::uint32_t LONE_MATERIAL = 5;
    static constexpr std::uint32_t OBJECT_KEY = 10;
    static constexpr std::uint32_t TEXTURE_KEY = 11;
};

inline std::vector<std::uint8_t> MakeWords(std::initializer_list<std::uint32_t> values)
{
    std::vector<std::uint8_t> vecData;
    for (const std::uint32_t uValue : values)
    {
        AppendU32(vecData, uValue);
    }
    return vecData;
}

// Two texture coordinates, the first of them flU and 0.25, and one triangle in
// slot 0.
inline std::vector<std::uint8_t> MakeMappingBlock(std::uint32_t uMaterialId, float flU = 0.5F)
{
    std::vector<std::uint8_t> vecMapping = MakeWords({uMaterialId, 2U, 1U});
    AppendFloats(vecMapping, {flU, 0.25F, 1.0F, 0.0F});
    for (const std::uint32_t uWord : {0U, 1U, 0U, 0U})
    {
        AppendU32(vecMapping, uWord);
    }
    return vecMapping;
}

// One slot with the color 10, 20, 30.
inline std::vector<std::uint8_t> MakeMaterialBlock(std::uint32_t uTextureKey)
{
    std::vector<std::uint8_t> vecMaterial = MakeWords({1U, uTextureKey, 0U, 0U, 10U, 20U, 30U});
    vecMaterial.resize(vecMaterial.size() + 20);
    return vecMaterial;
}

// The object "Rock01" with the triangle of MakeTriangleBlock, a mapping with
// two texture coordinates that puts the triangle into slot 0, and a material
// whose one slot has the color 10, 20, 30 and names a texture.
inline formats::CContainer MakeObjectContainer()
{
    using SIds = SObjectContainerIds;
    const std::vector<std::uint8_t> vecMaterial = MakeMaterialBlock(SIds::TEXTURE_KEY);

    const auto Type = [](formats::EBlockType eType) { return static_cast<std::uint32_t>(eType); };
    const std::vector<formats::SContainerBlock> vecBlocks = {
        {SIds::OBJECT_KEY, Type(formats::EBlockType::OBJECT), SIds::OBJECT,
         MakeWords({SIds::OBJECT_KEY, SIds::GEOMETRY, SIds::MAPPING, 0U, 0U, 0U, 0U})},
        {SIds::OBJECT_KEY, Type(formats::EBlockType::GEOMETRY), SIds::GEOMETRY, MakeTriangleBlock()},
        {SIds::OBJECT_KEY, Type(formats::EBlockType::MAPPING), SIds::MAPPING, MakeMappingBlock(SIds::MATERIAL)},
        {SIds::OBJECT_KEY, Type(formats::EBlockType::MATERIAL), SIds::MATERIAL, vecMaterial},
        {SIds::OBJECT_KEY, Type(formats::EBlockType::MATERIAL), SIds::LONE_MATERIAL, vecMaterial},
    };
    const std::vector<formats::SContainerName> vecNames = {{SIds::OBJECT_KEY, 0, "Rock01"},
                                                           {SIds::TEXTURE_KEY, 0, "Map\\as\\Rock.bmp"}};
    std::string strError;
    auto data = formats::BuildContainer(vecBlocks, vecNames, strError);
    REQUIRE_MESSAGE(data.has_value(), strError);
    auto container = formats::CContainer::Parse(std::move(*data), strError);
    REQUIRE_MESSAGE(container.has_value(), strError);
    return std::move(*container);
}

} // namespace amber::tests
