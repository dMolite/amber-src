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

What was tried for the values at `0x508` to `0x510` of `testscnnght`, without
result: the float 3.134 is also in the block `AI System` at the offsets 8 and 12,
in this file only. The other bytes before offset 60 of that block are 0 in all
files, except one word at offset 4 which differs in each file and looks like
memory that was never cleared. Neither value is a property of a placement, a value
of the camera or `Player` block, or their distance, and 5.679 is nowhere else in
the file. The counts of blocks, names and entry types do not give 10 or 9.

Interpretations, not confirmed:

- The path field has a fixed size of 1280 bytes. The values behind the path look
  like memory addresses that were left over when the file was written: they are
  in the ranges `0x00A6xxxx`, `0x7FExxxxx`, `0x8xxxxxxx` and `0xBFF7xxxx`, and the
  3 files which have them (`as`, `be`, `testscene`) share the same pattern of
  small values between them.
- The values at `0x508` to `0x510` may be left over from memory in the same way,
  which would fit that only the older file has them.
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
`Hierarchy`, three per file, with 8 different numbers:

- The first three nodes of `Hierarchy` are roots without children in all 10 files:
  the node of the `Player` block (`9FB57F53`, see below), `28D021A3` and a third
  number. The `Player` node is first in `testscene` and `testscnnght`, second in
  the other 8 files, and the third number takes the other of the two places. It is
  `0B1669F4` in `as` and `as2`, `35743AF2` in `be`, `sum`, `testscene` and
  `testscnnght`, and a different one in each of `ij`, `it`, `jr` and `lab`.
- `32C8CE54` is in every file a leaf inside a group which has exactly two children;
  the group is not a placement, and the other child is a different one in every
  file.

None of the 8 numbers has a block. Two are the CRC32 of a text in the program,
`trespass.exe`: `28D021A3` of `RPA-Con` and `32C8CE54` of `PRS-RPA-Con`. The other 6 are
not, and neither are they the CRC32 of a string of the `.grf` files, of the names in the
containers or of the path in the `Header` block, nor of two such strings or words of
general use joined by a space, `+`, `_`, `-` or `/`. Their names are not known.

The box of the group of `32C8CE54` shows where this node is. In all 10 files it
contains the box x -27.63 to -22.37, y 47.25 to 52.75, z 14.17 to 19.83 (center
(-25.0, 50.0, 17.0), half size 2.63, 2.75, 2.83), and on at least one side of
every axis the sides are the same: the other child of the group is a different
placement in every file (a palm, a pillar, a light, a trigger), so these sides
are those of `32C8CE54`. No placement lies there and no model has this size.
Interpretation: the node is an object which the game creates by itself at a
fixed position, and the tree put it into a group by its place. The two other
leaves have no group and no box.

## Partitions block

| Size    | Meaning                               |
|---------|---------------------------------------|
| 1       | always 1                              |
| 28 * N  | records, 24 * N in version 16         |

| Offset (version 22 / 16) | Type    | Meaning                                  |
|--------------------------|---------|------------------------------------------|
| 0 / absent               | integer | flags                                    |
| 4 / 0                    | 3 float | center of the box, x, y, z               |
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

The 654 groups of `Hierarchy` whose box misses a model by more than 0.5 units
(counted again with the vertices of the models) are almost all in one level: 645
are in `jr` and 9 in `sum`. In all of them the worst model is a clump of
vegetation (`VClump…`) with a scale of 7 to 17, and it sticks out by 0.11 to
0.15 times its scale, that is 1 to 2 units. Why the box is smaller there is not
known.

### Flags

Bit 4 is set in all records, bit 13 (`0x2000`) exactly in the records of
`TerrainHierarchy`. The other bits are set in the records of `Hierarchy` in
version 22 only. In these rules, the **leaves** of a group are all nodes below it
at any depth that are not groups themselves: placements, part names and other
blocks, and the children of placements. All rules hold in all 39328 groups of
`Hierarchy` in the 9 files of version 22:

| Bit   | Set when                                                                  |
|-------|---------------------------------------------------------------------------|
| 0, 1  | a number 0 to 3: the smallest `Priority` of the leaves, if every leaf is a placement with this property, otherwise 0 |
| 8     | no placement below has `Anim00`, `NoCache` = true, `AlphaChannel` or the class `CEntityWater` |
| 9     | at least one placement below has `CacheIntersecting` = true               |
| 10    | bit 8 is set and the group has at most 20 leaves                          |
| 12    | see below                                                                 |

`Priority` has the values 1, 2 and 3 in the placements. Bit 12 is set in 1166
groups. It is set in every one of the 795 groups with a placement whose model name
contains `cclusion` (`Occlusion01`, `POcclusion02`, `occlusion8` and so on), and
never in a group of one single placement of another model. 371 further groups have it
and the reason is not known; many of them contain doors or buildings, but the
same models are also found in groups without the bit.

Interpretation: bit 8 marks a group of objects which do not change, so that they
can be handled as a whole, and bit 10 limits that to small groups. Bit 12 would
mean that a group can hide what is behind it.

In `TriggerHierarchy` (344 groups, all of `CLocationTrigger`), bits 0, 1, 9 and 12
are 0 as the rules say for bits 0, 1 and 9. Bits 8 and 10 are set together in 61
groups and bit 8 alone in one, and no property of the triggers tells them apart;
the rules of the table do not fit there. The records of `TerrainHierarchy` have
only the bits 4 and 13.

Interpretation: the trees divide the level into nested boxes, so that whole
groups of objects can be skipped, for example while drawing.

### What a group holds

Every group has at least one leaf below it. The leaves are of two kinds:

| Leaves below the group                             | Groups |
|----------------------------------------------------|--------|
| placements of the `.grf`, in `Hierarchy`           | 39332  |
| placements of the `.grf`, in `TerrainHierarchy`    | 18650  |
| placements of the `.grf`, in `TriggerHierarchy`    | 355    |
| only blocks of the `.scn`, no placement            | 237    |

The 237 groups of the last row are all in `Hierarchy`. They have 2 to 5 leaves
(3 in 175 groups) and small boxes with a half size of about 0.1 to 0.8. Their
leaves are the parts of animals: blocks with a part name such as
`Head+RaptorB006-01`, and unnamed transforms of 36 bytes, see
[Transform](#transform). 184 of the 207 animals have such a group.

A group of parts is not a child of its animal: the placements of the class
`CAnimal` have no children in `Hierarchy` in any file, and the parent of the group
is in all but 16 cases another group. The group stands in the tree by its place,
like any other. The placement of the animal is somewhere else in the tree.

Interpretation: a group is a box around a part of the level, and it describes all
nodes below it, since its flags and its box sum up what is below, see
[Flags](#flags). It may be filled with placements of the level file, or with
objects which exist while the game runs and which the `.scn` stores as blocks.
A tool can tell the two apart by the leaves of the group.

## Blocks with hexadecimal names

Each of these blocks holds data of one object of the level. The name is a number
written in hexadecimal digits; 5952 of the 6021 numbers are also node IDs of a
hierarchy block.

### Names

| Number is the CRC32 of      | Blocks |
|-----------------------------|--------|
| a placement name            | 4915   |
| a part name, see below      | 651    |
| a name of the whole level   | 79     |
| not known                   | 376    |

The 376 blocks with an unknown number are transforms of parts of animals (372 of 36
bytes, 4 of 32 bytes), see below. Only the names of the 372 are not known.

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
the class `CEntityWater`. Blocks of parts have the flags `0x510`. Bit 4 is set in
all blocks of `CInstance`, `CGun`, `CAnimal` and `CEntityWater` and not in the four
blocks of `CEntityAttached`. The blocks of triggers hold no transform, so their
bytes at offset 32 are not flags.

Bits 12 and 16 do not follow from the properties of the placement:

- Bit 12 is set in 55 blocks, 54 of them of the class `CInstance`. 46 of these have
  the property `Type` = `Compound` and a name with `door`; 8 are `Scontrailershore`,
  `SAdmnDrMn`, `SAdmnDrWmn`, `Scompbuildvault`. 166 other blocks with `door` in the
  name do not have the bit.
- Bit 16 is set in 1834 of the 3800 blocks. Within one level it is the same for all
  placements of one object (1380 pairs of level and object number, none mixed), and
  for 793 of the 796 base names without the trailing `-NN`; the three exceptions
  differ between levels. By the first letter of the name: all of `T` (621), `V`
  (151) and `I`, 368 of 421 with `S`, 647 of 1858 with `P`. It is set in 822 of the
  830 `CInstance` blocks with `Culling` and in all 770 with `ShadowCulling`, but
  without `Culling` in 967 of 2228.

Interpretation: both bits describe the object (model) and not the single placement,
so they cannot be derived from this file alone. Which model data they come from is
not known. The 16 blocks of `CEntityWater` have the flags `0x10030`, so bit 16 is
also set there.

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
| after the records        | 868    | see [Animal tail](#animal-tail)     |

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

There is one record for each joint of the skeleton of the animal, in the order of
the joints; the three further values are the position of the joint. See
[skeleton.md](skeleton.md).

#### Animal tail

The 868 bytes are 217 integers, in all 207 animals of version 22 (and in the 2
animals of `testscnnght`). Offsets below count from the start of the tail.

Flag words. 23 words hold a flag in bit 2 (value 4); in 5 of them (offsets 256,
468, 552, 776, marked below) bit 9 (`0x200`) is always set as well. Bit 2 is set
exactly when the placement has the property `Act...` = true of the action, for
every one of the 207 animals:

| Offset | Action          | Offset | Action        | Offset | Action         |
|--------|-----------------|--------|---------------|--------|----------------|
| 128    | `ActNothing`, `ActEat` | 304 | `ActDie`, `ActSnarl` | 568 | `ActApproach` |
| 144    | `ActBite`       | 320    | `ActCroon`    | 600    | `ActMoveBy`    |
| 176    | `ActRam`        | 336    | `ActDie`, `ActSnarl` | 648 | `ActSniffTarget` |
| 192    | `ActDrink`      | 352    | `ActMoveToward` | 680  | `ActRearBack`  |
| 256    | `ActOuch` (0x200 base) | 416 | `ActWander` | 712   | `ActCower`     |
| 288    | `ActHowl`       | 468    | `ActStayNear` (0x200 base) | 728 | `ActGlare` |
| 504    | `ActFlee`       | 520    | `ActPursue`   | 760    | `ActLookAround` |
| 552    | `ActGetOut` (0x200 base) | 776 | `ActNothing`, `ActEat` (0x200 base) | |  |

Where two actions share a slot, both properties occur together in all blocks.
The word at 488 is always `0x200`. Interpretation: the actions form a table of
slots; bit 2 tells which slots are used by the animal. The meaning of bit 9 is not
known.

Other words:

| Offset  | Content |
|---------|---------|
| 0 to 20 | six floats 0.2, 0.2, a, 0.2, b, 0.5. a and b are the property values of `Anger`, `Hunger` and `Bravery` where they are equal (0, 0.5, 1); without the properties a = 0.2 and b = 0.5 |
| 260, 276, 292, 308, 324, 340, 652, 732, 748 | nine floats which depend on the position of the animal in the `AI System` block, not on the species: for each of the 39 positions there is exactly one set of values in all files |
| other   | integers and floats of which no one varies with a property found so far |

Interpretation: the table is the saved state of the behavior of the animal at the
start of the level. The nine floats depend on the order in which the animals are
listed in `AI System`; what they contain is not known.

### Triggers

Blocks of the classes whose name ends in `Trigger` hold no transform. They consist
of these parts, in this order:

| Size | Present                                     | Content                   |
|------|---------------------------------------------|---------------------------|
| 4    | class `CSequenceTrigger` only               | always 0 (5 blocks)       |
| 64   | with the property `FireExpression`          | the expression, see below |
| 28   | always                                      | common part               |
| N    | depends on the class                        | see below                 |
| 4    | with an `ActionType` of 22 or 28            | always 0 (32 blocks)      |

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

The `FireCount` of this block counts in the game, not the one of the property set: a
trigger with -1 there and 1 here fired only once.

The first four values fit all 945 trigger blocks of the files of version 22 and 25
of the 30 in version 16. The other 5, all of the class `CStartTrigger`, differ.

The exception of the values "0, with one exception" is one `CLocationTrigger`
(`Trig_Amb_07`) of `testscnnght`: its offset 0 is 1, and offsets 16 and 20 are 1 and
the float 15.92. The 5 `CStartTrigger` blocks of `testscnnght` have the float 0.2 at
offset 24, where the others have 0. The extra bytes of the classes below are 0 in
all blocks but these: the 72 bytes of 720 `CLocationTrigger` blocks of version 22 are
0 except one block where the first integer is 1; the 4 bytes of 49 `CStartTrigger`
blocks of version 22 are 0, and 1 in the 5 of version 16; of 21 `CLocationTrigger`
blocks of version 16, 2 have the integer `0x9FB57F53` at offset 8 (the CRC32 of
`Player`). Interpretation: these are fields of the running state of the trigger
(counters, a target), which are saved with their values at the start of the level.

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

Eight blocks have a name which belongs to no placement. The first four names were found
by trying words of general use with the CRC32. The other four stand as text in the program,
`trespass.exe`; upper and lower case count.

| Name           | Size                       | What is known                |
|----------------|----------------------------|------------------------------|
| `Player`       | 1368, 1300 in version 16   | the player, see below        |
| `AI System`    | `64 + 4 * N`               | list of the animals          |
| `Terrain`      | 72                         | settings of the terrain      |
| `Audio Daemon` | 36                         | unknown                      |
| `DefaultCon`   | 124                        | the camera, `80A9DC71`       |
| `Render DBase` | `232 + 28 * M`             | settings, `4C56C6CC`         |
| `Joe`          | `161 + 88 * N`             | movable objects, `5DF133BB`  |
| `CBloodSplats` | 1280, absent in version 16 | marks of blood, `454D9C65`   |

- **`Player`** is laid out like the block of an animal, with 22 records, one for
  each joint of `Anne`, see [skeleton.md](skeleton.md). 236 bytes
  follow the records (176 in version 16). Its position is that of the placement of
  the class `Player` in 8 files; it differs by 0.005 in `testscene` and by 3.8 in
  `testscnnght`. The 59 integers of the tail are the same in all 9 files of
  version 22. 48 are 0. The others are `0x100` at offset 0, 1 at offsets 8, 12, 40,
  68, 104, 132, 160 and 188, the float 0.13 at offset 32 and the float 0.6 at
  offset 36. Interpretation: the two floats are the offset of the camera of the
  player, see the camera block below (0.13 forward, 0.6 up). The nine floats
  before the records are 100, 100, 100, -20, 1, 1, 100, 100, 1 in all files. The
  tail holds no table of actions as the animal does.
- **`AI System`** has N at offset 60, followed by N integers from offset 64. The
  word at offset 4 differs in every file and looks like memory which was never
  cleared; the rest before offset 60 is 0, except in `testscnnght`, where the
  float 3.134 is at the offsets 8 and 12, as in the `Header` block. In
  all 10 files they are the CRC32 of the names of all placements of the class
  `CAnimal`, 207 together.
- **`Terrain`** has 18 values of 4 bytes, the same in all files with these
  exceptions:

  | Offset | Value                | Property of the start trigger of the terrain      |
  |--------|----------------------|---------------------------------------------------|
  | 4      | float 8; 10 in `testscnnght` | `TrrPixelTol` (10)                        |
  | 8      | float 20; 50 in `testscnnght` | `TrrPixelTolFar` (50)                    |
  | 40, 44 | float 230            | `TrrNoTextureDist`, `TrrNoDynTextureDist` (230)   |

  So the block agrees with the trigger in `testscnnght` for all four values, and
  in the 9 other files only for the two distances. Interpretation: the block is
  the state of the terrain settings; the 9 files hold the values from before the
  start trigger was applied, `testscnnght` those from after. The other values are
  the same in all files and have no property: integer 1 at offset 0, 48 and 52;
  floats 8 at 12, 2 at 16, 0.2 at 28, 32 at 36 and 1.0 at 68; integers 8 at 20 and
  3 at 24. Only the float at offset 32 differs besides the two above: 0.2, and
  0.05 in `testscnnght`.

### Camera block `DefaultCon`

Every file has this block, `80A9DC71`, with 124 bytes, 31 floats. It holds the camera at the start of the level.

| Offset | Type    | Value in all files                                      |
|--------|---------|---------------------------------------------------------|
| 0      | 3 float | position x, y, z, see below                             |
| 12     | 4 float | rotation as a unit quaternion w, x, y, z, see below     |
| 28     | float   | 1.0                                                     |
| 32     | float   | 5.4e13, the same bytes in all files; probably memory which was never cleared |
| 36     | 2 float | 512, 384                                                |
| 44     | 2 float | 0.5, 0.5                                                |
| 52     | 2 float | 2.0, -2.0                                               |
| 60     | 3 float | 0                                                       |
| 72     | 4 float | 256, 0.5, -192, 0.5                                     |
| 88     | float   | 0                                                       |
| 92     | float   | 0.025                                                   |
| 96     | float   | 600, 330 or 750, see below                              |
| 100    | float   | 1000                                                    |
| 104    | float   | 0                                                       |
| 108    | float   | 0.767327 = tan(37.5°)                                   |
| 112    | float   | 1.3333 = 4/3; 1.4222 = 512/360 in `lab`                 |
| 116    | float   | 1.0                                                     |
| 120    | float   | 667.251 = 512 / 0.767327                                |

Position and rotation, measured in all 10 files:

- In the 9 files of version 22 the rotation is the rotation about the z axis of the
  `Player` placement (the same angle in all 9). In `testscnnght` it holds an
  angle of -65.6 degrees with small further components; the `Player` placement
  has no rotation there.
- The position is that of the `Player` block plus 0.13 in the direction in which
  the player looks and plus 0.6 in z, with an error below 0.001. In `testscnnght`
  the offset is (0.093, 0.097, 0.593), not rotated; its `Player` block does not lie
  at the `Player` placement.
- The far value at offset 96 is 600 in `as`, `be`, `jr`, `lab` and `testscene`, 330 in
  `as2`, `ij`, `it` and `sum`, and 750 in `testscnnght`. No property of a placement
  has these values.

Interpretation: the offset (0.13 forward, 0.6 up) is the same in all files, so it is
probably the position of the eyes relative to the origin of the player; the
block then holds the view at the start of the level. This fits the terrain, see
[terrain.md](terrain.md): in the game the ground lies 1.445 below the position
which the game shows on screen. In `testscnnght` the camera is 1.440 above the
surface and the `Player` block 0.847 above it, which is 1.445 - 0.6. In the other
9 files the camera is 1.15 to 2.55 above the surface, so the start height is set
by hand and not the height of a standing player. Offset 36 is the size of the window in pixels, 92 and 96 are the
nearest and the farthest distance that is drawn, 108 is the tangent of half the
angle of view, 112 the ratio of width to height and 120 the focal length in
pixels. The rest is not understood.

### Block `Joe`

Every file has this block, `5DF133BB`. It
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

### Block `CBloodSplats`

The 9 files of version 22 have this block, `454D9C65`, with 1280 bytes: 40 records of
32 bytes, each a position (x, y, 0), the quaternion (1, 0, 0, 0) and the scale 1.
Every record has the x and y (within 0.05) of one placement whose name starts with
`TrnObj_BloodSplat` or `TrnObj_BloodStreak`, 20 of each. Interpretation: places
for marks of blood which the game uses while running.

### Other blocks

- **Settings:** every file has a block `Render DBase` (`4C56C6CC`) of `232 + 28 * M` bytes, M
  being 2 to 67. At the offsets 172 to 187 it has four floats. In `testscnnght`
  they are the values `Scale`, `FogFar`, `FogNear` and `Height` of its sky, see
  [atmosphere.md](atmosphere.md); the other files hold 0.055, 0.95, 0.75 and
  1000, which is not what their sky has. What the M parts stand for is not known.
- **Teleports** have 4 bytes, apparently memory which was never cleared, and the
  4 blocks of the class `CWaterDisturbance` hold 0.
- The content of further blocks is not understood.

## Saved games

The files `SAVEGAME.000` and so on are containers like the `.scn` files, with the same
kinds of blocks. Two were compared with the levels they belong to (`testscene`, `be`): the
version in `Header` is 23, and the blocks of all animals of the level have the size and layout
described above. In a saved game of `testscene`, 24 values of the tail differ from the level
file for a raptor that had moved, and 7 for one that had not.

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
    float         flCenter[3];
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
struct SObjectListHeader            // block Joe, 5DF133BB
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

struct SCameraBlock                 // block DefaultCon, 80A9DC71
{
    float         flPosition[3];
    float         flRotation[4];    // quaternion w, x, y, z
    float         flOne0;           // 1.0
    std::uint32_t uUnknown0;        // the same in all files
    float         flWindow[2];      // 512, 384
    float         flUnknown1[5];    // 0.5, 0.5, 2.0, -2.0, 0
    float         flUnknown2[2];    // 0, 0
    float         flUnknown3[5];    // 256, 0.5, -192, 0.5, 0
    float         flNear;           // 0.025
    float         flFar;            // 600, 330 or 750
    float         flUnknown4[2];    // 1000, 0
    float         flTanHalfAngle;   // 0.767327
    float         flAspect;         // 4 / 3
    float         flOne1;           // 1.0
    float         flFocalLength;    // 667.251
};
static_assert(sizeof(SCameraBlock) == 124);
```

## Verification

The numbers above were counted on the 10 `.scn` files. In all hierarchy blocks
every parent ID is 0 or the ID of a node of the same block (134412 pairs).

## Open questions

- Meaning of the unknown values of the `Header` block.
- `Partitions`: why bit 12 is set in 371 groups without an occlusion model, why
  the bits 8 and 10 of `TriggerHierarchy` differ, and why the boxes around the
  `VClump…` models of `jr` are too small.
- Hexadecimal blocks: the model data behind transform flag bits 12 and 16, bit 9
  and the nine rank-dependent floats of the animal tail, the blocks of other
  classes and of most of the level blocks, and the names of the 372 parts
  of animals.
- The camera block: the origin of the far value, the unknown floats, and why
  `lab` has another ratio of width to height.
- The names of the other 6 hierarchy nodes without a block or placement, see above, and
  what `32C8CE54` is.
