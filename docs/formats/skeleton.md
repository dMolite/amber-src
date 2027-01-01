# Skeletons of animals and the player

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are placements, properties from the value table and blocks of the scene, see
[region.md](region.md), [valuetable.md](valuetable.md) and [scene.md](scene.md).

Animals and the player have a skeleton. It has no block of its own: it is made of
placements whose names start with `$J`, of properties of these placements and of the
model, and of records in the scene file. There is no data that describes a motion;
what the files hold is the skeleton, which points of the model each joint moves, and
the pose at the start of the level.

## Models with a skeleton

A placement has a skeleton when its property set has the property `NumJoints`:

| Placement                  | Class     | Model            | Properties                                          |
|----------------------------|-----------|------------------|-----------------------------------------------------|
| an animal, such as `RaptorA` | `CAnimal` | triangle model   | `NumJoints`, `NumDoubleJoints` (not always), `DetailShadow` (not always) |
| `Anne`                     | `Player`  | triangle model   | `NumJoints` 20, `NumDoubleJoints` 2                 |
| a shadow, such as `$RaptorASh` | none  | triangle model   | `NumJoints`                                         |

The models are triangle models, see [geometry.md](geometry.md). `DetailShadow` names
the shadow model of an animal. A missing `NumDoubleJoints` counts as 0.

### Textures of the instances

168 of the 172 animals with `Mesh` have a mapping, but their material has only empty
texture names. The model that `Mesh` names always has textures, and it stands in the
same level: a row of these models, one per species, lies beside each other, mostly
outside the terrain. In 167 of the 168 the triangles are those of the named model
(the same numbers of points in the same order), while the points and the scale
partly differ. The exception is `Para_A301-00` in `ij`, with 175 instead of 183
points. The other 4 animals (3 in `it`, 1 in `testscnnght`) have textures of their
own.

`Mesh` does not belong to the class: 5 crates of the class `CInstance` in `lab`
(`PcratePrecnHugeMov-00`, `-04` to `-07`) name `PcratePrecnHuge-00`, and have the
same textures as it.

Interpretation: an animal without textures is drawn with those of the model that
`Mesh` names. Amber Render takes the texture coordinates and the material from there
and keeps the points of the instance; where the triangles differ, it takes the whole
model.

## Joints

A joint is a placement named `$J` followed by the name of the model and a number of
two digits, counting from `00`: `$JRaptorA00` to `$JRaptorA26`, `$JAnne00` to
`$JAnne21`, and for shadows `$J$RaptorASh00` to `$J$RaptorASh20`. Each model of the
table above has one set; instances of the same animal, such as `RaptorA120-00`, have
a model with the same points but no set of their own.

An instance names its model in the property `Mesh`: `RaptorA120-00` has `Mesh`
`RaptorA`, and its joints are `$JRaptorA00` to `$JRaptorA26`. The property `Physics`
names the same model in every instance. A placement without `Mesh` is the model
itself, such as the placement `RaptorA`; a further placement such as `Brachi-01`
uses the object `Brachi` (see [region.md](region.md)), and the player uses its
placement of the class `Player`, `Anne`. So the name of the model is:

1. the text of `Mesh` in the properties of the object of the placement, if there is one,
2. otherwise the name of that object.

This gives a set of exactly as many joints as the scene block has records for all
207 animals and 10 players of the 10 files (172 of them through `Mesh`). The name
of the placement is not enough: `Para_A301-00` uses `Para`. Neither is the property
`Body`: `TRex_Alpha_A00-00` has `Body` `$Trex_Alpha_Body-00` but the joints
`$JTRex_Alpha_A00` and following.

The number of joints is always `NumJoints + NumDoubleJoints` (all 10 level files):

| Model                                     | `Type`   | `NumJoints` | `NumDoubleJoints` | Joints | Points | Shadow joints |
|-------------------------------------------|----------|-------------|-------------------|--------|--------|---------------|
| `RaptorA`, `RaptorB`, `RaptorC`, `RaptorCBoss` | Raptor | 21 | 6 | 27 | 211 | 21 |
| `TRexX`, `TRex_f_A`, `TRex_Alpha_A`        | Raptor   | 21          | 1                 | 22     | 248    | 21            |
| `Albertasaur`                             | Raptor   | 21          | 1                 | 22     | 188    | none          |
| `Para`                                    | Raptor   | 21          | none              | 21     | 183    | none          |
| `Brachi`, `BrachiB`                       | Trike    | 29          | none              | 29     | 175    | 29            |
| `Steg`                                    | Trike    | 30          | 2                 | 32     | 222    | none          |
| `Trike`                                   | Trike    | 31          | 4                 | 35     | 221    | none          |
| `Anne` (player)                           |          | 20          | 2                 | 22     | 302    | none          |

A shadow model has as many joints as `NumJoints` of its animal. In `testscnnght`,
which has the older scene version 16, `RaptorB` has 23 joints.

The joint placements are small boxes at the place of the joint, 0.006 m (Anne) to
0.03 m (raptor) wide. They lie where the model itself stands, in the pose in which
the model was built. Together they form the skeleton.

## Numbering by body type

The numbers of the joints follow a fixed scheme for each body type, and the property
`Type` of the animal tells which: `Raptor` for all animals on two legs (raptors,
T-Rex, `Para`, `Albertasaur`), `Trike` for all on four legs (`Trike`, `Steg`,
`Brachi`, `BrachiB`). `Anne` has a scheme of her own. The parts of the body are read
from the positions of the joints:

| Joints    | Two legs (`Raptor`)                      | Four legs (`Trike`)                | `Anne`                          |
|-----------|------------------------------------------|------------------------------------|---------------------------------|
| 00        | tail, from the pelvis backward (00 to 04) | as on two legs                    | pelvis                          |
| 01 to 04  |                                          |                                    | leg: hip, knee, heel, toes      |
| 05 to 08  | neck, rising to the head                 | as on two legs                     | the other leg                   |
| 09        | at the place of 08                       | at the place of 08                 | chest                           |
| 10, 11    | left and right in front of the chest     | as on two legs                     | 10 to 13 arm: shoulder, elbow, wrist, hand |
| 12 to 15  | leg: hip, knee, ankle, foot              | hind leg                           |                                 |
| 16 to 19  | the other leg                            | the other hind leg                 | 14 to 17 the other arm, 18 neck |
| 20        | pelvis, the root                         | 20 to 23 front leg                 | 19 at the place of 00           |
| 24 to 27  |                                          | the other front leg                |                                 |
| 28 to `NumJoints - 1` |                              | points on the middle line of the body; the last is the root | |

Each model has all joints of its scheme, also those it does not use: such joints have
no points (see [Points of a joint](#points-of-a-joint)) but a record in the scene.

| Model                               | Joints without points                          |
|-------------------------------------|------------------------------------------------|
| raptors, T-Rex, `Para`, `Albertasaur` | 10, 11                                       |
| `Brachi`, `BrachiB`                 | 9, 10, 11, 14, 18, 22, 26                      |
| `Steg`                              | 4, 9, 10, 11, 22, 26, 28                       |
| `Trike`                             | 6 to 11, 14, 18, 22, 26, 28, 29, 33, 34        |
| `Anne`                              | all but 00, 10 to 13 and 20                    |

So 10 and 11 have points in no animal. Interpretation: they are the places of the
arms in the common scheme. The small arms of the raptors belong to the joint of the
chest, 06, and do not move on their own, while the arm of `Anne` (10 to 13) is the
only part of her that moves; the rest of her model hangs on the pelvis 00.
`Trike` moves its head with the joint 05 alone; its joints 06 to 09 stay empty.

### Double joints

The last `NumDoubleJoints` joints are taken to be the double joints, as the root is
the joint `NumJoints - 1`. Each lies where two other joints meet: either at the
middle between them or at the joint they share. Its points, where it has any, share
triangles of the model with the points of these two joints (and of other double
joints), and with almost no others:

| Model                 | Double joint | Place                                                  | Joints of the neighboring points |
|-----------------------|--------------|--------------------------------------------------------|----------------------------------|
| raptors               | 21           | middle of pelvis 20 and hip 12 (0.009 m off)           | 12, 20                           |
|                       | 22           | middle of pelvis 20 and hip 16 (0.021 m off)           | 16, 20                           |
|                       | 23           | middle of neck 07 and 08 (0.014 m off)                 | 08, 07                           |
|                       | 24           | at the knee 17 (0.013 m off)                           | 16, 17                           |
|                       | 25           | near 05 (0.044 m off), at the base of the neck         | 06, 05, 20, double joints 21, 22 |
|                       | 26           | between 06 and 07                                      | 06, 07                           |
| T-Rex, `Albertasaur`  | 21           | middle of 07 and 08 (0.07 to 0.10 m off on 0.85 to 0.99 m) | 07, 08                       |
| `Steg`                | 30, 31       | middle of hip 16 or 12 and the middle line 28          | the hip and 29                   |
| `Trike`               | 31, 32       | middle of hip 12 or 16 and the middle line 29          | the hip and 30                   |
|                       | 33, 34       | middle of front hip 24 or 20 and the middle line 28    | no points                        |
| `Anne`                | 20           | at the wrist 12                                        | 12, 11                           |
|                       | 21           | at the elbow 11                                        | no points                        |

The figures are those of the models in `ij` and `jr`; `RaptorA` and `RaptorB` give the
same, and `RaptorC` and `RaptorCBoss` have the same numbers of points per joint. Only the
left knee of the raptors (17) has a double joint, the right knee (13) has none.

In the records of the scene (see below) a double joint has the rotation of one of
its two joints: for `RaptorA` 21 and 22 that of 20, 23 and 26 that of 07, 24 that
of 17, 25 that of 05.

Interpretation: the points of a double joint form the seam between two rigid parts
and move with a transform between those of the two joints, so that the seam does not
open when the joint bends. This replaces weights, which the model does not have. The
records do not show it, as they hold a rest pose; a strongly bent pose, for example
from a saved game, would.

## Points of a joint

The property set of a joint placement is a list of integers `A00`, `A01`, ... (up to
`A162` for `$JAnne00`). Each integer is the number of a point of the model. Example:
`$JRaptorA00` has `A00` 184, `A01` 185, `A02` 186. The numbers are not always in
ascending order.

Every point of the model is in the list of **exactly one** joint. This holds for every
model of the table above and for every shadow model in all 10 level files: no point
is missing, none is listed twice, and no number lies outside the points of the
model. A joint may have no points, see the table above; 163 of the 302 points of
`Anne` belong to 00.

Interpretation: the joint moves its points rigidly; there are no weights. A point is
often not nearest to its own joint (for `RaptorA` in 132 of 211 points it is), which
fits a point that belongs to the bone starting at its joint, such as a point of the
thigh that belongs to the hip and lies nearer to the knee.

## Pose in the scene

The scene block of an animal and the `Player` block hold N records of a rotation
matrix and a position, see [scene.md](scene.md). N is always the number of joints of
the model; record i belongs to joint i. This holds for all 207 animals and the 9
players of version 22 and for the animals of `testscnnght`.

For the player, the records are local to the transform of the block:

    joint position = position + R(rotation) * (scale * record position)

This gives every joint placement of `Anne` within 0.004 m in all 9 files of version
22 (`testscnnght` places the player elsewhere).

For an animal, the record of joint `NumJoints - 1` has the position 0: it is the
root, the pelvis. The other positions are the offsets of the joints from the root,
with the axes of the model (X to the side, Y forward, Z up), but smaller by a factor
which depends on the species and is near the scale of the transform:

| Model        | Factor  | Scale of the transform | Largest remaining difference |
|--------------|---------|------------------------|------------------------------|
| `RaptorA`    | 3.0117  | 2.478                  | 0.156 m                      |
| `RaptorB`    | 3.7171  | 3.056                  | 0.190 m                      |
| `RaptorC`    | 3.0426  | 2.478                  | 0.156 m                      |
| `RaptorCBoss`| 5.4349  | 4.460                  | 0.277 m                      |
| `TRexX`      | 6.5327  | 6.242 to 6.271         | 0.092 m                      |
| `Albertasaur`| 7.6587  | 6.443 to 6.468         | 0.250 m                      |
| `Para`       | 5.8857  | 4.596 to 5.660         | 0                            |
| `Brachi`     | 9.9538  | 10.024                 | 0                            |
| `BrachiB`    | 14.9307 | 11.406 to 15.011       | 0                            |
| `Steg`       | 5.8675  | 4.865                  | 0.039 m                      |
| `Trike`      | 5.4271  | 4.783                  | 0.038 m                      |

All animals of a species give the same factor and the same difference.
Interpretation: the records of an animal hold a rest pose which is nearly the pose of
the joint placements.

## Open questions

- Whether the original game draws the points of an instance or those of the model
  that `Mesh` names, and which textures it takes where the instance has its own.
- Where the factor of the animals comes from, and why the player has none.
- Whether the points of a double joint really move between its two joints, and how
  the transform between them is formed.
- Which joint hangs on which. Only the numbering and the positions suggest it.
