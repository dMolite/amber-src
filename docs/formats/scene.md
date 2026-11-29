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
| `0x000` | version: 22 in 9 files, 16 in `TestScnNght.scn`, see below       |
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

All 134412 nodes of the three blocks fall into these kinds:

| Node                                                    | Count |
|---------------------------------------------------------|-------|
| name of a placement (4193 of them have children)        | 74771 |
| **group**: has children, no placement name and no block | 58574 |
| a part name, see below                                  | 651   |
| name of another block with a hexadecimal name           | 386   |
| none of these                                           | 30    |

Each group has a box in the `Partitions` block. The 30 other nodes are leaves of
`Hierarchy`, three per file, with 8 different numbers.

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
`TerrainHierarchy`. In the groups of `Hierarchy` in version 22 (39096 with a
placement below them), bit 9 is set exactly when at least one placement below the
group has `CacheIntersecting` = true. The meaning of the other bits is not known.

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
| a name of the whole level   | 40     |
| not known                   | 415    |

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

Compared on 3517 blocks of version 22 with a placement name and flags other
than 0:

| Bit | Set when the placement          | Set in      | Exceptions |
|-----|---------------------------------|-------------|------------|
| 6   | has the property `Culling`      | 830 blocks  | none       |
| 7   | has the property `ShadowCulling`| 770 blocks  | none       |
| 9   | has `CacheIntersecting` = true  | 535 blocks  | none       |
| 11  | has `NoCache` = true            | 4 blocks    | none       |
| 5   | has not `Visible` = false       | 3516 blocks | none, but only one block lacks the bit |

Bits 8, 10 and 13 are set in almost all blocks; most blocks without them belong to
the class `CEntityWater`. The meaning of bits 12 and 16 is not known. Blocks of
parts have the flags `0x510`.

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
| 36 / 32                  | 36 / 32| floats, see below                   |
| 72 / 64                  | 4      | N: number of records                |
| 76 / 68                  | 48 * N | records                             |
| after the records        | 868    | unknown                             |

In version 22 the nine floats agree with properties of the placement in all 205
blocks which have the property:

| Offset             | Property       |
|--------------------|----------------|
| 36, 40, 44, 60, 64 | `HitPoints`    |
| 48                 | `ReallyDie`    |
| 52, 68             | `Regeneration` |
| 56                 | `DieRate`; 1.0 in the blocks of placements without it |

Interpretation: this is the state of health of the animal at the start. Why some
values are stored several times is not known.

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

#### Expression

The property `FireExpression` is a text such as `A`, `!@A & !@B` or `A | B`. Its
64 bytes are 16 integers. They start with the expression in postfix order, with
one integer for every name and every operator:

| Integer | Stands for              |
|---------|-------------------------|
| 0       | a name                  |
| 4       | a name preceded by `@`  |
| 2       | an operator: `!`, `&` or `\|` |

For example `!@A & @B` gives A, `!`, B, `&`, that is `4 2 4 2`. This fits all 117
expressions, with `!` before `&` before `|` and equal operators taken from left to
right; none is longer than 14 integers. The operators are not told apart here, and
the names are not stored, so the text of the property is needed to read the list.

The integers behind the list look like memory which was never cleared.

Names with and without `@` refer to different kinds of triggers:

| Property of the trigger referred to | With `@` (117 references) | Without (108) |
|-------------------------------------|---------------------------|---------------|
| has `ObjectInTrigger`               | 96 %                      | 1 %           |
| has `FireCount`                     | 2 %                       | 92 %          |

A plain name mostly refers to a trigger which fires once, a name with `@` to a
trigger without a count which watches whether an object is inside it. For example
`!@TrigElevUp-00&!@TrigElevDown-00` belongs to the lock of a lift.
Interpretation: a plain name is true once that trigger has fired, `@` asks whether
its condition holds at this moment.

### Blocks of the whole level

Four blocks of every file have a name which belongs to no placement. The names
were found by trying words of general use with the CRC32.

| Name           | Size                       | What is known                |
|----------------|----------------------------|------------------------------|
| `Player`       | 1368, 1300 in version 16   | the player, see below        |
| `AI System`    | `64 + 4 * N`               | list of the animals          |
| `Terrain`      | 72                         | settings of the terrain      |
| `Audio Daemon` | 36                         | unknown                      |

- **`Player`** is laid out like the block of an animal, with 22 records. 236 bytes
  follow the records (176 in version 16). Its position is that of the placement of
  the class `Player` in 8 files; it differs by 0.005 in `testscene` and by 3.8 in
  `testscnnght`.
- **`AI System`** has N at offset 60, followed by N integers from offset 64. In
  all 10 files they are the CRC32 of the names of all placements of the class
  `CAnimal`, 207 together.
- **`Terrain`** holds the float 230.0 at the offsets 36 and 40, the value of
  `TrrNoTextureDist` and `TrrNoDynTextureDist` of the start trigger of the
  terrain. Other floats of the block do not agree with that trigger in most files.

### Block `5DF133BB`

Every file has a block of this name; the text behind the number is not known. It
is a list of records about movable objects, with `161 + 88 * N` bytes.

| Size   | Meaning                  |
|--------|--------------------------|
| 1      | always 2                 |
| 4      | N: number of records     |
| 88 * N | records                  |
| 156    | trailer                  |

| Offset in a record | Type    | Meaning                          |
|--------------------|---------|----------------------------------|
| 0                  | integer | CRC32 of a placement name        |
| 4                  | integer | unknown, mostly 0                |
| 8                  | integer | flags, mostly 16 or 32           |
| 12                 | float   | unknown, mostly 0                |
| 16                 | 24 bytes| unknown                          |
| 40                 | 3 float | a position, see below            |
| 52                 | 4 float | a unit quaternion                |
| 68                 | float   | unknown                          |
| 72                 | 4 float | a unit quaternion                |

All 1688 records of the 10 files name a placement. Counted per file there are 1025
different names, 1024 of which belong to placements with `Moveable` = true. Most
names have one or two records. The three values of the position lie below 100 in
1672 records. 431 names belong to weapons, and for them records with the flags 16
(428) and 32 (424) are about equally frequent.

The trailer holds the CRC32 of `Player` at offset 8, and at the offsets 44, 80
and 116 the numbers of three further blocks.

Interpretation: the records say how the player holds an object, with position and
rotation of the grip.

### Attached objects

The blocks of the class `CEntityAttached` have 64 bytes, in version 22 without a
flags value:

| Offset | Type     | Meaning                                                    |
|--------|----------|------------------------------------------------------------|
| 0      | 32 bytes | position, rotation and scale as in a transform             |
| 32     | 3 float  | position minus the position of the target                  |
| 44     | 4 float  | a quaternion; (1, 0, 0, 0) in all blocks                   |
| 60     | integer  | CRC32 of the name of the target, the property `Target`     |

This fits all 4 blocks, which are in the level `lab`.

### Block `454D9C65`

The 9 files of version 22 have a block of this name with 1280 bytes: 40 records of
32 bytes, each a position (x, y, 0), the quaternion (1, 0, 0, 0) and the scale 1.
Every record has the x and y (within 0.05) of one placement whose name starts with
`TrnObj_BloodSplat` or `TrnObj_BloodStreak`, 20 of each. Interpretation: places
for marks of blood which the game uses while running.

### Other blocks

- **Settings:** every file has a block `4C56C6CC` of `232 + 28 * M` bytes, M
  being 2 to 67. At the offsets 172 to 187 it has four floats. In `testscnnght`
  they are the values `Scale`, `FogFar`, `FogNear` and `Height` of its sky, see
  [atmosphere.md](atmosphere.md); the other files hold 0.055, 0.95, 0.75 and
  1000, which is not what their sky has. What the M parts stand for is not known.
- **Teleports** have 4 bytes, apparently memory which was never cleared, and the
  4 blocks of the class `CWaterDisturbance` hold 0.
- The content of further blocks is not understood.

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

#pragma pack(push, 1)
struct SObjectListHeader            // block 5DF133BB
{
    std::uint8_t  uKind;            // 2
    std::uint32_t uRecordCount;     // N
};
static_assert(sizeof(SObjectListHeader) == 5);
#pragma pack(pop)

struct SAttachedBlock
{
    float         flPosition[3];
    float         flRotation[4];    // quaternion w, x, y, z
    float         flScale;
    float         flOffset[3];      // to the target
    float         flOffsetRotation[4];
    std::uint32_t uTargetName;      // CRC32
};
static_assert(sizeof(SAttachedBlock) == 64);

struct SObjectListRecord
{
    std::uint32_t uPlacementName;   // CRC32
    std::uint32_t uUnknown0;
    std::uint32_t uFlags;
    float         flUnknown1;
    std::uint8_t  uUnknown2[24];
    float         flPosition[3];
    float         flRotation[4];    // unit quaternion
    float         flUnknown3;
    float         flRotation2[4];   // unit quaternion
};
static_assert(sizeof(SObjectListRecord) == 88);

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
  the class parts of trigger blocks, the blocks of other classes and of most of
  the level blocks, and the 415 unknown numbers.
- The names of 30 hierarchy nodes.
