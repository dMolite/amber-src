# Scene files (`.scn`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit little-endian.

A `.scn` file is an uncompressed container, see [container.md](container.md).

## Blocks

Every file has five blocks with readable names. All other blocks are named with a
hexadecimal number.

| Name               | What is known                                         |
|--------------------|-------------------------------------------------------|
| `Header`           | 1348 bytes in every file, see below                   |
| `Partitions`       | unknown                                               |
| `Hierarchy`        | tree, see below                                       |
| `TerrainHierarchy` | tree, see below                                       |
| `TriggerHierarchy` | tree, see below                                       |

## Header block

| Offset  | Meaning                                                          |
|---------|------------------------------------------------------------------|
| `0x000` | unknown: 22 in 9 files, 16 in `TestScnNght.scn`                  |
| `0x004` | file path of a `.grf` file, zero terminated                      |
| `0x504` | unknown, always 1                                                |
| `0x508` | unknown: 0 in 9 files, a float (about 3.13) in `TestScnNght.scn` |
| `0x50C` | unknown: 10 in 9 files, 9 in `TestScnNght.scn`                   |
| `0x510` | unknown: 0 in 9 files, a float (about 5.68) in `TestScnNght.scn` |
| `0x514` | always 0, up to the end of the block                             |

The bytes between the path and offset `0x504` are 0 in 7 files. In 3 files they
hold other values that differ between the files.

Interpretations, not confirmed:

- The path field has a fixed size of 1280 bytes. The values behind the path look
  like memory addresses that were left over when the file was written.
- The value at offset 0 may be a version number. The block has the same layout
  in all files, so this is not proven.

## Hierarchy blocks

A list of pairs of 4 byte values:

| Value | Meaning                                |
|-------|----------------------------------------|
| 0     | ID of a node, unique within the block  |
| 1     | ID of the parent node, or 0 for a root |

Many node IDs are the CRC32 (as in zlib) of the name of a placement of the
matching `.grf` file, see [region.md](region.md):

| Block              | IDs that match a placement name |
|--------------------|---------------------------------|
| `Hierarchy`        | 47821 of 88457                  |
| `TerrainHierarchy` | 25975 of 44625                  |
| `TriggerHierarchy` | 975 of 1330                     |

What the other IDs stand for is not known.

## Blocks with hexadecimal names

The name is a number written in hexadecimal digits. For 4915 of 6021 such blocks
it is the CRC32 of a placement name. The content is not understood yet.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SSceneHeaderBlock
{
    std::uint32_t uUnknown0;        // 22 or 16
    char          szLevelPath[1280];// the size is our interpretation
    std::uint32_t uUnknown1;        // 1
    float         flUnknown2;       // 0 in 9 files
    std::uint32_t uUnknown3;        // 10 or 9
    float         flUnknown4;       // 0 in 9 files
    std::uint8_t  uZero[48];
};
static_assert(sizeof(SSceneHeaderBlock) == 1348);

struct SHierarchyNode
{
    std::uint32_t uNodeId;
    std::uint32_t uParentId;        // 0 for a root
};
static_assert(sizeof(SHierarchyNode) == 8);
```

## Verification

The numbers above were counted on the 10 `.scn` files. In all hierarchy blocks
every parent ID is 0 or the ID of a node of the same block (134412 pairs).

## Open questions

- Meaning of the unknown values of the `Header` block.
- Content of `Partitions` and the hexadecimal blocks.
- Meaning of the node IDs without a matching name.
