# Terrain (`.wtd`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
The file is a bit stream, see below; positions and widths are given in bits.

The header, the structure of the tree, the layout of its nodes and the rule
which turns the values into heights are understood. The rule has been checked
against positions read in the original game on two of the nine files, and
against the plants of eight levels.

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
| 80  | 32      | base height in steps of `zs`, see below      |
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
    std::uint32_t uBaseHeight;      // 32 bits, in steps of zs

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

The rule below is an interpretation. It reproduces the heights of the original
game as exactly as they can be read there, see "Verification of the rule".

### Grid

The terrain is a grid of `N` x `N` points. The point `(i, j)`, with `i` and `j`
from 0 to `N - 1`, lies at `x0 + i * s`, `y0 + j * s`. A square of size `S` with
the lower left point `(i, j)` has the corners `(i, j)`, `(i + S, j)`,
`(i + S, j + S)` and `(i, j + S)`. Corners with a coordinate of `N` are not
points of the grid; the rule computes none of them, see "The surface" for their
heights.

### The new points of a node

The three values of a node belong to three points which its square adds to the
grid:

| Value | Point                    |
|-------|--------------------------|
| `v1`  | middle of the lower edge |
| `v2`  | center                   |
| `v3`  | middle of the left edge  |

The upper and the right edge belong to the neighboring squares. The assignment
also shows without any heights: the sign of `v2` agrees with that of `v3` of the
right neighbor in 69 % of the cases and with that of `v1` of the upper
neighbor in 66 %, and `v1` and `v3` more often have the highest bit set if the
neighbor at the same edge is divided.

A second check confirms the order of the children together with the edges. A
point on an edge with only one divided side should hold nearly nothing (magnitude
0 or 1), a point between two divided squares more often a height. Over all 24
orders of the children, each with all 12 choices of two edges for `v1` and `v3`,
the difference between these two shares is largest (0.58, next 0.50) for the
reading described here and its 7 mirrorings and turns of the whole area. Of
these 8, the heights confirm the one described here.

### The rule

The value of a point is the whole magnitude with its sign, times `zs`.

The only point at the start is `(0, 0)`. Its height is the third number of the
header times `zs`.

Then the sizes `S = N`, `N / 2`, down to 2 follow one after the other. For each
size all squares of this size take part, also those without a node; their values
are 0. The old points are the corners of these squares, the new points are the
middles of their edges and their centers. Each size takes three steps.

**1. Lower the old points.** All of this happens before any new point is
computed.

| Value of a square | Points which are lowered | Each loses             |
|-------------------|--------------------------|------------------------|
| `v2`              | both ends of a diagonal  | `w * v2`               |
| `v1`              | both ends of lower edge  | `v1 / 4` at `i = 0`, else `v1 / 8` |
| `v3`              | both ends of left edge   | `v3 / 4` at `j = 0`, else `v3 / 8` |

`i` and `j` are those of the point which is lowered. `w` is 1/2, halved if
`i > 0`, and halved again if `j > 0`: so 1/8 inside, 1/4 on the lower and the
left border, 1/2 at the point `(0, 0)`. An end which is not a point of the grid
is left out.

The diagonal runs from `(i, j)` to `(i + S, j + S)` if `i / S + j / S` of the
square is even, and from `(i, j + S)` to `(i + S, j)` if it is odd. So the
children 0 and 2 of a node use the first one, the children 1 and 3 the second
one: every diagonal runs through the center of the parent. The root uses the
first one.

**2. Centers.**

    center = mean of the two ends of the diagonal + v2

**3. Middles of the edges.**

    middle of the lower edge = mean of the two ends of the edge + v1
    middle of the left edge  = mean of the two ends of the edge + v3

In the steps 2 and 3, an end which is not a point of the grid is replaced: each
coordinate larger than `N - S` is set to `N - S`. No new points with a
coordinate of `N` are made.

There is no factor and nothing else to choose.

Interpretation: this is a wavelet transform of the kind called "lifting" on a
grid of right triangles.

### The surface

The surface is made of the squares of the leaves of the tree. Their corners are
points of the grid or have a coordinate of `N`. The header counts both: of the
1969 corner points of `testScene.wtd`, 65 have a coordinate of `N`.

A corner `(N, j)` of a leaf of size `L` takes the height of the point
`(N - 2 L, j)`, a corner `(i, N)` that of `(i, N - 2 L)`. A corner with both
coordinates `N` takes that of `(N - 2 L, N - 2 L)`.

Each square is cut into two triangles along a diagonal which is chosen as in
step 1, with the size of the square as `S`: from the lower left to the upper
right if `i / S + j / S` is even, else the other one.

On `testScene.wtd` a leaf of size 8, the largest there, fits only if it is
divided into its four quarters first. Each quarter is cut in the same way, with
the heights of the rule at its corners. All these leaves have neighbors which
are divided more finely.

### Verification

**Positions.** The original game shows the position of the player. The height of
the ground is taken as the shown height minus 1.445: a saved game puts the center
of a foot 1.195 below the shown point, and the number 0.25 stored with it is taken
as its radius. The game shows one decimal place. All differences are between
these heights and the surface, in world units.

| File            | Positions | Middle difference | Largest |
|-----------------|-----------|-------------------|---------|
| `testScene.wtd` | 264       | 0.050             | 0.22    |
| `be.wtd`        | 19        | 0.035             | 0.11    |

Of the 264 positions, 249 differ by at most 0.15. 25 of them lie beyond the last
grid point, and all of these differ by at most 0.15. The rule and the surface
were found with `testScene.wtd`; the positions on `be.wtd` played no part in
that.

**Placements.** `testScene` has a line of 41 dominoes. Half of their lowest
points lie within 0.001 of the surface, and the largest difference is 0.29. They
played no part in finding the rule, but helped to choose the surface.

**Plants.** The lowest point of each placed plant was compared with the surface
below its position. Nothing was fitted to the plants. The table shows the height
of that point above the surface; half of the plants lie between the two quarters.

| Level       | Plants | Lower quarter | Middle | Upper quarter |
|-------------|--------|---------------|--------|---------------|
| `testScene` | 41     | -0.12         | -0.01  | 0.01          |
| `be`        | 3241   | -0.09         | 0.00   | 0.02          |
| `lab`       | 3134   | -0.12         | -0.01  | 0.03          |
| `as`        | 2540   | -0.33         | -0.11  | 0.01          |
| `as2`       | 1318   | -0.26         | -0.20  | -0.15         |
| `jr`        | 7171   | -0.64         | -0.19  | -0.10         |
| `it`        | 2855   | -0.34         | 0.00   | 0.01          |
| `ij`        | 7831   | -0.42         | -0.24  | -0.07         |

`as2` uses `as4.wtd`; the level `sum` has no plants. So the rule holds on all
terrain files. That plants tend to reach a little below the ground is expected.
These marks are too coarse to check the details of the surface.

**Other readings,** compared at the same places, fit worse:

- while computing, continuing a missing end in a straight line, half of that, or
  mirrored: the middle difference grows from 0.05 to 0.75 or more,
- the surface over all grid points instead of the leaves, with the corners at
  `N` as above: differences up to 1.05,
- bilinear squares instead of triangles: up to 0.81,
- leaves of size 8 as two triangles: up to 0.48,
- corners at `N` made like a new point of the grid: up to 11.5 beyond the last
  grid point.

**Changed files.** Copies of `testScene.wtd` with single values changed, with all
widths and lengths kept and `M` adjusted, were loaded by the game. The positions
before and after were compared with the change which the rule predicts. In the
first test, two places far from the changed values stayed exactly the same.

| Change                                          | Within 0.15 of the prediction |
|-------------------------------------------------|-------------------------------|
| sign of two `v2` of squares of size 32          | 31 of 35                      |
| third number of the header + 8000               | 8 of 9                        |
| `v2` of the root                                | 20 of 25                      |
| `v2` of a square of size 64                     | 19 of 20                      |
| `v1` and `v3` of two squares of size 64         | 20 of 21                      |

The heights between grid points follow the surface above.

Most of the others lie at or near the border of the area, where the player does
not always stand firmly. These tests also led to the weights of step 1, so they
are not independent evidence for them.

## Flat terrain objects

Interpretation: the placements of the class `CTerrainObj` (see
[valuetable.md](valuetable.md)) are flat objects, and many of them have the
height 0 although the ground around them is higher. They are probably laid onto
the terrain by the game.

The class and the name almost always agree: on the 10 levels all 25975
placements of the class are named `TrnObj...`, except `Trn0bj_ledgetran07-00` in
`as2.grf` (with a zero). The only placement named `TrnObj...` without the class
is `trnobj_gorgerim04-00` in `ij.grf`, whose property set has no `Class`. We go
by the class.

Not all of them are flat. Of the 10 levels, 60 such placements reach more than
0.05 units from their lowest to their highest point, by up to 90 units. Most of
them lie far below the ground (up to 268 units), the others lie on it and
follow its slope. In `lab.grf` they include the large grounds of the lab, `TrnObj_LabBase20`
and `TrnObj_LabBase22`, each about 512 by 512 units and 10 to 65 units below the
surface. None of them looks like an object meant to stand on the terrain, so the
class alone decides that an object is laid onto it.

Some lie beside the terrain square altogether: 40 to 71 placements per level, at
height 0 except a few up to 646 in `it.grf`. Among them are the 40 blood marks of
block `454D9C65` (see [scene.md](scene.md)), and on most levels copies of
`TrnObj_Veg`, `TrnObj_Ingentown` and the tableaus `TrnObj_PVtableau` and
`TrnObj_JRTableau`. Interpretation, not checked further: objects kept in
store, which the game may place while running. With nothing to lie on, the viewer draws them as models where
they are. Up to 27 per level reach over the edge of the square; only their part
on the terrain is drawn.

## Third number

The third number of the header, times zs, is the height from which the rule
starts. Raising it in a copy of `testScene.wtd` by 8000 raised the ground by
8000 times zs (2.5 units) at all places measured. The two files of the same area
have nearly the same product (142.2 and 143.1).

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

- Whether a corner with a coordinate of `N` always takes the height two leaf
  sizes inwards. At the border of `testScene.wtd` all leaves have size 4, so a
  fixed distance of 8 fits as well.
- Whether the game divides every leaf larger than 4, or those with finer
  neighbors, and how leaves larger than 8 are cut. The positions on `be.wtd` lie
  on leaves of 8 to 32 grid steps and do not tell.
- Positions in the game have been compared on `testScene.wtd` and `be.wtd` only.
- Whether the game computes in whole multiples of `zs`. This changes the heights
  by less than can be read in the game.
