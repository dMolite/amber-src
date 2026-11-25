# Geometry blocks (`.grf`, block type `0x0008`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the
game. No third-party documentation of the game was used. All integers are
unsigned 32 bit, all floating point values are 32 bit IEEE, little-endian.

There are at least two kinds of geometry blocks. This page describes the
**polygon model**. The other kind is not understood yet.

A block is a polygon model if its size equals

    44 + 12*P + 32*V + 4*I + 12*E + 40*F

## Header (44 bytes)

| Offset | Meaning                                    |
|--------|--------------------------------------------|
| 0      | block ID of a material block, or 0         |
| 4      | unknown, observed 0 or 1                   |
| 8      | unknown, observed 0 or `0x808080`          |
| 12     | unknown (3 values, often 0, else floats)   |
| 24     | P: number of points                        |
| 28     | V: number of vertices                      |
| 32     | I: number of indices                       |
| 36     | E: number of extra points                  |
| 40     | F: number of faces                         |

## Sections

They follow the header in this order. Note that the faces come before the extra
points, unlike their counts in the header.

1. **Points:** P times three floats.
2. **Vertices:** V records of 32 bytes: point index, normal (three floats),
   texture coordinate (two floats), two unknown integers.
3. **Indices:** I integers, each the number of a vertex.
4. **Faces:** F records of 40 bytes: number of corners, first index, normal
   (three floats), plane distance d (float), material slot, 12 unknown bytes.
5. **Extra points:** E times three floats, purpose unknown.

The corners of a face are the vertices named by the indices starting at its first
index. The points of a face satisfy `normal * point + d = 0`.

Not every index belongs to a face.

The name "material slot" is an interpretation: in every model whose header names
a material, the value is smaller than the number of slots of that material, and
it is 0 in the models without one. It still has to be confirmed by drawing the
textures.

## Verification

On the 10 level files, all polygon models have point indices below P, indices
below V, faces with at least three corners inside the index list, and normals of
length 1. The plane equation was checked on a sample of 3000 models.

## Open questions

- The other kind of geometry block.
- Purpose of the unused indices and of the extra points.
- Meaning of the unknown values.
