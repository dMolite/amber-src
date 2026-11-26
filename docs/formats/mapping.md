# Mapping blocks (`.grf`, block type `0x0010`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit, all floating point values are 32 bit IEEE, little-endian.

A mapping connects a model with its material. An object block refers to its
geometry and to its mapping, see [container.md](container.md). Objects may have
no mapping.

## Short form, used with polygon models

4 bytes: the block ID of a material block. The texture coordinates are part of
the geometry.

## Long form, used with triangle models

The size equals `12 + 8*T + 16*F`.

| Size  | Meaning                                                   |
|-------|-----------------------------------------------------------|
| 4     | block ID of a material block                              |
| 4     | T: number of texture coordinates                          |
| 4     | F: number of triangles, the same as in the geometry       |
| 8 * T | texture coordinates, two floats each                      |
| 12 * F| three indices per triangle into the texture coordinates   |
| 4 * F | material slot of every triangle                           |

The sizes are given in bytes. If T is 0, all indices are 0.

The material slot is always smaller than the number of slots of the material.

## Verification

All 13271 mapping blocks of the 10 level files have one of these two forms with
valid indices.
