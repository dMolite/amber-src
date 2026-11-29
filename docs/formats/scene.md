# Scene files (`.scn`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit little-endian.

A `.scn` file is an uncompressed container, see [container.md](container.md).

## Blocks

Every file has five blocks with readable names. All other blocks are named with a
hexadecimal number.

| Name               | What is known                                         |
|--------------------|-------------------------------------------------------|
| `Header`           | 1348 bytes in every file, see below                   |
| `Partitions`       | boxes of the groups of the trees, see below           |
| `Hierarchy`        | tree, see below                                       |
| `TerrainHierarchy` | tree, see below                                       |
| `TriggerHierarchy` | tree, see below                                       |

## Header block

| Offset  | Meaning                                                          |
|---------|------------------------------------------------------------------|
| `0x000` | unknown: 22 in 9 files, 16 in `TestScnNght.scn`                  |
| `0x004` | file path of a `.grf` file, zero terminated                      |
| `0x504` | unknown, always 1                                                |
| `0x508` | unknown: 0 in 9 files, a float (about 3.13) in `TestScnNght.scn` |
| `0x50C` | unknown: 10 in 9 files, 9 in `TestScnNght.scn`                   |
| `0x510` | unknown: 0 in 9 files, a float (about 5.68) in `TestScnNght.scn` |
| `0x514` | always 0, up to the end of the block                             |

The bytes between the path and offset `0x504` are 0 in 7 files. In 3 files they
hold other values that differ between the files.

Interpretations, not confirmed:

- The path field has a fixed size of 1280 bytes. The values behind the path look
  like memory addresses that were left over when the file was written.
- The value at offset 0 is a version number: the one file with 16 instead of 22
  stores its object blocks without the flags value, see below.

## Hierarchy blocks

A list of pairs of 4 byte values:

| Value | Meaning                                |
|-------|----------------------------------------|
| 0     | ID of a node, unique within the block  |
| 1     | ID of the parent node, or 0 for a root |

Many node IDs are the CRC32 (as in zlib) of the name of a placement of the
matching `.grf` file, see [region.md](region.md):

| Block              | IDs that match a placement name |
|--------------------|---------------------------------|
| `Hierarchy`        | 47821 of 88457                  |
| `TerrainHierarchy` | 25975 of 44625                  |
| `TriggerHierarchy` | 975 of 1330                     |

Of the other IDs, many are the name of a block with a hexadecimal name, and most
of the rest are **groups**: nodes which have children, but no placement name and
no block. Each group has a box in the `Partitions` block.

## Partitions block

| Size    | Meaning                               |
|---------|---------------------------------------|
| 1       | always 1                              |
| 28 * N  | records, 24 * N in version 16         |

| Offset (version 22 / 16) | Type    | Meaning                                  |
|--------------------------|---------|------------------------------------------|
| 0 / absent               | integer | flags                                    |
| 4 / 0                    | 3 float | centre of the box, x, y, z               |
| 16 / 12                  | 3 float | half of the size of the box in x, y, z   |

There is one record for every group. The records take the groups of `Hierarchy`
first, then those of `TriggerHierarchy`, then those of `TerrainHierarchy`, each in
the order in which they appear as nodes in their block. In all 10 files the number
of records is the number of groups (58574 together).

How this was checked:

- A box of a group lies inside the box of its parent group in all 55446 cases
  (within 0.5 units; within 0.01 units in 54710). With the trees in the order of
  the file, 44397 do.
- The box was compared with the models of all placements below the group, put into
  the world as described in [region.md](region.md). It contains them in 38625 of
  39332 cases for `Hierarchy` and in all 355 cases for `TriggerHierarchy`. For
  `TerrainHierarchy` it contains them in x and y in all 18650 cases.
- Many boxes are larger than the models below them, mostly in z.

Flags: bit 4 is set in all records, bit 13 (`0x2000`) exactly in the records of
`TerrainHierarchy`. The meaning of the other bits is not known.

Interpretation: the trees divide the level into nested boxes, so that whole
groups of objects can be skipped, for example while drawing.

## Blocks with hexadecimal names

Each of these blocks holds data of one object of the level. The name is a number
written in hexadecimal digits; 5952 of the 6021 numbers are also node IDs of a
hierarchy block.

### Names

| Number is the CRC32 of      | Blocks |
|-----------------------------|--------|
| a placement name            | 4915   |
| a part name, see below      | 651    |
| not known                   | 455    |

A **part name** is `<part>+<placement>`: the text of a property `Body`, `Head`,
`Tail`, `Hand` or `Foot` of a placement, a `+` and the name of that placement, for
example `$AnneFoot+Anne`.

### Transform

Many blocks start with the position of the object in the world. The layout depends
on the version in the `Header` block:

| Offset | Type    | Version 22 | Version 16 |
|--------|---------|------------|------------|
| 0      | 3 float | position x, y, z | the same |
| 12     | 4 float | rotation as a unit quaternion w, x, y, z | the same |
| 28     | float   | scale      | the same   |
| 32     | integer | flags      | absent     |

So the transform has 36 bytes in version 22 and 32 bytes in version 16. A block
of this size which starts with a transform holds nothing else. Some blocks of
triggers have the same size without holding one.

For all 3880 transforms which belong to a placement name, position and scale are
those of the placement in the `.region` block, and the quaternion is the rotation
`Rz * Ry * Rx` of its three angles, see [region.md](region.md).

645 of the 651 blocks with a part name have the position of their placement. 376
further transforms with unknown numbers lie at the position of a placement of the
class `CAnimal`, mostly two per animal. Interpretation: they are further parts of
the animals; in `testscnnght` four of them are `LFoot` and `RFoot` followed by
`+` and the placement name.

### Flags

| Bit | Agrees with the property | Set in                        |
|-----|--------------------------|-------------------------------|
| 9   | `CacheIntersecting`      | 535 blocks, without exception |
| 11  | `NoCache`                | 4 blocks, without exception   |

The meaning of the other bits is not known. Blocks of parts have the flags
`0x510`.

### Weapons

The blocks of the class `CGun` (and one of a placement without class) have 8 bytes
more than a transform:

| Size | Meaning                  |
|------|--------------------------|
| 4    | amount of ammunition     |
| 4    | always 0                 |

The amount equals the property `MaxAmmo` or `Ammo` in 416 of 437 blocks; 14 differ
and 7 have neither property. Interpretation: it is the ammunition at the start of
the level.

### Animals

The blocks of the class `CAnimal` start with a transform and continue with:

| Offset (version 22 / 16) | Size   | Meaning                             |
|--------------------------|--------|-------------------------------------|
| 36 / 32                  | 36 / 32| unknown values                      |
| 72 / 64                  | 4      | N: number of records                |
| 76 / 68                  | 48 * N | records                             |
| after the records        | 868    | unknown                             |

A record has twelve floats: a 3 x 3 rotation matrix and three further values. All
5546 matrices are orthonormal with determinant 1. N lies between 21 and 35.

Interpretation: the records describe the posture of the parts of the animal, and
the three further values are positions.

### Triggers

Blocks of the classes whose name ends in `Trigger` hold no transform. They consist
of these parts, in this order:

| Size | Present                                     | Content                   |
|------|---------------------------------------------|---------------------------|
| 4    | class `CSequenceTrigger` only               | unknown                   |
| 64   | with the property `FireExpression`          | the expression, see below |
| 28   | always                                      | common part               |
| N    | depends on the class                        | see below                 |
| 4    | with an `ActionType` of 22 or 28            | unknown                   |

The property `ActionType` counts here whether it belongs to the trigger itself or
to one of its groups `Action00`, `Action01` and so on. All 975 trigger blocks have
the size which follows from these rules.

Common part:

| Offset | Type    | Meaning                                                |
|--------|---------|--------------------------------------------------------|
| 0      | integer | 0, with one exception                                  |
| 4      | integer | the property `FireCount`, -1 without it                |
| 8      | integer | -1                                                     |
| 12     | float   | -1.0                                                   |
| 16     | 3 x 4   | 0, with one exception                                  |

The first four values fit all 945 trigger blocks of the files of version 22 and 25
of the 30 in version 16. The other 5, all of the class `CStartTrigger`, differ.

| Class              | N  |
|--------------------|----|
| `CLocationTrigger` | 72 |
| `CTimerTrigger`    | 8  |
| `CStartTrigger`    | 4  |
| other triggers     | 0  |

In the two blocks of `CTimerTrigger`, the 8 bytes are a float between the
properties `MinLowTime` and `MaxLowTime` (3.67 and 3.84) and 0. Interpretation: a
waiting time chosen between these values.

The 64 bytes of an expression start with small numbers which differ with the
operators `!`, `@`, `|` and `&` of the text. Other values look like memory which
was never cleared. How the expression is stored is not understood.

### Other blocks

Blocks of teleports and other classes have other sizes. Their content is not
understood.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SSceneHeaderBlock
{
    std::uint32_t uUnknown0;        // 22 or 16
    char          szLevelPath[1280];// the size is our interpretation
    std::uint32_t uUnknown1;        // 1
    float         flUnknown2;       // 0 in 9 files
    std::uint32_t uUnknown3;        // 10 or 9
    float         flUnknown4;       // 0 in 9 files
    std::uint8_t  uZero[48];
};
static_assert(sizeof(SSceneHeaderBlock) == 1348);

struct SHierarchyNode
{
    std::uint32_t uNodeId;
    std::uint32_t uParentId;        // 0 for a root
};
static_assert(sizeof(SHierarchyNode) == 8);

struct SPartitionRecord             // version 22, after one byte of value 1
{
    std::uint32_t uFlags;           // absent in version 16
    float         flCentre[3];
    float         flHalfSize[3];
};
static_assert(sizeof(SPartitionRecord) == 28);

struct STransform                   // version 22
{
    float         flPosition[3];    // x, y, z
    float         flRotation[4];    // quaternion w, x, y, z
    float         flScale;
    std::uint32_t uFlags;           // absent in version 16
};
static_assert(sizeof(STransform) == 36);

struct SWeaponBlock                 // version 22
{
    STransform    transform;
    std::uint32_t uAmmunition;
    std::uint32_t uZero;
};
static_assert(sizeof(SWeaponBlock) == 44);

struct STriggerCommon
{
    std::uint32_t uUnknown;         // 0
    std::int32_t  iFireCount;       // -1 without the property
    std::int32_t  iMinusOne;
    float         flMinusOne;
    std::uint32_t uZero[3];
};
static_assert(sizeof(STriggerCommon) == 28);

struct SAnimalRecord
{
    float flRotation[9];            // 3 x 3 matrix
    float flUnknown[3];
};
static_assert(sizeof(SAnimalRecord) == 48);
```

## Verification

The numbers above were counted on the 10 `.scn` files. In all hierarchy blocks
every parent ID is 0 or the ID of a node of the same block (134412 pairs).

## Open questions

- Meaning of the unknown values of the `Header` block.
- The other flags of `Partitions`, and why some boxes do not contain their models.
- Hexadecimal blocks: the other flags, the unknown parts of the animal blocks,
  the expressions and the class parts of trigger blocks, the blocks of other
  classes, and the 455 unknown numbers.
- Meaning of the node IDs without a matching name.
