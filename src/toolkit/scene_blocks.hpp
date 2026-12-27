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
#include "formats/progress.hpp"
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

// How often the triggers fire, negative for always, by the CRC32 of the name of
// the placement. In the game these numbers count, not the FireCount of the
// level file. Blocks that cannot be read are left out.
std::unordered_map<std::uint32_t, std::int32_t> ReadFireCounts(const formats::CContainer& container,
                                                               const std::vector<SSceneBlockInfo>& vecBlocks,
                                                               std::uint32_t uVersion);

// The same from the scene file beside the level file at levelPath, which has the
// same name; level is the open level. Returns nothing and a reason in strError if
// it is missing or cannot be read.
std::optional<std::unordered_map<std::uint32_t, std::int32_t>>
ReadLevelFireCounts(const std::filesystem::path& levelPath, const formats::CContainer& level, std::string& strError);

// A scene file with the names of its blocks, as the explorer shows it.
struct SSceneIndex
{
    formats::SScene scene;
    // The placements of the level file, nothing without it; then strLevelError
    // says why.
    std::optional<SScenePlacements> placements;
    // UTF-8 path of the level file the names come from.
    std::string strLevelPath;
    std::string strLevelError;
    std::vector<SSceneBlockInfo> vecBlocks;
    // The groups of the trees with their boxes; empty if they cannot be found,
    // which needs the level file.
    std::vector<formats::SSceneGroup> vecGroups;

    // The block of the entry, nullptr if the entry is no numbered block.
    const SSceneBlockInfo* FindByEntry(std::uint32_t uEntryId) const;
    const SSceneBlockInfo* FindByNumber(std::uint32_t uNumber) const;
    // The name of a node of a tree or of a CRC32 in a block: a block, a
    // placement or a part. Empty if it is not known.
    std::string NameOf(std::uint32_t uNumber) const;

    // Position in vecBlocks by entry ID and by number.
    std::unordered_map<std::uint32_t, std::size_t> byEntry;
    std::unordered_map<std::uint32_t, std::size_t> byNumber;
};

// Reads the scene and names its blocks with the level file beside it. Without
// that file the scene is read all the same. Returns nothing and a reason in
// strError if the container is no scene. pProgress, if given, gets the parts
// of opening the level file and one for naming, and the reason is
// formats::CANCELED if it is canceled.
std::optional<SSceneIndex> ReadSceneIndex(const formats::CContainer& container, const std::filesystem::path& scenePath,
                                          std::string& strError, formats::CProgress* pProgress = nullptr);

} // namespace amber::toolkit
