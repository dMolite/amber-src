# Geometry blocks (`.grf`, block type `0x0008`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit, all floating point values are 32 bit IEEE, little-endian.

There are two kinds of geometry blocks, the **polygon model** and the **triangle
model**. A block is told apart by its size: it matches the formula of exactly one
kind.

## Polygon model

The size equals

    44 + 12*P + 32*V + 4*I + 12*E + 40*F

### Header (44 bytes)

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

### Sections

They follow the header in this order. Note that the faces come before the extra
points, unlike their counts in the header.

1. **Points:** P times three floats.
2. **Vertices:** V records of 32 bytes: point index, normal (three floats),
   texture coordinate (two floats), two unknown integers.
3. **Indices:** I integers, each the number of a vertex.
4. **Faces:** F records of 40 bytes: number of corners, first index, normal
   (three floats), plane distance d (float), material slot, 12 unknown bytes.
5. **Extra points:** E times three floats.

The corners of a face are the vertices named by the indices starting at its first
index. The points of a face satisfy `normal * point + d = 0`.

Not every index belongs to a face.

The name "material slot" is an interpretation: in every model whose header names
a material, the value is smaller than the number of slots of that material, and
it is 0 in the models without one. It still has to be confirmed by drawing the
textures.

## Triangle model

The size equals

    40 + 12*P + 4*I + 12*F + 12*I + 12*E

### Header (40 bytes)

| Offset | Meaning                                              |
|--------|------------------------------------------------------|
| 0      | unknown (3 values, often 0; not a block ID)          |
| 12     | P: number of points                                  |
| 16     | F: number of triangles                               |
| 20     | I: number of indices, always `3 * F`                 |
| 24     | E: number of extra points                            |
| 28     | unknown (3 values, always 128)                       |

### Sections

1. **Points:** P times three floats.
2. **Indices:** I integers, each the number of a point, three per triangle.
3. **Face normals:** F times three floats.
4. **Corner normals:** I times three floats. Some have length 0.
5. **Extra points:** E times three floats.

The stored face normal points to the side from which the three corners run
counter-clockwise (computed as `(p1 - p0) x (p2 - p0)`).

Texture coordinates and material of a triangle model are in its mapping block,
see [mapping.md](mapping.md).

## Extra points

When a triangle model has 8 extra points, they are almost always (8389 of 8393
cases) the corners of the box around its points. The extra points of polygon
models fit this box in the models checked so far (one level file).

## Verification

On the 10 level files there are 8540 polygon models and 9048 triangle models, no
block is left over. All indices are in range and all normals have length 1 (or 0
for some normals of triangle models). The plane equation of polygon models was
checked on a sample of 3000 models, the winding of triangle models on all
non-degenerate triangles.

## Open questions

- Purpose of the unused indices of polygon models.
- Meaning of the unknown values.
