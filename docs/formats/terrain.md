# Terrain (`.wtd`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
The file is a bit stream, see below; positions and widths are given in bits.

The header and the structure of the tree in the data are understood. What the
values of the tree mean, and so how the heights are obtained, is not known yet.

## Which file belongs to a level

The level has a placement of the class `TerrainPlacement`. Its property `File`
(see [valuetable.md](valuetable.md)) is the name of the terrain file without
ending. Two levels may name the same file, and the name may differ from the name
of the level: `as2` uses `as4.wtd`, `testscnnght` uses `testScene.wtd`.

## Bit stream

The file is a sequence of 32 bit words, stored little-endian. The bit stream
consists of these words one after the other, each starting with its **highest**
bit. The size of every file is a multiple of 4.

In other words: reverse the four bytes of every word, then read the bytes from
their highest bit.

## Header (720 bits)

| Bit | Width   | Meaning                                      |
|-----|---------|----------------------------------------------|
| 0   | 16      | always 1001; interpretation: a version       |
| 16  | 32      | number of nodes of the tree                  |
| 48  | 32      | number of corner points, see below           |
| 80  | 32      | unknown, a count                             |
| 112 | 19 x 32 | the values below                             |
| 720 |         | the tree, see below                          |

The three counts are integers with their highest bit first.

The 19 values at bit 112 have another order: the 32 bits taken from the stream
form four bytes, highest bits first, and these bytes are a little-endian value.
For example the float 768.0 (`0x44400000`) appears in the stream as
`0x00004044`.

| Value | Type    | Meaning                                       |
|-------|---------|-----------------------------------------------|
| 0, 1  | integer | always 0                                      |
| 2, 3  | integer | N: size of the grid, twice the same           |
| 4     | float   | x0: lowest x of the area                      |
| 5     | float   | y0: lowest y of the area                      |
| 6     | float   | W: width of the area                          |
| 7     | float   | H: height of the area, equal to W             |
| 8     | float   | s: size of a grid step, `W / N`               |
| 9     | float   | x0 again                                      |
| 10    | float   | s again                                       |
| 11    | float   | y0 again                                      |
| 12    | float   | `1 / s`                                       |
| 13    | float   | `-x0 / s`                                     |
| 14    | float   | `1 / s` again                                 |
| 15    | float   | `-y0 / s`                                     |
| 16    | float   | `1 / zs`                                      |
| 17    | float   | zs, probably the size of a height step        |
| 18    | float   | `zs / s`                                      |

x and y are world coordinates as used by the placements, see
[region.md](region.md).

| File            | N    | x0    | y0    | W    |
|-----------------|------|-------|-------|------|
| `as.wtd`        | 4096 | 768   | -1024 | 2048 |
| `as4.wtd`       | 8192 | 768   | -1024 | 2048 |
| `testScene.wtd` | 128  | -64   | -64   | 128  |

The other files have N = 8192 and W = 2048.

## Tree

The data from bit 720 on is one tree, stored depth first: a node is followed by
its four children, one after the other, each with everything below it.

### Node

| Width   | Meaning                                                     |
|---------|-------------------------------------------------------------|
| 1       | flag: 0 for a leaf, which ends here; 1 for a divided node   |
| w       | length of the node with all below it, counted from the flag |
| z + 1   | z bits 0, then a bit 1                                      |
| 2       | unknown                                                     |
| 4 x m   | four values of m bits each                                  |
|         | four children                                               |

All fields after the flag exist only in divided nodes.

- `w` is 30 for the root. For every other node it is the number of bits needed to
  write the length of its parent as an integer.
- `m` is the `m` of the parent minus `z`. The root counts from 30. So the width
  of the values never grows on the way down. The root has `m` = 16, in `it.wtd`
  15.
- The four children end exactly where the length of their parent ends.

The length of the root, at bits 721 to 750, is the length of all data. The file
ends 7 to 27 bits later. These bits are 0, or the end of the 16 bit pattern
`0xF00D`, probably filling without meaning.

Interpretation: the lengths serve to skip parts of the tree when reading.

### Cells and corner points

The root stands for a square, and the four children of a node for the four
quarters of its square. The deepest leaves lie `log2(N)` levels below the root,
so the smallest squares are one grid step wide.

The second count of the header is the number of different corner points of the
squares of all leaves. A point shared by several squares counts once. This holds
if the children go **around** the square, for example in the order of the
quarters (0, 0), (1, 0), (1, 1), (0, 1). The count does not tell where the first
child lies and in which direction the others follow. Placing the children row by
row or crosswise gives other counts.

Interpretation: the terrain is a quadtree, and these corner points are the
vertices of its surface.

### Values

Meaning and sign of the four values are not known. An observation on all divided
nodes with `m` > 3, which suggests that the two unknown bits belong to the third
and fourth value, perhaps as their signs:

| Value  | Compared with      | Highest bit of the value set: bit is 0 | bit is 1 |
|--------|--------------------|----------------------------------------|----------|
| third  | second unknown bit | 18 %                                   | 62 %     |
| fourth | first unknown bit  | 18 %                                   | 45 %     |

### Other observations

`as.wtd` and `as4.wtd` cover the same area with different grids. Their data shares
long identical sections (up to 2512 bits), often at the same distance from each
other over many sections.

## Verification

All 9 files have the value 1001 and values which satisfy the relations in the
table (within the accuracy of the floats). The placement of the class `Player`
lies inside the area on all 10 levels.

In all 9 files:

- the tree is read completely: every length fits, and the root ends where its
  length says,
- the number of all nodes is the first count,
- the number of corner points is the second count,
- the deepest leaves are `log2(N)` levels below the root.

Together the files hold 262581 nodes, 65643 divided ones and 196938 leaves.

## Open questions

- Meaning of the four values and the two bits, and how the heights follow from
  them.
- Orientation of the children in the world.
- Meaning of the third count.
- Origin of the height values, and how they relate to the z coordinate of the
  placements.
