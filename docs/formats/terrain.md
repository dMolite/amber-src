# Terrain (`.wtd`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
The file is a bit stream, see below; positions and widths are given in bits.

The header and the upper levels of the tree in the data are understood. How the
heights are stored is not known yet.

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

| Bit | Width  | Meaning                                  |
|-----|--------|------------------------------------------|
| 0   | 16     | always 1001, perhaps a version           |
| 16  | 32     | first count, see below                   |
| 48  | 32     | second count, unknown                    |
| 80  | 32     | third count, unknown                     |
| 112 | 19 x 32 | the values below                        |
| 720 |        | packed data, see below                   |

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

| File          | N    | x0    | y0    | W    |
|---------------|------|-------|-------|------|
| `as.wtd`      | 4096 | 768   | -1024 | 2048 |
| `as4.wtd`     | 8192 | 768   | -1024 | 2048 |
| `testScene.wtd` | 128 | -64  | -64   | 128  |

The other files have N = 8192 and W = 2048.

## The first count

In all files the first count is a multiple of 4 plus 1. This is the number of
nodes of a tree in which every node has either no children or four. The data
holds such a tree, see below. An interpretation, not confirmed: the first count
is the number of its nodes.

## Packed data

Positions and lengths in this section are in bits of the stream.

| Bit | Width | Meaning                                   |
|-----|-------|-------------------------------------------|
| 720 | 1     | always set                                |
| 721 | 30    | L: length of the data, counted from 720   |
| 751 |       | own data of the root, then its 4 children |

The data ends at bit `720 + L`. The file ends 7 to 27 bits later. These bits are
0, or the end of the 16 bit pattern `0xF00D`, probably filling without meaning.

### Tree

The data is a tree stored depth first: a node is followed by its own data and
then by its four children, one after the other. A child starts like this:

| Width | Meaning                                              |
|-------|------------------------------------------------------|
| 1     | set                                                  |
| w     | length of the node, counted from the set bit         |

`w` is the number of bits needed to write the length of the parent as an integer
(for the children of the root: the number of bits needed for `L`). The four
children end exactly where their parent ends.

The root differs only in the width of its length field.

The own data of a node has no fixed size:

| Node                 | Size of the own data |
|----------------------|----------------------|
| root                 | 81; 78 in `it.wtd`   |
| children of the root | 58 to 67             |

Further down the own data tends to become smaller. Interpretation: it holds a few
values whose widths are chosen for every node.

Not all nodes can be divided in this way. They probably have children which are
stored differently, for example without a length.

### Other observations

`as.wtd` and `as4.wtd` cover the same area with different grids. Their data shares
long identical sections (up to 2512 bits), often at the same distance from each
other over many sections.

## Verification

All 9 files have the value 1001, a first count of the form `4 * k + 1`, and values
which satisfy the relations in the table (within the accuracy of the floats). The
placement of the class `Player` lies inside the area on all 10 levels.

For the tree, the size of the own data was searched for which four children fill a
node exactly:

| Level                    | Nodes | Divided             |
|--------------------------|-------|---------------------|
| root                     | 9     | 9, each in one way  |
| children of the root     | 36    | 36, each in one way |
| their children           | 144   | 113, 6 of them in more than one way |

## Open questions

- Layout of the own data and where the heights are in it.
- How the nodes are stored which cannot be divided.
- Meaning of the three counts.
- Origin of the height values, and how they relate to the z coordinate of the
  placements.
