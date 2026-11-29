# Terrain (`.wtd`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
The file is a bit stream, see below; positions and widths are given in bits.

The header, the structure of the tree and the layout of its nodes are
understood. How heights follow from the values is only partly known: the rule
below is our best interpretation, and the coarsest levels are open.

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
| 80  | 32      | unknown, see "Third number"                  |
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
| 1       | 0 for a leaf, which ends here; 1 for a divided node         |
| w       | length of the node with all below it, counted from this bit |
| z + 1   | z bits 0, then a bit 1                                      |
| m - 1   | `M`: the largest magnitude without its highest bit          |
| m + 1   | value `v1`: m bits magnitude, then the sign                 |
| m + 1   | value `v2`                                                  |
| m + 1   | value `v3`                                                  |
|         | four children                                               |

All fields after the first bit exist only in divided nodes.

- `w` is 30 for the root. For every other node it is the number of bits needed to
  write the length of its parent as an integer.
- `m` is the `m` of the parent minus `z`. The root counts from 30. So the width
  of the magnitudes never grows on the way down. The root has `m` = 16, in
  `it.wtd` 15.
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
    std::uint32_t uThirdNumber;     // 32 bits, meaning unknown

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
    std::uint32_t uMaximum;         // M, m - 1 bits
    STreeValue    values[3];        // v1, v2, v3
    // four child nodes
};

struct STreeValue
{
    std::uint32_t uMagnitude;       // m bits
    bool          bNegative;        // 1 bit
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

A value consists of a magnitude of `m` bits and a last bit which is its sign, 1
for negative.

#### The largest magnitude

For all 65643 divided nodes without exception:

- `m` is the number of bits of the largest magnitude among the values of the node
  and of all nodes below it. So every node is exactly as wide as it has to be.
- `M` is this largest magnitude without its highest bit, which is always set.

So the largest magnitude is `2^(m - 1) + M`. A node without a divided child
therefore has at least one value with the highest bit set. As a control, the
highest bits of all values of a file were dealt anew among them: then the first
rule holds in 82.5 % and the second one in 36.1 % of the nodes.

Interpretation: `M` can be used to choose a level of detail.

#### Sign

`as.wtd` and `as4.wtd` cover the same area with different grids. Many divided
nodes on the same path in both trees hold nearly the same values: the magnitudes
differ by 1 in either direction, and the sign bit changes in at most 0.1 % of the
cases. Where the magnitude 0 changes, it becomes +1 about as often as -1. This
shows that the last bit belongs to the value and acts as its sign.

## Heights

Everything in this section is an interpretation.

### The new points of a node

The three values of a node belong to three points which its square adds to the
grid:

| Value | Point                    |
|-------|--------------------------|
| `v1`  | middle of the lower edge |
| `v2`  | centre                   |
| `v3`  | middle of the left edge  |

The upper and the right edge belong to the neighbouring squares. The assignment
shows without any heights: the sign of `v2` agrees with that of `v3` of the right
neighbour in 69 % of the cases and with that of `v1` of the upper neighbour in
66 %, and `v1` and `v3` more often have the highest bit set if the neighbour at
the same edge is divided. Of 144 assignments, orders and signs it also fits the
heights of the plants best.

A second check confirms the order of the children together with the edges. A
point on an edge with only one divided side should hold nearly nothing (magnitude
0 or 1), a point between two divided squares more often a height. Over all 24
orders of the children, each with all 12 choices of two edges for `v1` and `v3`,
the difference between these two shares is largest (0.58, next 0.50) for the
reading described here and its 7 mirrorings and turns of the whole area. Of these
8, only the one described here fits the heights; the others fit worse than
leaving the values out.

### The rule

Level by level, from coarse to fine; first the middles of all edges of a level,
then its centres:

    middle of an edge = prediction from 4 points along the edge + value
    centre            = mean of the predictions along both diagonals + value
    prediction        = (-A + 9 B + 9 C - D) / 16

B and C are the ends of the line, A and D the points one step beyond them. At the
border of the area the three points which exist give `(-A + 6 B + 3 C) / 8`. A
point that no node defines is predicted in the same way without a value.

    magnitude used = magnitude                 below 2^(m - 1)
    magnitude used = magnitude - 2^(m - 2)     with the highest bit set
    height         = 0.75 * sign * magnitude used * zs

So the highest bit counts only half. This and the factor 0.75 fit best; why they
are so is not known. Taking the whole magnitude with a single factor fits about as
well at the marks of the large levels (the factors of 7 levels lie between 0.48
and 0.70, mean 0.60); two factors fitted for each level, for the magnitude and for
the highest bit, are still about 4 % better. On `testScene.wtd`, with only the
four corners of the area fitted and judged on other objects than those used for
fitting, the whole magnitude with a factor near 0.625 is clearly better than the
rule above. The reading of the values is therefore certain, but not yet how they
add up to heights.

### The coarse levels

How the corners of the squares of depth 3 and above follow from the file is not
known. To see the finer levels, these corners can be fitted to the lowest points
of the plants.

### Verification

Placements of plants serve as marks: the lowest point of each placed model. These
agree better among close neighbours than the positions of the placements, which
for tall kinds lie 7 to 15 units above the ground. The 81 corners at depth 3 are
fitted to a part of the marks and judged on the others, on 7 levels. The rule
fits better than leaving the values out, than values mixed among nodes of the
same depth, and than predicting from two points only. Leaving the highest bit out
fits clearly worse, as does taking the centre from other points than the two
diagonals, or scaling the prediction. Weights of the prediction between 0.75 and
1.25 times 1/16 cannot be told apart. The typical difference stays about 0.5 to 2
world units, more than the marks differ among each other. So the rule is not
exact.

### Positions measured in the game

The original game shows the position of the player. 263 positions read there on
`testScene.wtd`, and one from a saved game, give heights which do not depend on
placements. The height of the ground is taken as the shown height minus 1.445.
Every point of the grid with the spacing 16 has a position at most 1.1 units
away.

To test the finer levels alone, the 81 heights of this grid were left free, and
only the values of depth 3 and deeper came from the file. The numbers below are
the middle difference in world units at positions left out of the fit, with the
rule above, but the factor fitted and the share of the highest bit as given:

| Reading                                              | Difference   |
|------------------------------------------------------|--------------|
| no values of depth 3 and deeper                      | 0.75         |
| values mixed among nodes of the same depth, 6 times  | 0.67 to 0.76 |
| highest bit not counted                              | 0.63         |
| highest bit counted half                             | 0.42         |
| highest bit counted between 0.875 and 1.25 times     | 0.35 to 0.37 |

- The values of depth 3 and deeper are parts of the height. With mixed values the
  fitted factor stays near 0.
- Here the whole magnitude fits better than the half counted highest bit, with a
  factor of 0.72 (known to about 0.06). This differs from the marks of the large
  levels.
- Lower edge, centre and left edge ask for the same factor (0.73, 0.72, 0.71).
  Other factors by sign or depth, or a shift added to the magnitude, gain no
  more than two groups dealt at random.
- The way from x and y to the grid holds: shifting it by up to 2 grid steps,
  stretching it by up to 4 % or exchanging x and y gains nothing beyond chance.
- Computing in whole multiples of `zs` changes the heights by at most 0.0013
  units. So these positions cannot show whether the game does so.

For depth 2, the values which would give the solved heights of the grid agree
with the stored ones (correlation 0.84, factor about 0.6; none of 2000 mixings
comes close), but about half of their spread stays unexplained. No other values
of neighbouring nodes help. Depth 0 and 1 have too few values to decide, and
all tested rules which start at the root miss the heights by several units. So
the rule is still incomplete.

## Flat terrain objects

Interpretation: most objects whose name starts with `TrnObj` are flat, and many
of them have the height 0 although the ground around them is higher. They are
probably laid onto the terrain by the game.

## Third number

The third number of the header, times zs, lies within the heights of its level,
and the two files of the same area have nearly the same product (142.2 and
143.1). It may be a height. How it takes part is not known.

## Other observations

`as.wtd` and `as4.wtd` share long identical sections (up to 2512 bits), often at
the same distance from each other over many sections. Their zs differ by less
than 0.01 %.

## Verification of the layout

All 9 files have the value 1001 and header values which satisfy the relations in
the table (within the accuracy of the floats). The placement of the class
`Player` lies inside the area on all 10 levels.

In all 9 files:

- the tree is read completely: every length fits, and the root ends where its
  length says,
- the number of all nodes is the first count,
- the number of corner points is the second count,
- the deepest leaves are `log2(N)` levels below the root.

Together the files hold 262581 nodes, 65643 divided ones and 196938 leaves.

The widths of the fields also show in repetitions inside the nodes: equal
sequences of `m` bits start at the bits 0, `m`, `2m + 1` and `3m + 2` behind the
bit 1 which ends the `z` zeros. For example, with `m` = 10 the first 20 bits come
again 21 bits later in 115 of 6764 nodes, while this practically never happens
between two different nodes.

The assignment of the quarters assumes that the terrain is divided more finely
where a level has its placements. Of the eight possible assignments, the one in
the table puts the placements into the deepest leaves on all 8 levels with a
large terrain, on `it` only narrowly. `testscene` gives no clear answer.

## Open questions

- The corners of the coarse levels, and the values of the root and depth 1.
- The upper and the right border of the area, whose points no node gives a value.
- How the magnitudes add up to heights: which part of the rule is missing, why
  the factor is below 1, why large magnitudes seem to count less at the marks of
  the large levels, and whether the game rounds to whole numbers.
