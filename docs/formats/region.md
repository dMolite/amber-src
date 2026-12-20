# Region block (`.grf`, block type `0x0002`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit, all floating point values are 32 bit IEEE, little-endian.

The region block is the list of placements: where each object of a level stands.
There is one per `.grf` file.

## Layout

With N placements the block has `8 + 44 * N` bytes.

| Bytes   | Meaning                                          |
|---------|--------------------------------------------------|
| 4       | N: number of placements                          |
| 44 * N  | placement records                                |
| 4       | block ID of the `.valuetable` block              |

## Placement record (44 bytes)

| Offset | Type    | Meaning                                              |
|--------|---------|------------------------------------------------------|
| 0      | integer | block ID of the object that gives the appearance     |
| 4      | integer | name key of this placement                           |
| 8      | 3 float | position x, y, z                                     |
| 20     | 3 float | rotation in radians, between -pi and pi              |
| 32     | float   | scale, always positive                               |
| 36     | integer | number of the property set, or 0 for none            |
| 40     | integer | 1 if there is a property set, else 0                 |

- The first records belong to the objects, in the order of the directory, and
  carry the name key of the object.
- All further records are additional placements of an object. Their name differs
  from the object name only in the number, for example `Name-01` uses the object
  `Name-00`. Such names have no data block.
- Every name key occurs once.

The property set is a group of the value table, see
[valuetable.md](valuetable.md).

The terrain is stored in a file of its own. The placement of the class
`TerrainPlacement` names it, see [terrain.md](terrain.md).

A point of a model appears in the world at `R * (scale * point) + position`,
with Z as the up axis. `R = Rz * Ry * Rx`: the point is turned around the X axis
first, then around Y, then around Z, each by the angle of that axis. A positive
angle turns counter-clockwise, seen against the axis.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SPlacementRecord
{
    std::uint32_t uObjectId;
    std::uint32_t uNameKey;
    float         flPosition[3];    // x, y, z
    float         flRotation[3];    // radians around X, Y, Z
    float         flScale;
    std::uint32_t uPropertySet;     // 0 for none
    std::uint32_t uHasProperties;   // 0 or 1
};
static_assert(sizeof(SPlacementRecord) == 44);

// The block, in this order:
//   std::uint32_t    uPlacementCount;  // N
//   SPlacementRecord placements[N];
//   std::uint32_t    uValueTableId;
```

## Verification

All 82611 records of the 10 level files match this layout: 17588 belong to
objects and 65023 are additional placements. In all records offset 40 agrees with
offset 36, and every number at offset 36 other than 0 is a group which is not a
member of another group.

The rotation is confirmed by the [scene files](scene.md), which store it a second
time as a quaternion: for all 3880 placements found there, it equals
`Rz * Ry * Rx` of the three angles. Of the six orders, each with all signs, only
this one (and its equivalent written as the conjugate) matched all of the 1343
weapons and objects with two or more angles which were compared.

It was also checked in two ways within the level files:

- On all large levels, 240 placements of crates, barrels and cans have at least
  two angles away from 0. With X and Y applied before Z, up to 80 % of them have
  one of their own axes vertical (within 10 degrees), as resting objects should;
  with Z applied first, 30 % to 39 %. This does not show the signs.
- Four views of the level `be` were compared with screenshots of the original
  game. Of 24 readings (the orders X Y Z, X Z Y and Y X Z with all signs), only
  the one above agrees with all of them.

## Open questions

- Whether the size and position of a placed model match the original game
  exactly. The rotation is confirmed above. Position and scale are only confirmed
  indirectly: the [scene files](scene.md) store the same values, and their group
  boxes contain the models placed with the formula above in most cases. The size
  of a placed model has not yet been measured in the original game.
- One known disagreement: in `jr` and `sum`, clumps of vegetation (`VClump…`)
  stick out of the boxes of their scene groups by 0.11 to 0.15 times their scale,
  see [scene.md](scene.md).
