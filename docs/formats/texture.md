# Textures (`.pid`, `.spz`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned little-endian, 32 bit unless noted otherwise.

Each level has two texture files, `<level>-130.pid` and `<level>-130.spz`. The
`.spz` file holds the compressed pixel data, the `.pid` file is its directory.
LZSS and CRC32 are general, publicly documented methods.

## Compression of `.spz`

The first value is the size of the unpacked data. The rest is LZSS:

- A flag byte describes the next 8 items, lowest bit first. A set bit is a
  literal byte, a clear bit a match of two bytes `a`, `b`.
- Window position of a match: `a | (b & 0xF0) << 4`. Length: `(b & 0x0F) + 3`.
- The window has 4096 bytes. Writing starts at position 4078.

A few matches (at most some hundred bytes per file) read parts of the window
that have not been written yet. Which value the window is filled with is not
known.

This differs from the SZDD packing of `.grf` files, which starts at another
window position.

The unpacked data has two areas: one from offset 0 (length given by the `.pid`
header) and one from offset `0x600000`.

## `.pid` header (32 bytes)

| Value | Meaning                                                   |
|-------|-----------------------------------------------------------|
| 0     | always `0x130`, matching the `130` in the file names; probably the format version |
| 1     | unknown, always 16                                        |
| 2     | offset of the records                                     |
| 3     | number of records                                         |
| 4     | offset of the palettes, always 32                         |
| 5     | number of palettes                                        |
| 6     | start of the second pixel area, always `0x600000`         |
| 7     | used length of the first pixel area                       |

The file ends after the records: `offset + 56 * number`.

## Palettes

The palettes follow each other and end where the records start.

| Bytes  | Meaning                                              |
|--------|------------------------------------------------------|
| 4      | size of the palette: `16 + 4 * N`                    |
| 4      | N: number of colours                                 |
| 4      | palette ID, see below                                |
| 4 * N  | colours, bytes in the file: blue, green, red, 0      |
| 4      | unknown                                              |

Read as a little-endian integer a colour is `0x00RRGGBB`. Which byte is red and
which is blue was confirmed by looking at images (brown wood, yellow signs) of
one level.

The first colour is usually `0x0000FF` (pure blue), probably the transparent
colour.

The ID is derived from the colours: for 182 of 188 palettes it is
`(XOR of colours 1 to N-1) << 2`, XOR colour 0. Equal colour tables have equal
IDs.

## Records (56 bytes)

| Value | Meaning                                                            |
|-------|--------------------------------------------------------------------|
| 0     | size of the record, 56                                             |
| 1     | offset of the pixels in the unpacked `.spz` data                   |
| 2     | width                                                              |
| 3     | height                                                             |
| 4     | distance between two rows in bytes                                 |
| 5     | bits per texel: 8 or 16                                            |
| 6     | colour; for 8 bit textures close to the average colour             |
| 7     | unknown                                                            |
| 8     | unknown; 0 for 8 bit textures, mostly 16 for 16 bit textures       |
| 9     | unknown                                                            |
| 10    | number of the palette, or -1                                       |
| 11    | unknown, probably without meaning                                  |
| 12    | texture ID; shared by a base image and its mipmaps                 |
| 13    | 0 for the base image. For a mipmap: width in bits 0 to 8, height in bits 10 to 18 |

Textures lie side by side in the pixel data, like in an atlas.

## Pixels

Rows appear to be stored from bottom to top.

- **8 bit:** each texel is a palette index.
- **16 bit:** the highest bits are the palette index, as many as the palette
  size needs (6 bits for 64 colours). The lower bits hold relief information for
  bump mapping; their exact encoding is not known.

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

`f` is the property `Diffuse` of a placement whose object uses the material, see
[valuetable.md](valuetable.md). Without this property `f` is 1.0. When placements
with different values use the same names, there is a texture for each value.

On all levels, counted as different combinations of names per level:

| Placements using the names       | Combinations | Explained by the rule |
|----------------------------------|--------------|-----------------------|
| with `Diffuse`                   | 2308         | 2296                  |
| without `Diffuse`                | 10507        | 10402                 |

- The 12 combinations with `Diffuse` which the rule does not explain have no
  texture with any of the tested values.
- 84 combinations without `Diffuse` have a texture with `f` = 0.0 instead. Their
  objects are not visible and are named like textures, for example of screens and
  waterfalls. They may hold the pictures of animations.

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

### Start values

CRC32 can be computed backwards. For a texture without bump map, each pair of an
ID from the `.pid` file and a texture name with `f` = 1.0 gives one possible start
value. Wrong pairs give values which hardly repeat, the right value shows up for
every matching pair. With 24 names per level it was found 12 to 24 times and every
other value at most 5 times. So the start value can be computed from the level
itself.

The values of the levels of the game:

| Levels                       | Start value  |
|------------------------------|--------------|
| `as`, `be`, `ij`, `it`, `jr` | `0x4724837F` |
| `as2`, `lab`, `sum`          | `0x395A8369` |
| `testscene`                  | `0x3B35A2F8` |
| `testscnnght`                | `0xEF107591` |

## Verification

On the 10 levels:

- Every `.spz` unpacks to exactly the announced size and uses the whole input.
- No texel of an 8 bit texture lies outside its palette.
- All 89013 records have this layout, all 60202 mipmap records encode their size
  in value 13.
- Textures are found for 12782 of 12815 different texture name combinations of
  the materials, including all with a bump map. The rule for `f` gives 12698 of
  them, the other 84 are the cases with 0.0 above.

The decoding of 16 bit textures and the row order were checked by looking at the
images of one level.

## Open questions

- Encoding of the relief bits.
- Where the start values come from.
- Why some objects use `f` = 0.0 without having the property.
- 33 name combinations without a texture.
- Many textures are not reached by any name. Most of them have sizes that are not
  powers of two.
- Meaning of the unknown values.
