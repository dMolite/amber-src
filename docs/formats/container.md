# Level container (`.scn`, `.grf`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the
game. No third-party documentation of the game was used. All values
are unsigned 32 bit little-endian integers unless noted otherwise.

## Packing of `.grf`

A `.grf` file is a container compressed with Microsoft's SZDD format, a general
standard (LZSS, 4 KiB window). A `.scn` file is stored without compression.
Verified on 10 `.grf` files: each unpacks to exactly the announced size.

## Header (48 bytes)

| Offset | Meaning                         |
|--------|---------------------------------|
| 0      | magic `0x0ACEBABE`              |
| 4      | size of the (unpacked) file     |
| 8      | number of directory entries     |
| 12     | number of name records          |
| 16     | size of the name table in bytes |
| 20     | offset of the name table        |
| 24     | six values, identical in all files: 0, 12, 10, 0, 0, 0 (meaning unknown) |

## Directory

Starts at offset 48, one entry of 32 bytes each.

| Offset | Meaning                                             |
|--------|-----------------------------------------------------|
| 0      | key                                                 |
| 4      | always 0                                            |
| 8      | offset of the data block                            |
| 12     | size of the data block                              |
| 16     | always 0                                            |
| 20     | always 0                                            |
| 24     | block type, see below; `0x80000000` in `.scn` files |
| 28     | block ID: `0x80000000` + index of the entry         |

Several entries may have the same key (seen in `.grf`). The data blocks follow
the directory without gaps and end where the name table begins.

## Block types in `.grf`

| Type     | Name in the name table | Per file                   |
|----------|------------------------|----------------------------|
| `0x0001` | `.header`              | one                        |
| `0x0002` | `.region`              | one                        |
| `0x0004` | name of an object      | as many as `.geometry`     |
| `0x0008` | `.geometry`            | many                       |
| `0x0010` | `.mapping`             | many                       |
| `0x0020` | `.material`            | as many as `.mapping`      |
| `0x2000` | `.valuetable`          | one                        |

Blocks refer to each other by block ID:

- `.header` (8 bytes) holds the container magic followed by a block ID.
- An object block has 28 bytes. Its second value is the ID of a geometry block;
  the third is the ID of a mapping block or not a reference to one. The meaning
  of the first value is unknown.
- A mapping block starts with the ID of a material block.
- A material block has a size of `24 * (first value + 1)` bytes.
- Geometry blocks are described in [geometry.md](geometry.md). The first value of
  a polygon model is the ID of a material block or 0.

## Name table

Reaches to the end of the file.

| Field   | Meaning                                    |
|---------|--------------------------------------------|
| key     | matches the key of directory entries       |
| length  | length of the name including the zero byte |
| unknown | 1 in `.scn`, several small values in `.grf` |
| name    | `length` bytes, zero terminated            |

Every key of the directory has a name. A name does not need to have an entry.
Among the names without an entry are file names starting with `Map\`, which
material blocks refer to by key. Such a key never has a data block.

## Open questions

- Meaning of the unknown fields.
- Content of the data blocks other than those described above.
- Where the pixel data of the textures is stored.
