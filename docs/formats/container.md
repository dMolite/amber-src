# Level container (`.scn`, `.grf`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are unsigned 32 bit little-endian integers unless noted otherwise.

## Packing of `.grf`

A `.grf` file is a container compressed with Microsoft's SZDD format, a general
standard (LZSS, 4 KiB window). A `.scn` file is stored without compression.
Verified on 10 `.grf` files: each unpacks to exactly the announced size.

The files were made by a packer of the usual binary search tree kind (the public
domain LZSS by Haruhiko Okumura): the window is 4096 bytes, it starts filled with
spaces, writing begins at position 4080 and a match is at most 16 bytes long
(the length field would allow 18). The packer takes the longest match, never
writes a literal where a match of 3 or more exists, and among equal matches the
one its tree finds first. With these rules `PackSzdd` produces all 10 `.grf`
files again byte for byte, including the byte after the mode `A`, which is 0 in
all of them (the last character of the original file name).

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

These blocks exist once per file.

| Block         | What is known                                               |
|---------------|-------------------------------------------------------------|
| `.header`     | 8 bytes: the container magic followed by a block ID, always `0x8000000F`. It names a geometry block in 9 files and a material block in one. |
| `.valuetable` | properties of the placements, see [valuetable.md](valuetable.md) |

The `.region` block, which places the objects in the world, is described in
[region.md](region.md).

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
- names of objects and placements: the number of directory entries plus the
  number of placement records with the key, see [region.md](region.md),
- `.scn` files: always 1, and every key has exactly one entry.

Every key of the directory has a name. A name does not need to have an entry.
Among the names without an entry are file names starting with `Map\`, which
material blocks refer to by key. Such a key never has a data block.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SContainerHeader
{
    std::uint32_t uMagic;           // 0x0ACEBABE
    std::uint32_t uFileSize;        // unpacked
    std::uint32_t uEntryCount;
    std::uint32_t uNameCount;
    std::uint32_t uNameTableSize;
    std::uint32_t uNameTableOffset;
    std::uint32_t uUnknown[6];      // 0, 12, 10, 0, 0, 0
};
static_assert(sizeof(SContainerHeader) == 48);

struct SDirectoryEntry
{
    std::uint32_t uKey;
    std::uint32_t uZero0;
    std::uint32_t uDataOffset;
    std::uint32_t uDataSize;
    std::uint32_t uZero1;
    std::uint32_t uZero2;
    std::uint32_t uType;            // block type
    std::uint32_t uBlockId;         // 0x80000000 + index
};
static_assert(sizeof(SDirectoryEntry) == 32);

struct SObjectBlock                 // type 0x0004
{
    std::uint32_t uKey;
    std::uint32_t uGeometryId;
    std::uint32_t uMappingId;       // 0 without a mapping
    std::uint32_t uZero[4];
};
static_assert(sizeof(SObjectBlock) == 28);

struct SHeaderBlock                 // type 0x0001
{
    std::uint32_t uMagic;
    std::uint32_t uBlockId;         // 0x8000000F
};
static_assert(sizeof(SHeaderBlock) == 8);

struct SNameRecord
{
    std::uint32_t uKey;
    std::uint32_t uLength;          // with the zero byte
    std::uint32_t uUseCount;
    // char szName[uLength];
};
static_assert(sizeof(SNameRecord) == 12);
```

## Open questions

- Purpose of `.header`.
- Content of most data blocks in `.scn` files, see [scene.md](scene.md).
- Meaning of the six constant values in the header.
