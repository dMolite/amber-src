# Material blocks (`.grf`, block type `0x0020`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are unsigned 32 bit little-endian integers.

A material has a number of slots, and each slot names up to three textures.

## Layout

With N slots the block has `24 * (N + 1)` bytes.

| Size    | Meaning                         |
|---------|---------------------------------|
| 1       | N: number of slots              |
| N       | first texture of every slot     |
| N       | second texture of every slot    |
| N       | third texture of every slot     |
| 3 * N   | unknown values                  |
| 5       | always 0                        |

The sizes are given in values of 4 bytes.

## Textures

Each texture is a key into the name table of the container, see
[container.md](container.md). The name is either a file name starting with `Map\`
or empty, which means that there is no texture. These keys have no data block.
Which pixel data belongs to a texture name is not known yet.

Observed endings of the file names (before the extension):

| Position | Most names end with | Often empty |
|----------|---------------------|-------------|
| first    | `t2`                | no          |
| second   | `o8`                | yes         |
| third    | `b8`                | yes         |

What the positions and endings stand for is not confirmed.

The face records of a polygon model apparently select one of the slots, see
[geometry.md](geometry.md).

## Unknown values

Most are 128, also seen often: 178 and 102. Their meaning and their order are not
known.

## Verification

On the 10 level files, every material block has this size, every texture is a key
with a `Map\` name or an empty name, and the last five values are 0.

## Open questions

- Meaning of the three texture positions and of the unknown values.
- Which pixel data belongs to a texture name.
