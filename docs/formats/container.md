# Level container (`.scn`, `.grf`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are unsigned 32 bit little-endian integers unless noted otherwise.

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

Blocks refer to each other by block ID.

## Objects

An object block (`0x0004`) has 28 bytes:

| Offset | Meaning                                     |
|--------|---------------------------------------------|
| 0      | key of the object, the same as in its entry |
| 4      | block ID of its geometry                    |
| 8      | block ID of its mapping, or 0 if it has none |
| 12     | four values, always 0                       |

An object and its blocks form a tree:

    object                    block n
     |- .geometry             block n + 1
     '- .mapping              block n + 2   (optional)
          '- .material        block n + 3

- The blocks follow each other directly in this order.
- Every geometry, mapping and material block belongs to exactly one object.
  Nothing is shared between objects.
- A polygon model names its material in the geometry block as well. It is the
  same block as the one named by the mapping.

The content of the blocks is described in [geometry.md](geometry.md),
[mapping.md](mapping.md) and [material.md](material.md).

Verified on the 10 level files: 17588 objects, 13271 of them with a mapping.

## Other blocks

These blocks exist once per file and are not understood yet.

| Block         | What is known                                               |
|---------------|-------------------------------------------------------------|
| `.header`     | 8 bytes: the container magic followed by a block ID. The ID names a geometry block in 9 files and a material block in one. |
| `.region`     | nothing certain                                             |
| `.valuetable` | contains readable text (looked at in one file)              |

## Name table

Reaches to the end of the file.

| Field     | Meaning                                    |
|-----------|--------------------------------------------|
| key       | matches the key of directory entries       |
| length    | length of the name including the zero byte |
| use count | how often the key is used, see below       |
| name      | `length` bytes, zero terminated            |

The use count was confirmed in these cases:

- block names such as `.geometry`: the number of directory entries with the key,
- texture names and the empty name: the number of references from material
  blocks,
- `.scn` files: always 1, and every key has exactly one entry.

For object names the count is not fully explained yet.

Every key of the directory has a name. A name does not need to have an entry.
Among the names without an entry are file names starting with `Map\`, which
material blocks refer to by key. Such a key never has a data block.

## Open questions

- Content of `.region` and `.valuetable`, purpose of `.header`.
- Content of the data blocks in `.scn` files.
- Meaning of the six constant values in the header.
- What else is counted in the use count of object names.
- Which pixel data belongs to which texture name.
