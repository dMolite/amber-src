# Triggers and actions

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.

Triggers are placements whose property set describes something that happens in the level. The property sets are in the value table, see [valuetable.md](valuetable.md). The fog, light and cloud actions (5, 6, 7, 13) are also described in [atmosphere.md](atmosphere.md).


The classes `CLocationTrigger`, `CCollisionTrigger`, `CBooleanTrigger`,
`CStartTrigger`, `CObjectTrigger`, `CCreatureTrigger`, `CSequenceTrigger`,
`CTimerTrigger` and `CVariableTrigger` are triggers; the 10 files have 975 of
them. Each has an object with a geometry; the volume of a location trigger is a sphere or a box, see [below](#volume-of-a-location-trigger). A trigger has a number `ActionType` and the
parameters of this action in the same property set. A trigger with more than one
action instead has groups named `Action00`, `Action01` and so on, each with an
`ActionType` and its parameters. The same numbers occur in both forms.

## Actions

The meanings below are read from the names of the parameters and their values in
the 10 files. Only 0, 1, 23, 24 and 31 were tested in the game, see below.

| Number | Parameters                                          | Meaning                              |
|--------|-----------------------------------------------------|--------------------------------------|
| 0      | `Sample`, `Volume`, `Attenuation`                   | play a sound                         |
| 1      | `Sample` or `A00`..`A15`, `ProcessStyle`, `SequenceDelayMin`/`Max`, `MasterVolumeMin`/`Max` | play a looping or random sequence of ambient sounds |
| 2      | `Sample`, `SpatialType`, `Attenuation`              | play music                           |
| 5      | `R`, `G`, `B`, `FogPower`, `FogHalf`                | set the fog color and density       |
| 6      | `AmbientLight`, `FarClipPlane`                      | set the ambient light                |
| 7      | `TrrNoTextureDist`, `TrrNoDynTextureDist`, `TrrPixelTol`, `TrrPixelTolFar` | set terrain detail distances |
| 9      | `Target`, `StayNear*`, `StayAway*`                  | control where a creature stays       |
| 10     | `Target`, `Push`, `Emitter`, `Impulse`, `Frozen`    | push or release an object            |
| 11     | `Target` (`Player`), `Substitute`, `TriggerActivate` | exchange the model of the player's hand |
| 13     | `Height`, `Scale`, `Subdivision`, `WindSpeedX`/`Y`, `FogNear`, `FogFar` | set up the clouds |
| 16     | `LevelName` (a `.scn` file)                         | change to another level              |
| 17     | `ObjectName`, `Damage` or `HitPoints`               | damage an object or the player       |
| 18     | `ObjectName`, `TeleportDestObjectName`, `SetPosition`, `SetOrientation`, `HeightRelative` | move an object to another one |
| 20     | `MasterObject`, `Enable`, `ZFree`, `Friction`, `Drive` | switch the guidance of an object by a master object |
| 21     | `Target`, `Frame`, `Interval`                       | set or run the animation frame of an object |
| 22     | `ObjectName`, `Visible`                             | show or hide an object               |
| 23     | `Sample`, `Emitter`, `Attach`, `RepeatPeriod`       | play a sound at an object            |
| 24     | none                                                | wake the creatures in the volume     |
| 25     | `Delay`                                             | wait, only in action groups          |
| 27     | `TriggerName`, `Value`                              | set another trigger or variable      |
| 28     | `HintID`                                            | show a hint (F1)                     |
| 29     | `AudioEnvironment`, `ReverbVolume`, `ReverbDecay`, `ReverbDamping` | set the reverb of the room |
| 31     | none                                                | end the game, see below              |
| 34     | `OverlayText`, `ProcessStyle`                       | show a text on the screen            |

The numbers 3, 4, 8, 12, 14, 15, 19, 26, 30, 32 and 33 do not occur.

## Other trigger properties

| Property                                         | Meaning                                  |
|--------------------------------------------------|------------------------------------------|
| `FireCount`                                      | how often it fires, -1 for always        |
| `MaxVolDistance`                                 | for ambient sounds, see below            |
| `PlayerEnterTrigger`, `PlayerInTrigger`, `PlayerLeaveTrigger`; the same for `Creature` and `Object` | what fires a location trigger; `CreatureLeaveTrigger` is in no file, but the game knows it |
| `TriggerActivate`                                | the object that fires it, for the conditions with `Object` |
| `PickUpObject`, `PutDownObject`, `UseObject`     | what fires an object trigger             |
| `CreatureDie`                                    | fires a creature trigger                 |
| `BoundVol`                                       | 1 for a box instead of a sphere, see below |
| `PointTrigger`                                   | always false; then the size of the object counts, not only a point, see below |
| `Element1`, `Element2`                           | objects of a collision trigger           |
| `SoundMaterial1`, `SoundMaterial2`               | true if `Element1` or `Element2` names a sound material instead of an object |
| `MinHighTime`, `MaxHighTime`, `MinLowTime`, `MaxLowTime` | times of a timer trigger         |
| `FireExpression`                                 | expression of trigger names with `\|` of a boolean trigger |
| `SequenceListenNames`, `SequenceOrderNames`      | names of the triggers of a sequence trigger |
| `RepeatPeriod`, `FireDelay`                      | times in seconds                         |

## Volume of a location trigger

Tested in the original game with location triggers for speech and ambient sounds
in `testscene` and `testscnnght`:

- Without `BoundVol`, the volume is a sphere around the position of the
  placement. Its radius is the scale of the placement, which is also the distance
  of the farthest corner of the model. The shape of the model does not count.
- Without `PointTrigger`, a single point of the player is tested. With `PointTrigger`
  set to false, the size of the player counts, see below.
- `PlayerLeaveTrigger` fires when the player leaves the volume, not before.
- `CreatureEnterTrigger` and `CreatureLeaveTrigger` fire when a raptor enters and
  leaves a sphere.
- `PlayerEnterTrigger` also fires when the player starts inside the volume.
- With a `FireCount` of 1 the trigger stays silent when the player enters again.

A trigger with a radius of 47.36 could still be heard, very quietly, at a
distance of 47.43, and no longer at 47.64. The position is displayed with one
decimal place. This is an ambient sound, whose volume follows the distance of the
displayed position, see below.

The point and the size were measured with changed copies of `Trig_VA031-00` in
`testscene`, a sphere with a radius of 7.84. The player was put at six places near
its edge:

| Point to the edge | Eyes to the edge | Without `PointTrigger` | `PointTrigger` = false |
|-------------------|------------------|------------------------|------------------------|
| 1.27 outside      | 1.55 outside     | silent                 | silent                 |
| 0.81 outside      | 1.10 outside     | silent                 | fires                  |
| 0.45 outside      | 0.75 outside     | silent                 | fires                  |
| 0.27 outside      | 0.58 outside     | silent                 | fires                  |
| 0.09 outside      | 0.40 outside     | silent                 | fires                  |
| 0.09 inside       | 0.23 outside     | fires                  | fires                  |

- The point lies between 0.66 and 1.02 above the ground. The table takes 0.845, the
  position of the player in the [scene file](scene.md), which is 0.6 below the eyes.
- With `PointTrigger` set to false the player reaches between 0.81 and 1.27 from this
  point. Interpretation: it counts as a sphere with the scale of its placement as the
  radius, which is 1.035 in all 10 files. Only one direction was measured, so another
  shape is possible.

Interpretation: the same holds for other objects. Of the 166 location triggers with
`PointTrigger`, 130 react to a hand or a foot of the player, and most of them are small.

These triggers have no `BoundVol`. Of the 741 location triggers, 316 have
`BoundVol` with the value 1, and their models differ from the others:

| `BoundVol` | Triggers | Model                                                       |
|------------|----------|-------------------------------------------------------------|
| missing    | 423      | round, with a radius of 1 before the scale                  |
| 1          | 316      | box with 8 corners in 311 cases, often long and flat, and 6 corners in 5 |
| `BoundBol` | 2        | box with 8 corners; a typing error for `BoundVol`, both in `it` |

So with `BoundVol` the volume is the box itself. Tested in the original game with
the music trigger `Trig_Music_GeoCourt` in `as`, a box of 200 x 2 x 20: the player
starts at a distance of 66 from its position, which is within a sphere of the
model, but the music only starts near the box. `TrigKillAnne-00` in `sum` agrees:
it does 101 points of damage to the player, who starts at a distance of 88,
within the sphere of 223, but above the box, which is 10 high. The exact edge of
a box was not measured. Whether the game treats the two triggers with the typing
error as boxes was not tested.

Ambient sounds (action 1) get quieter towards the edge of the sphere and are
silent outside, also while a sound is playing. `MaxVolDistance` is the part m of
the radius within which the sound has its full volume. Beyond it, the volume falls
evenly in decibels, by 40 dB up to the edge:

    volume in dB = -40 * (s - m) / (1 - m)

where s is the distance from the center as a part of the radius. Measured in a
recording with a radius of 7.84 and an m of 0.5 while walking out of the sphere. A
looped sound without `MaxVolDistance` has its full volume up to the edge and stops
there at once. So does a sound that plays once: in a recording with
`Trig_Amb_Monorail03` in `be` it kept its volume and was gone within 0.03 s at the
edge, after 1.8 of its 4.4 s. It did not go on when the player came back at once.

An ambient action with `A00`, `A01` and so on plays them as a sequence. Measured in
recordings at the start of `jr` (27 sounds) and `be` (24 sounds):

- With a `ProcessStyle` of 5 they play in the order of their numbers and then start
  over. Only the five triggers named `Trig_Amb_Straight` in `be` and `jr` have it.
- With 6 the next one is chosen by chance and can be the same again.
- The first sound comes at once. The pause between `SequenceDelayMin` and
  `SequenceDelayMax` begins at the end of a sound.

Speech waits for speech: the lines of a trigger follow each other with 0.12 to
0.21 s between them, whether it has a `ProcessStyle` or not. The line of another
trigger that fires meanwhile comes after them. A wait (action 25) of 1 s after a
line of 7 s did not add to the pause, so it does not count from the end of the line.

Music does not wait. When a trigger with music fires while other music plays, it
stays silent, and its `FireCount` is used up: in `lab`, the music of
`Trig_Music_GeoCntrl` did not come later either.

The volumes are in decibels: speech with a `Volume` of -20 was 20.0 dB quieter than
without it, an ambient sound with a `MasterVolumeMin` and `MasterVolumeMax` of -20
was 19.9 dB quieter. When the two differ, the game chooses a value between them for
each sound: the sequences above used 7.7 dB of a range of 8 and 12.8 dB of 13.

The game looks for the sound of an action in one archive only: for ambient sounds
in `ambient.tpa`, for speech in `Stream.tpa` and for sounds at an object in
`Effects.tpa`. A sound that is only in another archive stays silent.

Neither ambient sounds nor the speech of Anne and Hammond (action 0, several
triggers in `be`) nor music have a direction: they do not change when the player
turns.

A sound at an object (action 23) does. It was tested with `TrigVTourGuide-00` in
`be`, which has an `Attenuation` of 2 and the button it belongs to as its
`Emitter`: the sound moves between left and right when the player turns, clearly
from some distance and hardly when standing close to the button. Without an
`Emitter` the sound comes from the place of the trigger.

`Attenuation` says how far such a sound is heard. Measured in recordings of the
original game with changed triggers in `testscene`:

    volume = min(1, 3 / (Attenuation * d))

where d is the distance in meters. So the sound has its full volume up to a distance
of 3 / `Attenuation` and gets 6 dB quieter with each doubling of the distance beyond.
With 0 it has its full volume everywhere. The 3 is measured: 3.02 fits the recordings
best, so the number in the game may differ slightly.

| `Attenuation` | d         | Measured              | Formula  |
|---------------|-----------|-----------------------|----------|
| 0             | 46.0      | 0 dB                  | 0 dB     |
| 1             | 54.9      | -25.1 dB              | -25.2 dB |
| 2             | 41.8      | -28.9 dB              | -28.9 dB |
| 2             | 0.2 to 44 | 0.2 dB off on average |          |

These values were measured with the sound `SPEC-TOUR GUIDE`. A second sound,
`water splash ij`, agrees at 41.8 with an `Attenuation` of 1. Without the property,
as in 48 of the 56 actions 23 in the 10 files, it is 1.

When the player turns, the volume moves between the sides. The power of both
together stays the same to 0.09 dB, and the share of the right one grows evenly with
the angle:

    share of the right side = 1/2 + angle / 180

where the angle in degrees goes from -90 for a sound on the left to 90 for one on the
right. It is 0 for a sound in front and for one behind, which sound the same.
Measured in a recording with `SPEC-TOUR GUIDE` at a distance of 46 while the player
turned almost once around, 2.2 degrees off on average; the game shows the direction of
view only to a tenth. Two other places where the player stood still agree: 67 degrees
measured and expected, and 8 instead of 7. How the game treats sounds far above or below
the player was not measured.

On one side alone, a sound with its full volume is 4.9 dB quieter than speech without a
`Volume`.
`MasterVolumeMin` and `MasterVolumeMax` of -20, which only ambient sounds have in
the files, did not change a sound at an object.

Two triggers can play the same sound at the same time; the second does not replace
the first.

## Texts

Action 34 shows `OverlayText` at the top of the picture, white and in the middle, without
fading. Only 13 triggers have it, all in `be`. Measured in recordings:

- Each text stays for 3.0 s; a long one takes two lines.
- The actions of a trigger wait for its text: three texts without a wait follow each other
  without a gap, and a wait (action 25) begins at the end of the text before it.
- Only one text is shown at a time. One of another trigger that fires meanwhile waits until
  the first had its 3 s. The other trigger goes on as if its text were shown at once: a text
  that came 3 s of text and 3 s of wait later was shown 6 s after the trigger fired. This was
  measured once.

`TrigTutorMove-00` is a timer trigger (`CTimerTrigger`) with four texts. Its `ProcessStyle`
of 1 means that its actions take turns, one each time it fires. The texts came 7.5 to 7.7 s
apart, which is the sum of a time between `MinHighTime` and `MaxHighTime` and one between
`MinLowTime` and `MaxLowTime`, all 3.5 to 4 s. The first came 3.7 s after the level appeared,
so after one of the two. That it is the low time is an interpretation: the scene file stores
a time between its limits, see [scene.md](scene.md).

## Hints

Action 28 sets the hint that F1 shows; `HintID` is its number. The texts are not in the
level files but in the program, `trespass.exe`, in an ordinary string table of its
resources. The text of a hint has the number 18000 + `HintID`; that holds for all 27
numbers of the level files, and there are no other texts from 18100 on. Where the ranges of
`TrigHint101-00` and `TrigHint102-00` in `be` overlap, F1 showed the text of 101. It comes
later in the file, so if both fire at once the last one counts.

Seen in recordings, in parts of the height of the picture: everything stands still and the
sound stops, the picture has half its brightness, and the text stands in the middle, white
with a green edge, in lines of 1/30 from 0.31 on. The button `OK` to the right below it
ends the hint with the click of the menus, the sound `dino - trex foot` (`15E936B2`) in
`Menu.tpa`, found by listening; shown again, it is the same. The layout is in the dialog `hint.ddf`,
see [ddf.md](ddf.md).

29 actions set a hint. Those that wait for a collision or only for other triggers do not
fire yet.

## Reverb

Action 29 sets the reverb of the room. The game leaves the reverb to the sound card
(EAX 1), which Windows no longer allows since Vista, so none is heard there today. For
the tests, [DSOAL](https://github.com/kcat/dsoal) stood in for the sound card and
logged what the game sets:

| Property           | Property of EAX 1 | Values in the files       |
|--------------------|-------------------|---------------------------|
| `AudioEnvironment` | 1, environment    | a room of EAX by its number, for example 10 for a hangar |
| `ReverbVolume`     | 2, volume         | 0.15 to 1                 |
| `ReverbDecay`      | 3, decay time     | 0.4 to 10.05 seconds      |
| `ReverbDamping`    | 4, damping        | 0 to 0.79                 |

The values that a trigger has go to the sound card unchanged and all at once, without a transition.
Before the first such trigger they are 0, 0 and 0.1 without a damping, which is no
reverb. `Trig_EAX_Lab`, `Trig_EAX_WareHouse002_Enter` and `Trig_EAX_WareHouse002_Leave`
in `lab` were tested.

Only sounds in space have reverb: weapons, footsteps, creatures and sounds at an
object (action 23). Ambient sounds, speech and music have none, and neither have the
remarks of Anne about her ammunition. The game never sets how much a single sound
gets, so the default of EAX 1 counts, which depends on the distance.

A damping below 0.1, as outdoors in `lab` (0) and in its warehouses (0.03), matters: with
0.1 instead, notes from 1000 to 3000 Hz ring on for seconds in the warehouse and sound
metallic. In DSOAL they are gone after about 2 seconds.

The names of all 120 such triggers contain `EAX`. In `as2` the volume of the only one
is called `Reverb` instead of `ReverbVolume`. The game does not know that name: it sets
the environment 17, the decay 2 and the damping 0.2, but no volume (tested with DSOAL).
On a sound card with EAX, choosing an environment also set the other values to its
defaults, [as a review of that time says](https://assets.hardwarezone.com/2009/reviews/sound/roundup/sound2.htm).
So the volume was that of the mountains, about 0.19, and not the 0.45 in the file. DSOAL
keeps the volume that was set before instead.

## Names of placements

These properties name other placements by their name, without regard to case:

| Property                                          | Form                                       |
|---------------------------------------------------|--------------------------------------------|
| `Target`, `ObjectName`, `TriggerName`, `Element1`, `Element2`, `Emitter`, `MasterObject`, `TeleportDestObjectName` | text: one name |
| `TriggerActivate`, `StayNearTarget`, `StayAwayTarget`, `SequenceFalseTriggerName` | text: one name |
| `SequenceListenNames`, `SequenceOrderNames`, `SequenceEvalNowNames` | group of texts `A00`, `A01` and so on, one name each |
| `FireExpression`                                  | expression of names, see below             |

The name `Player` stands for the player; no placement has it. In the 10 files
all names resolve to a placement or to `Player` except 17: names of body parts
such as `$AnneBody+Anne` and the names `Cattle Prod`, `Fence` and `FKeypad-01`.
This count leaves out `TriggerActivate` and the other three properties of its
row, and `SequenceEvalNowNames`. `TriggerActivate` often names a body part as well:
`$AnneHand+Anne` 110 times and `$AnneFoot+Anne` 40 times.

`Cattle Prod` and `Fence` are sound materials: their triggers have
`SoundMaterial1` or `SoundMaterial2`, and objects of the same level have the name
as their `SoundMaterial`.

A `FireExpression` is a list of terms joined by `&` or `|`, without brackets.
A term is a trigger name with the prefixes `!` (not) and `@` in front of it, in
this order, for example `!@TrigCodeLatch-00 & @TrigGateOverlayLatch-00`. Spaces
around the operators do not count. Interpretation: without `@` the term asks
whether the trigger has fired, with `@` whether its condition holds now.
A test in the original game agrees for `@`: in `testscene`,
`Trig_VABoxesStacked-00` has the expression `!@Trig_VAPlayerNotNear-00`. The
player has to enter the volume of that trigger to stack the boxes, which fires
it, and the gold bar was still released.
A test in `be` agrees for a name without `@`: `TrigVH005-00` has the expression
`TrigVA006-00` and a `FireCount` of 1. A player who entered it first heard nothing.
After `TrigVA006-00`, 260 m away, had fired, entering `TrigVH005-00` again played its
line. So it is enough that the other trigger fired at some time, and entering too
early does not use up the count.

`RepeatPeriod` is in seconds and counts from the start of a sound. With
`PlayerInTrigger` and a `RepeatPeriod` of 3, a sound of 1.1 s was heard 11 times in
the first 30 s inside the volume, the first one at once.

A condition with the value `false` still worked: ambient sounds with
`PlayerEnterTrigger` set to `false` were heard as before. No file has that value.

The `FireCount` that counts is the one in the scene file, see
[scene.md](scene.md). With -1 in the property set and 1 there, a sound came only
once; with -1 in both it came each time.

### Waking creatures and the end of the game

Tested in `sum` of the original game; both numbers have no parameters.

`TrigWakeupA-00` has only the action 24. Its sphere of radius 51.4 encloses the start
of the player and 3 of the 19 raptors. The game was saved about 2 s after the start and
again about 60 s later, with the player 3 m from the start. In the first saved game the
blocks of just these 3 raptors had another length than in the scene file, and in the
second one they had moved 38, 46 and 64 m, to the player. The other 16 had not moved. Distance alone does not
explain it: of the 3, one started 73 m from the player, more than its `WakeUp` of 27, while
`RaptorC00-06` with a `WakeUp` of 50 stayed asleep at 67 m. The program has a class named
`CWakeAIAction`.

`TrigEndGame-00` has the action 25 with a `Delay` of 15 and then the action 31. About
15 s after the player was moved into its volume the screen turned black and the video
`win.smk` started, recognized by watching the file. It is in `data\menu` of the CD, a
Smacker file of 640 x 348 with 606 frames at 15 per second (40 s). The program has a
class named `CEndGameAction`. The other trigger with 31 is `TrigOzySecret2-00`, also in
`sum`.

## Open questions

- Except for 0, 1, 23, 24 and 31, the meanings are interpreted from the names of the parameters only. A game test would confirm them, for example 22 (visibility) or 18 (teleport).
- Whether 24 wakes exactly the creatures whose center is in the volume; it occurs only once, and a test without the trigger was not made.
- Whether `&` binds more strongly than `|`; no expression of the 10 files mixes them.
- Whether the 5 triggers with `BoundVol` and a model of 6 corners, all in `jr`, use the model or a box around it.
- The meaning of `AlphaChannel` (0, 1 or 8, almost only at triggers), `AI`, `MaxVelocity`, `EvaluateAll` and `OutsideVolume`.
- What the names that match no placement refer to, except the two sound materials.

