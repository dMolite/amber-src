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
| m       | value `v0`                                                  |
| m       | value `v1`                                                  |
| 1       | bit `a`, unknown                                            |
| m       | value `v2`                                                  |
| 1       | bit `b`, unknown                                            |
| m       | value `v3`                                                  |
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

### Structures

The file is a bit stream, so these structures cannot be laid over its bytes. They
show the values which a reader obtains, in the order of the stream.

```cpp
struct STerrainHeader               // 720 bits
{
    std::uint16_t uVersion;         // 16 bits: 1001
    std::uint32_t uNodeCount;       // 32 bits
    std::uint32_t uCornerCount;     // 32 bits
    std::uint32_t uUnknownCount;    // 32 bits

    // 19 values of 32 bits, bytes in the order described above
    std::uint32_t uZero[2];
    std::uint32_t uGridSize[2];     // N
    float         flMinX;
    float         flMinY;
    float         flWidth;
    float         flHeight;
    float         flStep;           // s
    float         flMinXAgain;
    float         flStepAgain;
    float         flMinYAgain;
    float         flInverseStepX;
    float         flOffsetX;        // -x0 / s
    float         flInverseStepY;
    float         flOffsetY;        // -y0 / s
    float         flInverseHeightStep;
    float         flHeightStep;     // zs
    float         flHeightRatio;    // zs / s
};

struct STreeNode
{
    bool          bDivided;         // 1 bit; nothing follows if false
    std::uint32_t uLength;          // w bits
    unsigned      uShrink;          // z: zeros before a 1
    std::uint32_t uValue0;          // m bits
    std::uint32_t uValue1;          // m bits
    bool          bUnknownA;        // 1 bit
    std::uint32_t uValue2;          // m bits
    bool          bUnknownB;        // 1 bit
    std::uint32_t uValue3;          // m bits
    // four child nodes
};
```

### Cells and corner points

The root stands for the whole area, and the four children of a node for the four
quarters of its square. The deepest leaves lie `log2(N)` levels below the root,
so the smallest squares are one grid step wide.

| Child | Quarter of the square |
|-------|-----------------------|
| 0     | lower x, lower y      |
| 1     | higher x, lower y     |
| 2     | higher x, higher y    |
| 3     | lower x, higher y     |

The second count of the header is the number of different corner points of the
squares of all leaves. A point shared by several squares counts once. This count
shows that the children go **around** the square; placing them row by row or
crosswise gives other counts. Where the circle starts and its direction follow
from the placements, see below.

Interpretation: the terrain is a quadtree, and these corner points are the
vertices of its surface.

### Values

Meaning and sign of the values and of the two bits are not known.

`v0` is spread almost evenly over its range, `v1` to `v3` are often close to 0.

#### Values and children

The figures are taken from all divided nodes with `m` >= 6.

A node whose `v1`, `v2` or `v3` is 0 or 1 has few divided children: 1 % to 4 % of
its children are divided, otherwise 34 % to 39 %. For `v0` the shares are 15 % to
16 % and 30 % to 31 %. This is no strict rule: of the children of nodes which
hold only 0 and 1 (of any `m`), 431 of 16864 are divided.

A divided child takes over less of the width of its parent (smaller `z`) when
certain values of the parent are large. Correlation between a value divided by
`2^m` and `z` of the child:

| Value | Child 0 | Child 1 | Child 2 | Child 3 |
|-------|---------|---------|---------|---------|
| `v0`  | -0.15   | -0.13   | -0.15   | -0.15   |
| `v1`  | -0.14   | -0.15   | -0.04   | -0.02   |
| `v2`  | -0.07   | -0.07   | -0.07   | -0.06   |
| `v3`  | -0.11   | -0.03   | -0.03   | -0.12   |

Taken file by file, the pattern of `v1` shows in all 8 files with a large
terrain, the pattern of `v3` in 7 of them.

Interpretation, not confirmed: `v1` belongs to the side of the children 0 and 1
(lower y), `v3` to the side of the children 0 and 3 (lower x), `v2` to the middle
of the square.

#### Pairs and the bits `a`, `b`

Two values of a node are often equal apart from their last bit. Which two depends
on `a` and `b` (nodes with `m` >= 8):

| `a` | `b` | Share of the nodes | Most frequent pairs                      |
|-----|-----|--------------------|------------------------------------------|
| 0   | 0   | 24 %               | `v0`, `v1` in 59 %; `v2`, `v3` in 18 %   |
| 0   | 1   | 20 %               | `v0`, `v3` in 83 %; `v1`, `v2` in 20 %   |
| 1   | 0   | 42 %               | `v0`, `v2` in 88 %; `v1`, `v3` in 14 %   |
| 1   | 1   | 14 %               | `v0`, `v2` in 55 %; `v0`, `v3` in 42 %   |

#### Parents and children

Of the values of a node, only `v0` comes back in its children (compared without
the last bit, values of 128 and more): as `v0` of a child in 8 % to 11 %, as its
`v2` in 4 % to 8 %. `v1`, `v2` and `v3` of a node come back in at most 0.2 %.

### Other observations

`as.wtd` and `as4.wtd` cover the same area with different grids. Their data shares
long identical sections (up to 2512 bits), often at the same distance from each
other over many sections.

Their zs differ by less than 0.01 %. 4058 divided nodes lie on the same path in
both trees (of 9608 and 9575). Of these, 86 % have the same `m`, and 91 % to
92 % the same `a` and the same `b`. 48 % to 54 % of the values are identical. Of
4852 differing values of 32 and more, 41 % differ by exactly 2 and only 0.3 % by
1. Where values differ by at most 64, the last bit is the same in 2732 of 2849
cases.

Interpretation: a value consists of an amount (the upper `m` - 1 bits) and a last
bit with a meaning of its own, perhaps a sign.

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

The widths of the fields follow from repetitions inside the nodes: equal bit
sequences of a whole value start at the bits 0, `m`, `2m + 1` and `3m + 2` behind
the bit 1 which ends the `z` zeros. For example, with `m` = 10 the first 20 bits
come again 21 bits later in 115 of 6764 nodes, while this practically never
happens between two different nodes.

The assignment of the quarters assumes that the terrain is divided more finely
where a level has its placements. Of the eight possible assignments, the one in
the table puts the placements into the deepest leaves on all 8 levels with a
large terrain, on `it` only narrowly. `testscene` gives no clear answer.

## Open questions

- Meaning of the values and the two bits, and how the heights follow from them.
- Meaning of the third count.
- Origin of the height values, and how they relate to the z coordinate of the
  placements.
