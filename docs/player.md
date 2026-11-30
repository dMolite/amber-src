# Player movement and camera

**Status: not yet like the original game.** The movement of the player and the
camera are a first working version. How they behave in the original game has to
be confirmed by tests against it. Until then no value here should be taken as a
property of the game.

Derived by Isla Sorna Preservation from observing an own copy of the game.\
No third-party documentation of the game was used.\
Lengths are in world units, times in seconds.

The code is in `src/game/` and in `src/viewer/world_viewer.cpp`.

## What the current version does

The world viewer switches between flying and walking with the key V.

- The player walks, runs (Shift), jumps (Space) and falls on the surface of the
  terrain.
- Speed changes at once, there is no acceleration. In the air the player keeps
  the horizontal speed.
- Ground steeper than the limit cannot be climbed, the player slides along it.
- The player does not leave the area of the terrain.
- The player is a point without width. Objects do not collide, and there is no
  water: in the sea the player walks on the ground below it.

## Values

| Value                      | Now             | Origin                          |
|----------------------------|-----------------|---------------------------------|
| walking speed              | 3.0             | estimate                        |
| running speed              | 6.0             | estimate                        |
| upward speed of a jump     | 4.0             | estimate, about 0.8 high        |
| gravity                    | 9.81            | estimate                        |
| steepest ground            | 1.0 (45 deg)    | estimate                        |
| drop followed without fall | 0.3 per step    | estimate                        |
| eye height above ground    | 1.45            | see [Camera](#camera)           |
| camera offset              | none            | unknown                         |
| vertical field of view     | 1.0 rad         | estimate                        |
| largest pitch up and down  | 1.5 rad         | estimate                        |
| mouse sensitivity          | 0.003 rad/pixel | estimate                        |

## Movement

### Observed in the original

The game has walking and slow walking, but no running. The running of the
current version therefore does not belong to it.

### Assumption, not tested

The input only gives an intensity, 1.0 for walking and 0.5 for slow walking:

    speed = intensity * highest speed

The highest speed has to be measured. How the game gets from the input to the
movement, possibly through its physics, is not known.

## Camera

The original game shows a position of the player. In a saved game the centre of
a foot lies 1.195 below that position, and the number 0.25 stored with the foot
is taken as its radius. So the shown position is about 1.445 above the ground,
see [terrain.md](formats/terrain.md).

The current version puts the camera there:

    camera height = ground + 1.445 (rounded to 1.45) + offset

What is not confirmed:

- that 0.25 is the radius of the foot,
- that the camera is at the shown position. The offset in height is unknown and
  taken as 0.
- that the camera is straight above the point on which the player stands,
- whether the camera moves when the player looks up or down.

## Tests against the original

None of these has been done yet.

### Speed

1. Record the screen with the position shown.
2. Stand still, then walk straight on level ground without stopping, and stand
   still again.
3. Read the positions and the times. Repeat with slow walking.
4. Repeat with a short and a long way.

If the way grows in proportion to the time, the speed is constant. A way which
is shorter by about the same amount each time points to acceleration. If slow
walking covers half of the way in the same time, the assumption of 0.5 holds.

Stretches of level ground without objects in the level `be`, found by
calculation from the level files and **not yet tried in the game**:

| Stretch | From (x, y)  | To (x, y)    | Height shown at the start | Height range |
|---------|--------------|--------------|---------------------------|--------------|
| A       | -1695, -1051 | -1695, -1011 | about 33.8                | 0.44         |
| B       | -1927, -929  | -1907, -929  | about 28.7                | 0.25         |

Any other level place serves as well, only positions and times are needed.

### Camera and field of view

Stand at one place and take screenshots with the position shown, looking:

1. level at a near object with sharp corners whose place is known,
2. at the same object from further away,
3. far down from the same place.

Several known points in the pictures are needed to find height, forward offset
and field of view together, because they can make up for each other.

### Further open points

- Whether and how high the player jumps, and how fast the player falls.
- Which slopes the player gets up, and whether the player slides down.
- How wide and high the body is, and what it collides with.
- What happens in water and where the player is stopped.
