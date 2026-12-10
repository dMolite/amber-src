/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene_blocks.hpp
 * Purpose: Names and kinds of the blocks of a scene file (.scn), found with the
 *          placements of its level file, and reading a block by its kind.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "formats/region.hpp"
#include "formats/scene.hpp"
#include "formats/value_table.hpp"

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <variant>
#include <vector>

namespace amber::toolkit
{

// What the level file says about one placement, as far as the scene needs it.
struct SScenePlacement
{
    std::string strName;
    // Property Class, empty if the placement has none.
    std::string strClass;
    // The layout of a trigger block depends on these, see STriggerLayout.
    bool bFireExpression = false;
    bool bActionTail = false;
};

// The names a level file gives to the blocks of its scene.
struct SScenePlacements
{
    // By the CRC32 of the name of the placement.
    std::unordered_map<std::uint32_t, SScenePlacement> placements;
    // Parts of placements, "<part>+<placement>" such as "$AnneFoot+Anne", by
    // their CRC32. The part is the text of a property Body, Head, Tail, Hand or
    // Foot.
    std::unordered_map<std::uint32_t, std::string> parts;
};

// The level file of a scene. The scene names it with a path of the developers,
// such as "M:\Island\Beach\Candidate\be.grf"; the file has to lie next to the
// scene, its name possibly in another case.
std::optional<std::filesystem::path> FindSceneLevel(const std::filesystem::path& scenePath,
                                                    std::string_view strLevelPath, std::string& strError);

// Reads the placements from the region and the value table of a level file.
std::optional<SScenePlacements> ReadScenePlacements(const formats::CContainer& level, std::string& strError);

// The placements of region, named by the name table of level, with their
// properties from table.
SScenePlacements CollectScenePlacements(const formats::CContainer& level, const formats::SRegion& region,
                                        const formats::SValueTable& table);

// Where the name of a block comes from.
enum class ESceneName
{
    PLACEMENT,
    PART,
    // A block of the whole level, such as "Player" or "Terrain".
    LEVEL,
    UNKNOWN,
};

enum class ESceneBlockKind
{
    // Only a transform: most placements and parts.
    TRANSFORM,
    PLAYER,
    ANIMAL,
    GUN,
    ATTACHED,
    TRIGGER,
    CAMERA,
    AI_SYSTEM,
    TERRAIN,
    // Content not understood.
    OTHER,
};

// "transform", "trigger" and so on.
std::string_view SceneBlockKindName(ESceneBlockKind kind);

struct SSceneBlockInfo
{
    formats::SSceneBlock block;
    // Empty if the name is not known.
    std::string strName;
    ESceneName nameSource = ESceneName::UNKNOWN;
    // Class of the placement, empty for other blocks.
    std::string strClass;
    ESceneBlockKind kind = ESceneBlockKind::OTHER;
    // Set for ESceneBlockKind::TRIGGER.
    std::optional<formats::STriggerLayout> triggerLayout;
};

// One entry for every block of scene, in the same order. Without pPlacements (no
// level file) only the blocks of the whole level and the camera are named, and
// blocks with the size of a transform count as one.
std::vector<SSceneBlockInfo> NameSceneBlocks(const formats::CContainer& container, const formats::SScene& scene,
                                             const SScenePlacements* pPlacements);

// The IDs of the leaves of the trees for formats::FindGroups: the CRC32 of all
// placement names and the numbers of all blocks.
std::unordered_set<std::uint32_t> SceneLeafIds(const formats::SScene& scene, const SScenePlacements& placements);

// The content of a block by its kind; std::monostate for OTHER. The AI system
// gives the CRC32 of the names of the animals.
using SceneBlockContent = std::variant<std::monostate, formats::STransform, formats::SCreatureBlock, formats::SGunBlock,
                                       formats::SAttachedBlock, formats::STriggerBlock, formats::SCameraBlock,
                                       std::vector<std::uint32_t>, formats::STerrainSettings>;

// Returns nothing and a reason in strError if the data does not fit the kind.
std::optional<SceneBlockContent> ParseSceneBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 const SSceneBlockInfo& info, std::string& strError);

} // namespace amber::toolkit
