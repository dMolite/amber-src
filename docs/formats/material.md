# Material blocks (`.grf`, block type `0x0020`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are unsigned 32 bit little-endian integers.

A material has a number of slots. Each slot names up to three textures and has a
colour.

## Layout

With N slots the block has `24 * (N + 1)` bytes.

| Size    | Meaning                          |
|---------|----------------------------------|
| 1       | N: number of slots               |
| N       | first texture of every slot      |
| N       | second texture of every slot     |
| N       | third texture of every slot      |
| N       | red of every slot                |
| N       | green of every slot              |
| N       | blue of every slot               |
| 5       | always 0                         |

The sizes are given in values of 4 bytes.

## Textures

Each texture is a key into the name table of the container, see
[container.md](container.md). The name is either a file name starting with `Map\`
or empty, which means that there is no texture. These keys have no data block.
How the pixel data of a name is found is described in [texture.md](texture.md).

| Position | Most names end with | Interpretation |
|----------|---------------------|----------------|
| first    | `t2`                | colour map     |
| second   | `o8`                | opacity map    |
| third    | `b8`                | bump map       |

The interpretation is well supported. Images found by name show colour maps, and
a third texture goes together with 16 bit images that contain relief. In
addition:

- A second or third texture only occurs together with a first one, mostly with
  the same name apart from the ending.
- Objects whose names start with `V` (plants) mostly have a second texture
  (95 %) and almost never a third one.
- Objects whose names start with `P` (items such as weapons) often have a third
  texture (39 %).

The face records of a polygon model apparently select one of the slots, see
[geometry.md](geometry.md).

## Colour

The three channel values of a slot are between 0 and 255.

- Slots with textures have `128, 128, 128`, with 3 exceptions in 29099 slots.
- Slots without a texture have other colours, most often `178, 178, 178`, also
  for example `102, 178, 102` or `255, 0, 0`.

The order is red, green, blue. The evidence is one exact match: in the level `ij`
a fog trigger has the properties `R`, `G`, `B` = 157, 202, 251 (see
[valuetable.md](valuetable.md)), and the material without texture of the backdrop
object stores 157, 202, 251 in this order. It assumes that backdrop and fog are
meant to have the same colour.

The colours of [textures](texture.md) are stored the other way round, with blue
first.

## Verification

On the 10 level files (34107 slots), every material block has this size, every
texture is a key with a `Map\` name or an empty name, and the last five values
are 0.

## Open questions

- Confirmation of the meaning of the second texture position.
