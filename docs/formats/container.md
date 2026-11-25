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
| 24     | unknown (24 bytes)              |

## Directory

Starts at offset 48, one entry of 32 bytes each.

| Offset | Meaning                          |
|--------|----------------------------------|
| 0      | key                              |
| 4      | observed to be 0 in `.scn` files |
| 8      | offset of the data block         |
| 12     | size of the data block           |
| 16     | observed to be 0 in `.scn` files |
| 20     | unknown                          |
| 24     | unknown                          |
| 28     | unknown                          |

Several entries may have the same key (seen in `.grf`). The data blocks follow
the directory without gaps and end where the name table begins.

## Name table

Reaches to the end of the file.

| Field   | Meaning                                    |
|---------|--------------------------------------------|
| key     | matches the key of directory entries       |
| length  | length of the name including the zero byte |
| unknown | 1 in `.scn`, several small values in `.grf` |
| name    | `length` bytes, zero terminated            |

Every key of the directory has a name. A name does not need to have an entry.

## Open questions

- Meaning of the unknown fields.
- Content of the data blocks.
