/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    scene.hpp
 * Purpose: Reads the blocks of a scene file (.scn): header, the three trees with
 *          their boxes, and the blocks of the objects and of the whole level.
 * Source:  Format derived from our own analysis, see docs/formats/scene.md
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

#pragma once

#include "formats/container.hpp"
#include "math/vector.hpp"

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

namespace amber::formats
{

// Versions of the scene format. The older one stores its object blocks without
// the flags value and its partitions without flags.
constexpr std::uint32_t SCENE_VERSION_OLD = 16;
constexpr std::uint32_t SCENE_VERSION_NEW = 22;

// A rotation as a unit quaternion.
struct SQuaternion
{
    float flW;
    float flX;
    float flY;
    float flZ;
};

// Header block. The values behind the path are not understood and not kept.
struct SSceneHeader
{
    std::uint32_t uVersion;
    // Path of the .grf file of the level.
    std::string strLevelPath;
};

struct SHierarchyNode
{
    std::uint32_t uNodeId;
    // 0 for a root.
    std::uint32_t uParentId;
};

// Bits of the flags of a partition, see the rules in docs/formats/scene.md.
namespace partition_flag
{
constexpr std::uint32_t PRIORITY_MASK = 0x3;
constexpr std::uint32_t ALWAYS = 1U << 4;
constexpr std::uint32_t STATIC = 1U << 8;
constexpr std::uint32_t CACHE_INTERSECTING = 1U << 9;
constexpr std::uint32_t SMALL_STATIC = 1U << 10;
constexpr std::uint32_t OCCLUDER = 1U << 12;
constexpr std::uint32_t TERRAIN = 1U << 13;
} // namespace partition_flag

// The box of one group of a tree.
struct SPartition
{
    // 0 in version 16, which has no flags.
    std::uint32_t uFlags;
    SVector3 centre;
    SVector3 halfSize;
};

// Bits of the flags of a transform that follow from properties of the placement.
namespace transform_flag
{
constexpr std::uint32_t VISIBLE = 1U << 5;
constexpr std::uint32_t CULLING = 1U << 6;
constexpr std::uint32_t SHADOW_CULLING = 1U << 7;
constexpr std::uint32_t CACHE_INTERSECTING = 1U << 9;
constexpr std::uint32_t NO_CACHE = 1U << 11;
} // namespace transform_flag

// Start of most object blocks.
struct STransform
{
    SVector3 position;
    SQuaternion rotation;
    float flScale;
    // 0 in version 16, which has no flags.
    std::uint32_t uFlags;
};

// Size of the transform in the blocks, by version.
constexpr std::size_t TransformSize(std::uint32_t uVersion)
{
    return uVersion == SCENE_VERSION_NEW ? 36 : 32;
}

// Block of a weapon: transform, then the ammunition at the start.
struct SGunBlock
{
    STransform transform;
    std::uint32_t uAmmunition;
};

// Block of a part which is attached to a target.
struct SAttachedBlock
{
    STransform transform;
    // Position minus the position of the target.
    SVector3 offset;
    SQuaternion offsetRotation;
    // CRC32 of the name of the target.
    std::uint32_t uTargetName;
};

// One of the records behind the transform of an animal or of the player.
struct SCreatureRecord
{
    // Row by row.
    std::array<float, 9> matrix;
    std::array<float, 3> flPosition;
};

// Block of an animal (class CAnimal) or of the player. The tail is kept as it
// is, see AnimalActionSlots for what is known about it.
struct SCreatureBlock
{
    STransform transform;
    // Nine floats in version 22 (hit points and so on), eight in version 16.
    std::vector<float> vecHead;
    std::vector<SCreatureRecord> vecRecords;
    // 868 bytes for an animal and 236 for the player in version 22.
    std::vector<std::uint8_t> vecTail;
};

// A slot of the action table in the tail of an animal. Its word has bit 2 set
// exactly when the placement has one of the properties named here set to true.
struct SAnimalActionSlot
{
    std::size_t uTailOffset;
    // Names of the properties, separated by a space.
    const char* szProperties;
};

std::span<const SAnimalActionSlot> AnimalActionSlots();

// The classes of triggers differ in the bytes behind the common part.
struct STriggerLayout
{
    // Property FireExpression is present: 64 bytes at the start.
    bool bFireExpression;
    // The trigger itself or one of its actions has an ActionType of 22 or 28:
    // 4 bytes at the end.
    bool bActionTail;
    // Size of the part which depends on the class, see TriggerClassSize.
    std::size_t uClassSize;
    // CSequenceTrigger: 4 bytes in front of the common part.
    bool bSequenceWord;
};

// Returns the layout for the class name of the placement, for example
// "CLocationTrigger". Returns nothing if the name does not end in "Trigger".
std::optional<STriggerLayout> TriggerLayoutForClass(std::string_view strClass, bool bFireExpression, bool bActionTail);

struct STriggerBlock
{
    // The expression in postfix order: 0 a name, 4 a name with @, 2 an operator.
    // The integers after the expression are memory that was never cleared and
    // are kept as they are. Only valid with a FireExpression.
    std::array<std::uint32_t, 16> expression;
    bool bHasExpression;
    // The common part of 28 bytes.
    std::uint32_t uUnknown0;
    std::int32_t iFireCount;
    std::int32_t iMinusOne;
    float flMinusOne;
    std::array<std::uint32_t, 3> uLastWords;
    // The bytes of the part which depends on the class, not understood.
    std::vector<std::uint8_t> vecClassData;
    std::uint32_t uSequenceWord;
    std::uint32_t uActionTail;
};

// The camera at the start of the level, block 80A9DC71.
struct SCameraBlock
{
    SVector3 position;
    SQuaternion rotation;
    // Size of the window in pixels.
    float flWindowWidth;
    float flWindowHeight;
    // Nearest and farthest distance that is drawn.
    float flNear;
    float flFar;
    // Tangent of half the angle of view and ratio of width to height.
    float flTanHalfAngle;
    float flAspect;
    float flFocalLength;
    // All 31 floats as they are stored.
    std::array<float, 31> flRaw;
};

// Settings of the terrain at the start, block Terrain.
struct STerrainSettings
{
    float flPixelTolerance;
    float flPixelToleranceFar;
    float flNoTextureDistance;
    float flNoDynamicTextureDistance;
    std::array<std::uint32_t, 18> uRaw;
};

// One block with a hexadecimal name. The name is a number, mostly the CRC32 of
// the name of a placement.
struct SSceneBlock
{
    std::uint32_t uNumber;
    std::uint32_t uEntryId;
};

enum class ETree : std::uint32_t
{
    HIERARCHY,
    TRIGGER,
    TERRAIN,
};

// A group of a tree with its box. Groups are the nodes with children that are
// neither a placement nor a block.
struct SSceneGroup
{
    ETree tree;
    std::uint32_t uNodeId;
    SPartition partition;
};

struct SScene
{
    SSceneHeader header;
    std::vector<SHierarchyNode> vecHierarchy;
    std::vector<SHierarchyNode> vecTriggerHierarchy;
    std::vector<SHierarchyNode> vecTerrainHierarchy;
    // One for every group: first those of Hierarchy, then of TriggerHierarchy,
    // then of TerrainHierarchy.
    std::vector<SPartition> vecPartitions;
    std::vector<SSceneBlock> vecBlocks;
    // Block 80A9DC71, if present.
    std::optional<SCameraBlock> camera;
    // CRC32 of the names of the animals, from the block AI System.
    std::vector<std::uint32_t> vecAnimalNames;
    std::optional<STerrainSettings> terrain;
};

// Parsers of single blocks. All return nothing and a reason in strError for data
// that does not fit the format.
std::optional<SSceneHeader> ParseSceneHeader(std::span<const std::uint8_t> data, std::string& strError);

// Checks that all IDs are different and every parent is 0 or one of the IDs.
std::optional<std::vector<SHierarchyNode>> ParseHierarchy(std::span<const std::uint8_t> data, std::string& strError);

std::optional<std::vector<SPartition>> ParsePartitions(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                       std::string& strError);

// Reads the transform at the start of the data, which has to hold at least
// TransformSize bytes.
std::optional<STransform> ParseTransform(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                         std::string& strError);

// A block of exactly a transform: parts of animals and most placements.
std::optional<STransform> ParseTransformBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                              std::string& strError);

std::optional<SGunBlock> ParseGunBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                       std::string& strError);

std::optional<SAttachedBlock> ParseAttachedBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 std::string& strError);

std::optional<SCreatureBlock> ParseCreatureBlock(std::span<const std::uint8_t> data, std::uint32_t uVersion,
                                                 std::string& strError);

std::optional<STriggerBlock> ParseTriggerBlock(std::span<const std::uint8_t> data, const STriggerLayout& layout,
                                               std::string& strError);

std::optional<SCameraBlock> ParseCameraBlock(std::span<const std::uint8_t> data, std::string& strError);

std::optional<std::vector<std::uint32_t>> ParseAiSystem(std::span<const std::uint8_t> data, std::string& strError);

std::optional<STerrainSettings> ParseTerrainSettings(std::span<const std::uint8_t> data, std::string& strError);

// Number of the camera block.
constexpr std::uint32_t CAMERA_BLOCK_NUMBER = 0x80A9DC71;

// Reads everything of a scene file which does not need the level file. The
// container has to be that of a .scn file.
std::optional<SScene> ParseScene(const CContainer& container, std::string& strError);

// Finds the groups of the trees and attaches their boxes. The IDs of leaves are
// the CRC32 of all placement names of the level file and the numbers of the
// blocks of the scene; a node with children that is not one of them is a group.
// Returns nothing if the number of groups differs from the number of boxes.
std::optional<std::vector<SSceneGroup>> FindGroups(const SScene& scene,
                                                   const std::unordered_set<std::uint32_t>& leafIds,
                                                   std::string& strError);

} // namespace amber::formats
