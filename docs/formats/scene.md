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
| `Header`           | 1348 bytes in every file; contains a file path        |
| `Partitions`       | unknown                                               |
| `Hierarchy`        | tree, see below                                       |
| `TerrainHierarchy` | tree, see below                                       |
| `TriggerHierarchy` | tree, see below                                       |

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

## Verification

The numbers above were counted on the 10 `.scn` files. In all hierarchy blocks
every parent ID is 0 or the ID of a node of the same block (134412 pairs).

## Open questions

- Content of `Header`, `Partitions` and the hexadecimal blocks.
- Meaning of the node IDs without a matching name.
