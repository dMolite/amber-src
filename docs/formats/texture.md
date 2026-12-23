# Textures (`.pid`, `.spz`, `.swp`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned little-endian, 32 bit unless noted otherwise.

Each level has two texture files, `<level>-130.pid` and `<level>-130.spz`. The
`.spz` file holds the compressed pixel data, the `.pid` file is its directory.
A `<level>-130.swp` file holds the same pixel data unpacked, see below.
LZSS and CRC32 are general, publicly documented methods.

## Compression of `.spz`

The first value is the size of the unpacked data. The rest is LZSS:

- A flag byte describes the next 8 items, lowest bit first. A set bit is a
  literal byte, a clear bit a match of two bytes `a`, `b`.
- Window position of a match: `a | (b & 0xF0) << 4`. Length: `(b & 0x0F) + 3`.
- The window has 4096 bytes. Writing starts at position 4078.

Some matches read parts of the window that have not been written yet. The window
is filled with 0: counting also the later copies of such bytes, 228224 bytes of
the 10 levels depend on this value. 34303 of them, in three levels, belong to no
texture, and all other bytes which belong to no texture are 0 (see below).

This differs from the SZDD packing of `.grf` files, which starts at another
window position.

The unpacked data has two areas: one from offset 0 (length given by the `.pid`
header) and one from offset `0x600000`.

## Unpacked pixel data (`.swp`)

A `.swp` file is the unpacked data of the `.spz` of the same name, without the
size value in front: its length is that size. The game writes the `.swp` of a
level into its own folder when it starts the level, and deletes old ones again
once they take too much room together; so only the levels played last have one.
The disc holds `be-130.swp` and `lab-130.swp`, and the `.swp` files of four levels
were found beside an installed game: `be`, `lab`, `TestScene` and `TestScnNght`.
Each of the four is byte for byte the unpacked `.spz` of its level. Custom levels
ship a `.swp` instead of a `.spz`.

A reader takes the `.spz` and falls back to the `.swp` when there is none.

## `.pid` header (32 bytes)

| Value | Meaning                                                   |
|-------|-----------------------------------------------------------|
| 0     | always `0x130`, matching the `130` in the file names; probably the format version |
| 1     | unknown, always 16, see below                             |
| 2     | offset of the records                                     |
| 3     | number of records                                         |
| 4     | offset of the palettes, always 32                         |
| 5     | number of palettes                                        |
| 6     | start of the second pixel area, always `0x600000`         |
| 7     | used length of the first pixel area                       |

The file ends after the records: `offset + 56 * number`.

What value 1 means cannot be tested with these files, as it is the same in all of
them. The offsets of the pixels are multiples of 8 for the 8 bit textures, of 16
for the 16 bit textures with rows of 1024 bytes and of 32 for those with their
own row distance; nothing shows that the value means one of these.

## Palettes

The palettes follow each other and end where the records start.

| Bytes  | Meaning                                              |
|--------|------------------------------------------------------|
| 4      | size of the palette: `16 + 4 * N`                    |
| 4      | N: number of colors                                 |
| 4      | palette ID, see below                                |
| 4 * N  | colors, bytes in the file: blue, green, red, 0      |
| 4      | unknown                                              |

Read as a little-endian integer a color is `0x00RRGGBB`. Which byte is red and
which is blue was confirmed by looking at images (brown wood, yellow signs) of
one level.

The first color is usually `0x0000FF` (pure blue), probably the transparent
color.

The ID is derived from the colors: for 182 of 188 palettes it is
`(XOR of colors 1 to N-1) << 2`, XOR color 0. Equal color tables have equal
IDs. Each of the 6 other palettes is used by one 8 bit texture, and no
contiguous range of its colors gives its ID in this way. All 6 textures are
pictures of the sky (names starting with `sky`); the other 6 pictures of the sky
have palettes whose ID follows the rule. Interpretation: the colors of these
palettes were changed after the ID had been computed.

The value behind the colors takes 22 different values on all levels, 79 times
`0xBAADF00D`, a common filler of memory which was never written. Three of its
other values also occur as value 11 of texture records. It probably has no
meaning.

## Records (56 bytes)

| Value | Meaning                                                            |
|-------|--------------------------------------------------------------------|
| 0     | size of the record, 56                                             |
| 1     | offset of the pixels in the unpacked `.spz` data                   |
| 2     | width                                                              |
| 3     | height                                                             |
| 4     | distance between two rows in bytes                                 |
| 5     | bits per texel: 8 or 16                                            |
| 6     | color; for 8 bit textures close to the average color             |
| 7     | transparency: 0, 8 or 1, see below                                 |
| 8     | kind of a 16 bit texture: 16, 1 or 0, see below; 0 for 8 bit       |
| 9     | flags: 0, or `0x02000000` for the texture of the occluders         |
| 10    | number of the palette, or -1                                       |
| 11    | unknown, probably without meaning                                  |
| 12    | texture ID; shared by a base image and its mipmaps                 |
| 13    | 0 for the base image. For a mipmap: width in bits 0 to 8, height in bits 10 to 18 |

Value 6 against the average of the texels that are not transparent, for all base
images; the difference is the mean over the three channels, "far off" means more
than 40 of 255 in one channel:

| Kind of image          | Images | Mean difference | Far off |
|------------------------|--------|-----------------|---------|
| 8 bit                  | 10561  | about 3         | 2       |
| 16 bit without palette | 52     | 12              | 0       |
| 16 bit with palette    | 18193  | about 30        | 6013    |

Among the images with 16 bits and a palette 526 have pure white in value 6, for
example barrels and dinosaurs. What the value means there is unknown. Where a
view needs one color for such an image, we use the average.

Textures lie side by side in the pixel data, like in an atlas.

With the sizes from values 2 to 5, no byte of the unpacked data belongs to two of
the 89013 records, and every byte which belongs to none is 0. Read with 2 bytes
for every texel, the records would overlap.

Other readings do not fit:

| Reading                                       | Bytes claimed twice | Bytes not 0 left over |
|-----------------------------------------------|---------------------|-----------------------|
| as described                                  | 0                   | 0                     |
| width and height swapped                      | 97 million          | 84 million            |
| rows without gaps, row distance not used      | 217 million         | 187 million           |
| rows going towards lower offsets              | 96 million          | 91 million            |

The row distance (value 4) shows how a texture is stored:

| Records                   | Row distance                          |
|---------------------------|---------------------------------------|
| all 45176 with 8 bit      | 512                                   |
| 7650 with 16 bit          | 1024                                  |
| the other 36187 of 16 bit | `2 * width`, rounded up to 4          |

The 8 bit textures form pages of 512 x 256 texels, counted from offset 0: none
crosses a line between two pages, all have sides which are powers of two, and
more than 99 % start at a multiple of their width and of their height.

The 16 bit textures with a row distance of 1024 form such pages too, but a page
can start anywhere, at a multiple of 32 bytes, and not only at a multiple of
1024. That is why 545 of them reach over a multiple of 1024. Tested was a grid
of 512 x 256 texels in which every texture starts at a multiple of its width and
of its height, with the base of the grid free:

- Taken in the order of their offsets, the 7647 textures with sides which are
  powers of two fall into 104 stretches, each with one base. 63 stretches with 20
  or more textures hold 7389 of them.
- The same sizes at offsets moved by chance give 3739 stretches.
- In the large stretches, 4786 textures belong to a base which is no multiple of
  1024.

The textures with their own row distance are stored one by one.

## Kinds of 16 bit textures

| Value 8 | Records | Texel                    | Smaller versions     |
|---------|---------|--------------------------|----------------------|
| 16      | 43259   | color index and relief  | most images have some |
| 1       | 526     | color index and relief  | none                 |
| 0       | 52      | color, without palette  | none                 |

The images with 1 lie in the second pixel area, those with 0 in the first one;
both have rows of 1024 bytes. Exactly the images with 1 have `0xFF` as the highest
byte of value 6.

### 1 against 16

The value 1 goes with the property `Curved` of the placements, see
[valuetable.md](valuetable.md). All 526 images with 1 are found by the names of a
material. Of the images with 16, 1774 are. Counted for these:

| Value 8 | Used by a placement with `Curved` = true | Not used by one |
|---------|------------------------------------------|-----------------|
| 1       | 511                                      | 15              |
| 16      | 48                                       | 1726            |

- 97 % of the images agree. No other truth value separates the two kinds as well.
- Most images with 1 belong to animals (90 %) and to triangle models (90 %).
- The 15 images with 1 and without `Curved` all belong to one object, `BrachiB`.
- Most of the 48 images with 16 and `Curved` belong to barrels.

Faces of objects with `Curved` have textures of their own in the file, see
[Pieces for single faces](#pieces-for-single-faces).

Interpretation: `Curved` marks surfaces which the game draws as curved ones, with
the help of these pieces, and 1 marks most of the textures used for them. The
value follows the property closely but not exactly, so it may have been chosen
when the files were made. What the game does with the value and the pieces while
running was not observed.

## Transparency and flags

The figures are taken from the base images of all 10 levels.

**8 bit textures:** value 7 is 8 exactly when the texture has texels with the
first palette color, which is pure blue. This holds for all 10566 images: 3767
with the value 8 have such texels, 6799 with the value 0 have none. Materials
name a second texture (opacity map) for 3757 of the 3767, and for 5 of the
others.

**16 bit textures:** here the value does not follow from the texels, as many
unnamed pieces have texels of the first color outside their triangle. Among the
textures which are found by name and have a palette:

| Value 7 | Images | Texels of color 0 | With an opacity map |
|---------|--------|--------------------|---------------------|
| 0       | 2236   | 6 images           | none                |
| 8       | 40     | all                | all                 |
| 1       | 24     | all                | all                 |

The 24 images with the value 1 are teeth of dinosaurs. Another 42 images with the
value 8 and an opacity map have no palette.

The values 1 and 8 go with the kind of the texture in value 8 of the record:

| Value 7 | With 1 in value 8 | With 16 in value 8 | With 0 in value 8 |
|---------|-------------------|--------------------|-------------------|
| 1       | 24                | 0                  | 0                 |
| 8       | 0                 | 40                 | 42                |

[Pieces](#pieces-for-single-faces) cut from an image with 1 in value 7 have 8
(116 pieces compared), pieces cut from an image with 0 have 0.

Interpretation: 1 and 8 both mark a texture with transparent parts, and 1 is used
for the images with 1 in value 8.

**Value 9** is `0x02000000` for one image per level, in all 10 levels. In the
three levels where it was looked up it belongs to the name `soccludet2.bmp`, a
texture of surfaces which are not drawn.

## Pixels

Rows appear to be stored from bottom to top.

- **8 bit:** each texel is a palette index.
- **16 bit:** the highest bits are the palette index, as many as the palette
  size needs (6 bits for 64 colors). The lower bits hold the relief for bump
  mapping, see below. Palettes of 256 colors are an exception, see further down.

## 16 bit textures without palette

The 52 records with 0 in value 8 have no palette (value 10 is -1). A texel holds
a color with four channels of 4 bits:

| Bits     | Channel |
|----------|---------|
| 0 to 3   | blue    |
| 4 to 7   | green   |
| 8 to 11  | red     |
| 12 to 15 | opacity |

The mean of red, green and blue over all texels of an image, times 16, agrees
with the color in value 6: the largest difference of a channel is 7.8 on average
and never above 14. Every other choice of three of the four groups for red, green
and blue is far off. Drawn with the highest bits as opacity the images show
flames and muzzle flashes, and water.

Looked up by the material slots of the objects in all 10 levels:

| Images | Used by                                                          |
|--------|------------------------------------------------------------------|
| 50     | objects whose name starts with `FMF`, 5 in each level            |
| 2      | ocean surfaces: `Ocean1-00` in `be`, `Ocean-00` and `Ocean1-00` in `jr` |

Interpretation: the `FMF` objects are muzzle flashes.

## Relief

A texel of a 16 bit texture with a palette holds the direction of the surface
normal as two angles:

| Bits     | Meaning                                                           |
|----------|-------------------------------------------------------------------|
| 0 to 3   | I: inclination; the normal leans by `(15 - I) * 6` degrees        |
| 4 to 9   | D: direction in which the normal leans, 64 steps for a full turn  |
| 10 to 15 | palette index (64 colors; for 256 colors see below)             |

With `x` along the columns, `y` along the rows in stored order, `z` out of the
surface, `a = D * 360 / 64` degrees and `h` the length of the part of the normal
which lies in the surface:

    normal = (-h * sin(a), h * cos(a), sqrt(1 - h * h))

So D = 0 leans towards higher rows, and with the rows shown from bottom to top
growing values turn counter-clockwise.

`h = sin((15 - I) * 6 degrees)`, which is the same as `cos(I * 6 degrees)`. So
I = 15 is flat and I = 0 lies in the surface. How this was measured is described
under [Pieces for single faces](#pieces-for-single-faces).

Flat texels mostly have D = 48 (85 % in textures with 16 in value 8 of their
record). With I = 15 the direction has no effect.

### How this was found

- Neighboring texels show that bits 0 to 3 form a number of their own: higher
  bits change less often, and the pattern starts again at bit 4.
- Flat areas have I = 15 together with a few particular values of D.
- The normals of a relief belong to a surface with heights. So the slopes around
  every cell of 2 x 2 texels have to add up to zero. This was measured on all 10
  levels as a remainder, where 0 means that every cell agrees. For textures with
  64 colors and 16 in value 8 it is 0.32 with the reading above, 0.44 with D
  turning the other way, and 0.86 with D values drawn at random.
- Of all divisions into inclination and direction which were tried, bits 0 to 3
  and bits 4 to 9 leave the smallest remainder.
- This test gives the direction only up to a half turn, that is it does not tell
  whether details stand out or are sunk in. This was first judged by eye on relit
  textures of two levels (screws and handles stand out) and then measured with
  the pieces.

Records with 1 in value 8 hold relief in the same way.

## Pieces for single faces

15893 base textures of 16 bit are reached by no name. They have 16 in value 8, a
row distance of their own, and most have sides which are not powers of two. Each
shows one face of a model: the part of a texture inside the outline given by the
texture coordinates of the face, with color 0 around it (seen on pictures of the
pieces of one level).

### Which faces

A piece was assigned to a face by its content: the face uses a texture with the
palette of the piece, and size and color indices agree as described below. This
works for 15591 of the 15893 pieces. The other 302 are 5 x 5 texels with fewer
than 8 texels of a color other than 0, too few to be compared. Interpretation:
they belong to very narrow faces.

| Assigned pieces | Object of the face    | Value 8 of the texture   |
|-----------------|-----------------------|--------------------------|
| 14654           | has `Curved` = true   | 1                        |
| 593             | has `Curved` = true   | only 16                  |
| 344             | `BrachiB` only        | 1                        |

- So the property `Curved` decides which faces have pieces; `BrachiB` is the only
  exception. Value 8 of the texture is 1 for most of them, but not for all.
- Faces of polygon models have one piece for the whole face.
- Many pieces fit several faces with the same texture coordinates and colors.
- Not every object with `Curved` was found among the faces of a piece; why was not
  examined.
- In the order of the `.pid` records, the pieces of a palette roughly follow the
  order of the models in the container and of their faces. For three models, the
  mean brightness of the pieces and of the texture parts of the faces, both taken
  in this order, correlates with 0.94 to 0.99.

### Size and place

With `u` and `v` as the texture coordinates of the face in texels of its texture:

    width  = floor(max u) - floor(min u) + 5
    height = floor(max v) - floor(min v) + 5

Texel (0, 0) of the piece corresponds to texel
`(floor(min u) - 2, floor(min v) - 2)` of the texture.

All 15591 assigned pieces have exactly this size, and every texel of theirs with
a color other than 0 has the color index of the texture at this place.

### IDs of the pieces

How the texture ID of a piece is formed is not known. Levels with the same start
value hold pieces of equal faces. For 986 such pairs, the difference of the two
IDs fits neither a CRC32 of a text with the level folder in it, as for the names
of textures, nor a CRC32 which starts from the ID of the texture, of the geometry
or of the mapping.

The IDs behave like random numbers:

- Over all 15893 pieces, every bit is set in 49.0 % to 50.8 % of the IDs.
- No difference between neighbors in the directory, or between a piece and its
  texture, comes back in a way which would show a rule.
- Take a CRC32 of a part for the object or level, followed by a part of fixed
  length for the face. Then the XOR of the two IDs is the same for all faces of a
  pair of objects or levels. Between objects of one level (3788 faces compared)
  and between levels (2361 faces), no XOR comes back for the same pair. So the
  IDs are not built like this.

### Relief of a piece

The color index of a piece is copied, the relief is not. It holds the normal in
the frame of the model: the relief of the texture put on the normals of the
corners, interpolated over the face. The normal is stored relative to one of the
six directions of the coordinate axes, the one closest to the normal of the face.
I is the angle to this direction as above. With `a = D * 360 / 64` and
`h = sin((15 - I) * 6 degrees)`, the two other parts of the normal are:

| Axis    | Parts                                |
|---------|--------------------------------------|
| +z, -z  | (x, y) = (-h * sin(a), h * cos(a))   |
| +y      | (x, z) = (-h * sin(a), h * cos(a))   |
| -y      | (x, z) = (-h * sin(a), -h * cos(a))  |
| +x      | (y, z) = (h * cos(a), -h * sin(a))   |
| -x      | (y, z) = (h * cos(a), h * sin(a))    |

The third part lies along the axis.

### The inclination, measured with the pieces

Where a texture is flat (I = 15), the piece holds the normal of the model alone,
which is known from the geometry. For 317497 such texels, the angle between this
normal and the axis was grouped by the I of the piece. Nothing is fitted here.

| I  | Median angle | (15 - I) * 6 | I | Median angle | (15 - I) * 6 |
|----|--------------|--------------|---|--------------|--------------|
| 15 | 2.0          | 0            | 7 | 48.5         | 48           |
| 14 | 6.5          | 6            | 6 | 52.8         | 54           |
| 13 | 13.2         | 12           | 5 | 58.8         | 60           |
| 12 | 19.1         | 18           | 4 | 66.0         | 66           |
| 11 | 24.8         | 24           | 3 | 71.2         | 72           |
| 10 | 30.5         | 30           | 2 | 76.8         | 78           |
| 9  | 35.8         | 36           | 1 | 82.8         | 84           |
| 8  | 41.9         | 42           | 0 | 87.3         | 90           |

For texels of a texture which are not flat, its relief was turned onto the
interpolated normal (columns and rows giving the directions in the surface) and
compared with the normal stored in the piece, on 130750 texels:

| Reading of the relief of the texture    | Median difference in degrees |
|-----------------------------------------|------------------------------|
| as described                            | 7.2                          |
| `h = (15 - I) / 15`                     | 12.7                         |
| `h = sqrt(1 - (I / 15)^2)`              | 19.0                         |
| relief left out                         | 22.5                         |
| direction turned by a half turn         | 42.1                         |
| mirrored along the columns              | 25.3                         |
| mirrored along the rows                 | 23.7                         |

## 16 bit textures with 256 colors

`testscene` and `testscnnght` have 254 records of 16 bit textures whose palette
has 256 colors. Their texels are built like the others: relief in bits 0 to 9,
6 bits above it. 6 bits cannot select one of 256 colors. They hold the **lower 6
bits of the palette index**; the upper 2 bits are not stored in the texel. So a
texel stands for one of the colors `i`, `i + 64`, `i + 128` and `i + 192`.

This was found with other levels, which hold textures of the same size with the
same bits 0 to 9, but with 64 colors. That was the case for 82 of the 103 base
textures. Compared with the colors there (differences summed over red, green and
blue, per texel):

| Choice from the palette of 256 colors       | Mean difference |
|----------------------------------------------|-----------------|
| the best of all colors                      | 13              |
| the best of the four colors named above     | 18 to 19        |
| the same with a random value in place of `i` | 81              |

The closest of all 256 colors has `i` as its lower 6 bits in 41 % of the texels;
by chance it would be about 2 %. Taking the best of the four colors gives clean
pictures, taking color `i` or the highest 8 bits of the texel gives noise.

Interpretation: the upper bits were cut off when these files were written. A
texel with `i` = 0 can then not be told apart from the transparent color.

We regard these textures as faulty data: the right colors cannot be read from
the file, and only the two test levels have such textures. No attempt to restore
them is planned.

## Finding the texture of a name

The texture ID is a CRC32 (the common one, as in zlib) of the texture file name
of a material slot, see [material.md](material.md). Names are the complete names
from the name table, in lower case. `f` is a 32 bit float, `start` is a start
value for the CRC32 that depends on the level.

For a slot without a third texture (no bump map):

    id = crc32(first_name + f, start)

For a slot with a third texture:

    id = crc32(third_name + f, crc32(first_name, start) XOR start)

The second texture does not take part.

### The value f

`f` is the property `Diffuse` of a placement, see
[valuetable.md](valuetable.md). Two kinds of placements count:

- a placement whose object uses the material, and
- a placement whose animation names the texture, see below.

Without this property `f` is 1.0. When placements with different values use the
same names, there is a texture for each value.

On all levels, counted as different combinations of names per level:

| Texture found with `f` from                         | Combinations |
|-----------------------------------------------------|--------------|
| `Diffuse` of a placement which uses the material    | 2296         |
| 1.0, no placement which uses it has `Diffuse`       | 10402        |
| `Diffuse` = 0.0 of an animation                     | 84           |
| no texture, see below                               | 33           |

### Animations

Some placements have text values named `Anim00`, `Anim01` and so on, which name
textures, for example of computer screens and waterfalls. Those looked at for
this rule also have the properties `Interval`, `Emissive` = 1.0 and `Diffuse` =
0.0.

The named textures are in slots of other objects, which are not visible, are
named like textures and have no `Diffuse`. Interpretation: these objects only
bring the pictures of the animation into the level.

All 84 combinations which have a texture with `f` = 0.0 and no placement with
`Diffuse` among their users are named by such an animation.

The values of `f` which occur:

| f    | Combinations |
|------|--------------|
| 1.0  | 10435        |
| 1.2  | 1691         |
| 0.9  | 440          |
| 0.0  | 167          |
| 0.5  | 33           |
| 0.2  | 13           |
| 0.3  | 3            |

### Combinations without a texture

33 combinations have no texture:

| Names (shortened)                   | Level                     | Combinations |
|-------------------------------------|---------------------------|--------------|
| waterfall 05 to 14                  | `jr`                      | 10           |
| `abrntrex06` to `11`                | `it`                      | 6            |
| `araptor07` to `10` and `15`        | `testscnnght`             | 5            |
| `r2`                                | four levels               | 4            |
| `ptranqrifle...dr01`                | `ij`, `lab`               | 4            |
| `tijmedcover02`                     | both test levels          | 2            |
| `pdummyred`, `parasurtest`          | `it`                      | 2            |

They fall into three groups:

- **Waterfall (10):** the animation which names these textures has `Anim00` to
  `Anim04` and `Anim09` to `Anim15`, which name the pictures 00 to 04 and 08 to
  14. Textures exist only for 00 to 04, and no animation names 05 to 07.
  Interpretation: the tool which wrote the files stopped at the gap.
- **Variants without bump map (11, the T-Rex and raptor names):** the same color
  name occurs in the level with a bump map, on other animals, and this
  combination has a texture (`f` = 0.9). A reader can use it instead.
- **Single names (12):** most are used only by lights, by parts whose names start
  with `$`, by magnets or by invisible objects; `parasurtest` is used by one
  animal.

No `f` from -2 to 10 in steps of 0.01 with the start value of the level, and none
from 0 to 10 in steps of 0.1 with another start value, gives a texture for them
(matches occur only as often as expected by chance). Interpretation: these
textures are missing from the files.

### Textures of names which no material uses

All base textures of 8 bit which the materials and animations do not reach have a
name too, with `f` = 1.0:

- In `it`, `pmapbase_off_01t2.bmp` and `pmapbase_on_01t2.bmp`, which are in the
  name table of the level.
- 11 textures whose names are not in the name table of their level, but in that of
  another one: `psplylkrhndl00t2.bmp` in `as2`, and `ssecuritypad00key01t2.bmp`
  to `ssecuritypad09key01t2.bmp` in `lab`. The name is built with the folder of
  the level which holds the texture.

### Start values

CRC32 can be computed backwards. For a texture without bump map, each pair of an
ID from the `.pid` file and a texture name with `f` = 1.0 gives one possible start
value. Wrong pairs give values which hardly repeat, the right value shows up for
every matching pair. With 24 names per level it was found 12 to 24 times and every
other value at most 5 times. So the start value can be computed from the level
itself.

Where the values come from is not known. They were not found as numbers in the
files, and no checksum of a text or of file data which was tried gives them,
including every text of up to 6 characters as used in paths (matches only as
often as expected by chance) and file times of the years 1996 to 1999. Nor does
any combination of up to four parts taken from the paths in the scene files, the
level names, file endings and separators give one of them.

The values of the levels of the game:

| Levels                       | Start value  |
|------------------------------|--------------|
| `as`, `be`, `ij`, `it`, `jr` | `0x4724837F` |
| `as2`, `lab`, `sum`          | `0x395A8369` |
| `testscene`                  | `0x3B35A2F8` |
| `testscnnght`                | `0xEF107591` |

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SPixelFileHeader             // start of the .spz file
{
    std::uint32_t uUnpackedSize;
    // LZSS data
};
static_assert(sizeof(SPixelFileHeader) == 4);

struct SDirectoryHeader             // start of the .pid file
{
    std::uint32_t uVersion;         // 0x130
    std::uint32_t uUnknown;         // 16
    std::uint32_t uRecordOffset;
    std::uint32_t uRecordCount;
    std::uint32_t uPaletteOffset;   // 32
    std::uint32_t uPaletteCount;
    std::uint32_t uSecondAreaStart; // 0x600000
    std::uint32_t uFirstAreaLength;
};
static_assert(sizeof(SDirectoryHeader) == 32);

struct SPaletteHeader
{
    std::uint32_t uSize;            // 16 + 4 * N
    std::uint32_t uColorCount;     // N
    std::uint32_t uPaletteId;
    // SColor colors[N];
    // std::uint32_t uUnknown;
};
static_assert(sizeof(SPaletteHeader) == 12);

struct SColor
{
    std::uint8_t uBlue;
    std::uint8_t uGreen;
    std::uint8_t uRed;
    std::uint8_t uZero;
};
static_assert(sizeof(SColor) == 4);

struct STextureRecord
{
    std::uint32_t uRecordSize;      // 0: 56
    std::uint32_t uPixelOffset;     // 1
    std::uint32_t uWidth;           // 2
    std::uint32_t uHeight;          // 3
    std::uint32_t uRowPitch;        // 4
    std::uint32_t uBitsPerTexel;    // 5: 8 or 16
    std::uint32_t uColor;          // 6
    std::uint32_t uTransparency;    // 7: 0, 8 or 1
    std::uint32_t uKind;            // 8: 16, 1 or 0
    std::uint32_t uFlags;           // 9
    std::int32_t  iPalette;         // 10: -1 without a palette
    std::uint32_t uUnknown;         // 11
    std::uint32_t uTextureId;       // 12
    std::uint32_t uMipSize;         // 13: 0 for the base image
};
static_assert(sizeof(STextureRecord) == 56);
```

The parts of a 16 bit texel:

```cpp
// With a palette of 64 colors, value 8 of the record 16 or 1.
constexpr unsigned Inclination(std::uint16_t uTexel) { return uTexel & 0x0FU; }
constexpr unsigned Direction(std::uint16_t uTexel) { return (uTexel >> 4U) & 0x3FU; }
constexpr unsigned PaletteIndex(std::uint16_t uTexel) { return uTexel >> 10U; }

// Without a palette, value 8 of the record 0.
constexpr unsigned Blue(std::uint16_t uTexel) { return uTexel & 0x0FU; }
constexpr unsigned Green(std::uint16_t uTexel) { return (uTexel >> 4U) & 0x0FU; }
constexpr unsigned Red(std::uint16_t uTexel) { return (uTexel >> 8U) & 0x0FU; }
constexpr unsigned Opacity(std::uint16_t uTexel) { return uTexel >> 12U; }
```

## Verification

On the 10 levels:

- Every `.spz` unpacks to exactly the announced size and uses the whole input.
- The four `.swp` files found equal the unpacked `.spz` of their levels.
- No texel of an 8 bit texture lies outside its palette.
- All 89013 records have this layout, all 60202 mipmap records encode their size
  in value 13.
- Textures are found for 12782 of 12815 different texture name combinations of
  the materials, including all with a bump map. The rule for `f` gives all of
  them, 84 through an animation.

The decoding of 16 bit textures and the row order were checked by looking at the
images of one level.

## Open questions

None of these keeps a reader from finding or decoding a texture.

- How the texture IDs of the pieces are formed.
- What the game does with the pieces and with value 1 in value 8 while running.
  To be compared with the original game once the engine can show these surfaces.
- Where the start values come from. They can be computed from each level.
- Meaning of the unknown values.
