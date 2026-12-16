# Geometry blocks (`.grf`, block type `0x0008`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned 32 bit, all floating point values are 32 bit IEEE, little-endian.

There are two kinds of geometry blocks, the **polygon model** and the **triangle
model**. A block is told apart by its size: it matches the formula of exactly one
kind. Every object has exactly one geometry block.

## Size of a model

The points of both kinds are normalized: in every model the largest absolute value
of all point coordinates is 1 (within 0.001). Most models are centered on the
origin: the center of the box around the points is at the origin in 8400 of 8540
polygon models and 8902 of 9048 triangle models (within 1 % of the model size).

The size in the world comes from the scale of the placement, see
[region.md](region.md).

## Relation to the mapping

The kind of the model decides which form of the mapping block belongs to it, see
[mapping.md](mapping.md). An object may also have no mapping, with either kind.

| Kind           | Short mapping | Long mapping | No mapping |
|----------------|---------------|--------------|------------|
| Polygon model  | 7792          | 0            | 748        |
| Triangle model | 0             | 5479         | 3569       |

## Polygon model

The size equals

    44 + 12*P + 32*V + 4*I + 12*E + 40*F

### Header (44 bytes)

| Offset | Meaning                                    |
|--------|--------------------------------------------|
| 0      | block ID of a material block, or 0         |
| 4      | 1 without a material, else 0               |
| 8      | `0x808080` without a material, else 0      |
| 12     | unknown (3 values, often 0, else floats)   |
| 24     | P: number of points                        |
| 28     | V: number of vertices                      |
| 32     | I: number of indices                       |
| 36     | E: number of extra points                  |
| 40     | F: number of faces                         |

The header names no material exactly when the object has no mapping. The value at
offset 8 is probably a grey used in place of a material.

### Sections

They follow the header in this order. Note that the faces come before the extra
points, unlike their counts in the header.

1. **Points:** P times three floats.
2. **Vertices:** V records of 32 bytes: point index, normal (three floats),
   texture coordinate (two floats), two integers which are always 1 and 0.
3. **Indices:** I integers, each the number of a vertex.
4. **Faces:** F records of 40 bytes: number of corners, first index, normal
   (three floats), plane distance d (float), material slot, three integers (see
   below).
5. **Extra points:** E times three floats.

The corners of a face are the vertices named by the indices starting at its first
index. The points of a face satisfy `normal * point + d = 0`.

The three integers at the end of a face are:

- 0 or 4, each in about half of the faces, see below,
- always 0,
- unknown; the same for all faces of a model with the same material slot.

The value 4 never occurs on a flat face. Of the 99953 faces whose corner normals
all lie within 0.3 degrees of the face normal, every one has 0; all 131988 faces
with 4 have a corner normal which leans further. 31652 faces with 0 have such a
normal too. Interpretation: 4 marks faces which are shaded smoothly.

### Triangle list

The indices begin with a list of triangles, three indices each, which covers the
same surface as the faces. The outlines of larger faces follow behind it.

In the simple case, with `T` as the sum of `corners - 2` over all faces:

    I = 3*T + sum of the corners of all faces with more than 3 corners

- The first `3*T` indices are `T` triangles. Every face finds its `corners - 2`
  triangles among them, using only its own corners, and no triangle is left over.
- A face with 3 corners points into the list, a larger face to its outline behind
  the list.

6406 of 8540 models have exactly this layout. The other models have more indices.

For all models, some number of leading triangles has the same area as all faces
together (within 0.2 %). In 8480 models each of these triangles lies in the plane
of a face (within 0.004).

An interpretation, not confirmed: the tool which wrote the files joined
triangles to larger faces and left old triangles and intermediate outlines in the
list.

In every model whose header names a material, the material slot is smaller than
the number of slots of that material, and it is 0 in the models without one. Its
meaning was confirmed by drawing textured models.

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

The three values 128 occur with and without a mapping. They may be the same grey
as in the polygon model; as they never differ, this cannot be confirmed.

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

The models of animals, of the player and of their shadows are triangle models. Each
of their points belongs to one joint of a skeleton; which one is not stored here but
in the properties of the joint placements, see [skeleton.md](skeleton.md).

## Extra points

The extra points are the corners of a **body which encloses the model**. All
11725 different models have them, 3 or more, most often 8. This was tested by
comparing, in 306 directions, how far the points of the model and the extra points
reach:

| Kind     | Different models | Model enclosed within 0.001 | within 0.01 | within 0.05 |
|----------|------------------|-----------------------------|-------------|-------------|
| polygon  | 8293             | 8259                        | 8288        | 8293        |
| triangle | 3432             | 3388                        | 3409        | 3432        |

As a control, the same extra points with their axes exchanged enclose only 206 and
214 models within 0.01. The body is mostly tight: the median gap over the
directions is below 0.05 for 6653 polygon and 3369 triangle models.

Often it is the box around the points: when a triangle model has 8 extra points,
they are almost always (8389 of 8393 cases) its corners, and so are those of 3589
of 4040 polygon models with 8 extra points (within 0.001). Others are boxes with
slanted sides or bodies with more corners.

Interpretation: a simple convex hull, for tests such as visibility or collision.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SPoint                       // also used for the extra points
{
    float flX;
    float flY;
    float flZ;
};
static_assert(sizeof(SPoint) == 12);
```

### Polygon model

```cpp
struct SPolygonHeader
{
    std::uint32_t uMaterialId;      // 0 without a material
    std::uint32_t uWithoutMaterial; // 1 without a material
    std::uint32_t uColor;          // 0x808080 without a material
    float         flUnknown[3];
    std::uint32_t uPointCount;      // P
    std::uint32_t uVertexCount;     // V
    std::uint32_t uIndexCount;      // I
    std::uint32_t uExtraPointCount; // E
    std::uint32_t uFaceCount;       // F
};
static_assert(sizeof(SPolygonHeader) == 44);

struct SVertex
{
    std::uint32_t uPoint;
    float         flNormal[3];
    float         flTextureCoordinate[2];
    std::uint32_t uAlwaysOne;
    std::uint32_t uAlwaysZero;
};
static_assert(sizeof(SVertex) == 32);

struct SFace
{
    std::uint32_t uCornerCount;
    std::uint32_t uFirstIndex;
    float         flNormal[3];
    float         flDistance;       // d
    std::uint32_t uMaterialSlot;
    std::uint32_t uUnknownFlag;     // 0 or 4
    std::uint32_t uAlwaysZero;
    std::uint32_t uUnknown;
};
static_assert(sizeof(SFace) == 40);

// The block, in this order:
//   SPolygonHeader header;
//   SPoint         points[P];
//   SVertex        vertices[V];
//   std::uint32_t  indices[I];
//   SFace          faces[F];
//   SPoint         extraPoints[E];
```

### Triangle model

```cpp
struct STriangleHeader
{
    float         flUnknown[3];
    std::uint32_t uPointCount;      // P
    std::uint32_t uTriangleCount;   // F
    std::uint32_t uIndexCount;      // I = 3 * F
    std::uint32_t uExtraPointCount; // E
    std::uint32_t uUnknownGrey[3];  // 128
};
static_assert(sizeof(STriangleHeader) == 40);

// The block, in this order:
//   STriangleHeader header;
//   SPoint          points[P];
//   std::uint32_t   indices[I];
//   SPoint          faceNormals[F];
//   SPoint          cornerNormals[I];
//   SPoint          extraPoints[E];
```

## Verification

On the 10 level files there are 8540 polygon models and 9048 triangle models, no
block is left over. All indices are in range and all normals have length 1 (or 0
for some normals of triangle models). The plane equation of polygon models was
checked on a sample of 3000 models, the winding of triangle models on all
non-degenerate triangles.

## Open questions

- Content of the additional indices of the polygon models which do not have the
  simple layout.
- Meaning of the three values at offset 12 (polygon model) and offset 0 (triangle
  model). Models with the same points mostly share them, with or without a
  mapping.
- Meaning of the other unknown values.
