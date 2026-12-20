# Material blocks (`.grf`, block type `0x0020`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are unsigned 32 bit little-endian integers.

A material has a number of slots. Each slot names up to three textures and has a
color.

## Layout

With N slots the block has `24 * (N + 1)` bytes.

| Size    | Meaning                               |
|---------|---------------------------------------|
| 1       | N: number of slots                    |
| N       | first texture of every slot           |
| N       | second texture of every slot          |
| N       | third texture of every slot           |
| 3 * N   | color of every slot: red, green, blue |
| 5       | always 0                              |

The sizes are given in values of 4 bytes.

## Textures

Each texture is a key into the name table of the container, see
[container.md](container.md). The name is either a file name starting with `Map\`
or empty, which means that there is no texture. These keys have no data block.
How the pixel data of a name is found is described in [texture.md](texture.md).

| Position | Most names end with | Meaning     |
|----------|---------------------|-------------|
| first    | `t2`                | color map  |
| second   | `o8`                | opacity map |
| third    | `b8`                | bump map    |

A second or third texture only occurs together with a first one, mostly with the
same name apart from the ending. Objects whose names start with `V` (plants)
mostly have a second texture (95 %) and almost never a third one. Objects whose
names start with `P` (items such as weapons) often have a third texture (39 %).

The face records of a polygon model select one of the slots, see
[geometry.md](geometry.md).

### Evidence

The figures compare the materials with the textures which are found for their
names, 12905 textures on all levels, see [texture.md](texture.md).

**First position:** the images found by this name show color maps.

**Third position:** the 2300 textures of slots with a third texture are all 16
bit images with a palette, which hold relief. No texture of a slot without a
third texture is of this kind.

**Second position:** whether a slot names a second texture agrees with the
transparency value of the texture (value 7 of its record):

| Second texture | Value 7 not 0 | Value 7 is 0 |
|----------------|---------------|--------------|
| named          | 3863          | 15           |
| not named      | 10            | 9017         |

- In textures with a palette, value 7 is not 0 for 3821 of the slots with a
  second texture, and all of these images have transparent texels. In images of
  level `be`, which were looked at, such texels cut out the outlines of leaves
  and trees.
- The 10 images without a second texture and with a value 7 not 0 are the
  pictures of the sky, see [atmosphere.md](atmosphere.md).
- Of the 15 with a second texture and 0, 10 are the same texture `pmf06t2.bmp`
  on every level. It has no palette, and its texels hold the opacity themselves.
  The other 5 have no transparent texel, see
  [below](#second-textures-without-effect).

### No texture of its own

No texture ID belongs to a second name: not with the rule for a single name, and
not combined with the first or third name like a bump map. Where a texture is
transparent, this is part of the color texture itself, as texels with the first
palette color or as the opacity channel. So a reader does not need an image for
the second name.

The texture ID does not depend on the second name either. No combination of first
and third name occurs both with and without a second texture.

### The transparent area follows the second name

The transparent area of an 8 bit texture is the set of its texels with the first
palette color. 23 second names (file names without the level folder) are the
only second texture of two or more different color maps. For 21 of them all
these textures have the same transparent area, which is not empty for 20.

Interpretation: the second name is the mask which was merged into the color
texture when the files were made.

### Different masks for one texture

18 times (counted per level) materials name two different second textures for the
same first name, although there is only one texture for it. All are plants except
one. Each transparent area was compared with the areas of textures where one of
the two names is the only second texture:

| First name (shortened)   | Cases | Result                                            |
|--------------------------|-------|---------------------------------------------------|
| `vcubanpalmd_00`, `e_00` | 4     | the area equals that of one of the two names      |
| `vcubanpalma_02`         | 4     | not the area of `a_01o8`; `b_01o8` is never alone |
| `vbgtrleaves01`          | 2     | the area of `01o8`; `02o8` is never alone         |
| `v_willowumbrella02`     | 1     | the area of `04o8`; `02o8` is never alone         |
| `vplaingrass00`          | 6     | neither name is ever alone                        |
| `pclipside00`            | 1     | neither name is ever alone                        |

No simple rule chooses the mask. In `jr`, the texture of `vcubanpalmd_00` has the
area of `e_00o8`, although 9 slots name `d_00o8`, the first of them before the
only slot with `e_00o8`. So it is neither the mask of most slots nor the one
named first in the container. In `ij` it is not the one named first or last. This
assumes that a mask file has the same content on every level.

For a reader this has no effect, as the texture already holds the chosen area.

### Second textures without effect

The 5 combinations without a transparent texel are a road, two kinds of gravel, a
rusty surface and one with the name `pmlfterbutt00`. No other color map uses
their 4 second names (both kinds of gravel share one), so there is no texture to
compare with. Other second names with `trans`, as in the one of the gravel, do
give transparent areas.

Interpretation: these masks mark no texel as transparent. Whether the mask files
held something else, for example partial opacity, cannot be read from the level
files.

Three of the five, the road and both kinds of gravel, belong to flat terrain
objects (names starting with `TrnObj`, see [terrain.md](terrain.md)): six
placements in `as` and two in `ij`, at the height 0, with all their faces facing
straight up. Such objects are laid onto the terrain. For terrain objects a mask
normally does cut out texels: 221 of the 224 combinations of color map and mask
on terrain objects (counted per level) have transparent texels, and these three are the only ones
without. The names of the gravel objects, `trnobjc_gravelbleed00` and `01`, and of
their mask, `tjngltrans07o8`, suggest a soft transition into the ground around.
The other two belong to parts of three-dimensional models, by their names a
spring (`it`) and the base of a lifter (`jr`), with upright faces.

The textures of the road and the gravel have no black texel. So a scheme in which
black stands for transparent, as with additive blending, would not cut them
either. Nothing in the material block selects a way of blending.

Black also does not seem to have been lost when the mask was merged. The palettes
of the road and the gravel have colors close to black (`0x020100`, `0x020101`)
which no texel of the road and of the first gravel uses, although a black texel
of an earlier image would have been given such a color. The road texture shows
grass painted at its left and right edges, and the faces of the road use the
texture across its whole width.

The texture of the lifter base is pure black in 30 % of its texels. This black
lies outside the outlines of its faces: of the texels inside them 0.3 % are
black, of those outside 53 %. So the faces are cut to the shape of the part, and
its black background is never shown.

## Color

The color of a slot is a group of three values, red, green and blue, each between
0 and 255. The groups of all slots follow each other, unlike the textures, which
are stored list by list.

- All 29099 slots with textures have `128, 128, 128`.
- Slots without a texture have other colors, most often `178, 178, 178`, also
  for example `102, 178, 102` or `255, 0, 0`.

### Groups, not lists

With one slot both readings are the same. Of the 4175 materials with two or more
slots, all but one have the same color in every slot, so both readings give the
same result for them too. The one material that tells them apart is that of
`Sphone00-00` in `jr`, with 42 slots, of which only slot 39 (counted from 0) has no texture. Its
126 color values are `128` except for the values 117 to 119 (counted from 0),
which are `178`.

| Reading                     | Slot 39 (no texture) | Slots 33 to 35 (textures) |
|-----------------------------|----------------------|---------------------------|
| one group per slot          | `178, 178, 178`      | `128, 128, 128`           |
| one list per channel        | `128, 128, 128`      | `128, 128, 178`           |

Read as groups, the only slot without a texture has the usual color of such
slots, and every slot with a texture is neutral. Read as lists, the three
`178` land as blue in three slots with textures, and these were the only
exceptions to `128, 128, 128`. So the colors are stored as groups.

The order is red, green, blue. The evidence is one exact match: in the level `ij`
a fog trigger has the properties `R`, `G`, `B` = 157, 202, 251 (see
[valuetable.md](valuetable.md)), and the material without texture of the backdrop
object stores 157, 202, 251 in this order. It assumes that backdrop and fog are
meant to have the same color.

The colors of [textures](texture.md) are stored the other way round, with blue
first.

## Structures

The structures illustrate the layout; they are not types of the engine. All values
are little-endian and follow each other without padding.

```cpp
struct SSlotColor
{
    std::uint32_t uRed, uGreen, uBlue; // 0 to 255
};

// N is the first value of the block.
template <std::size_t N>
struct SMaterialBlock
{
    std::uint32_t uSlotCount;       // N
    std::uint32_t uFirstTexture[N]; // name keys: color map
    std::uint32_t uSecondTexture[N];// opacity map
    std::uint32_t uThirdTexture[N]; // bump map
    SSlotColor    color[N];
    std::uint32_t uZero[5];
};
static_assert(sizeof(SMaterialBlock<1>) == 48);
static_assert(sizeof(SMaterialBlock<3>) == 96);
```

## Verification

On the 10 level files (34107 slots), every material block has this size, every
texture is a key with a `Map\` name or an empty name, and the last five values
are 0.

## Open questions

- What the masks of the 5 combinations without a transparent texel contained,
  and whether the original game blends the road and gravel terrain objects softly
  into the ground. This can be seen in the game at the placements named above.
- How the mask was chosen when materials name different ones, and which one was
  used in the cases where this cannot be compared.
- Why 2 second names give different transparent areas for different color maps.
