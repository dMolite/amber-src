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
| 36     | integer | unknown; smaller than the size of `.valuetable`      |
| 40     | integer | unknown, 0 or 1                                      |

- The first records belong to the objects, in the order of the directory, and
  carry the name key of the object.
- All further records are additional placements of an object. Their name differs
  from the object name only in the number, for example `Name-01` uses the object
  `Name-00`. Such names have no data block.
- Every name key occurs once.

A point of a model appears in the world at `R * (scale * point) + position`,
with Z as the up axis. The order of the three rotation angles is not known yet.

## Verification

All 82611 records of the 10 level files match this layout: 17588 belong to
objects and 65023 are additional placements.

## Open questions

- Order and direction of the rotation angles.
- Meaning of the last two values.
- Where the terrain is stored.
