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
the 10 files. Only 0, 1 and 23 were tested in the game, see below.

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
| 24     | none                                                | not known                            |
| 25     | `Delay`                                             | wait, only in action groups          |
| 27     | `TriggerName`, `Value`                              | set another trigger or variable      |
| 28     | `HintID`                                            | show a hint (F1)                     |
| 29     | `AudioEnvironment`, `ReverbVolume`, `ReverbDecay`, `ReverbDamping` | set the reverb of the room |
| 31     | none                                                | not known                            |
| 34     | `OverlayText`, `ProcessStyle`                       | show a text on the screen            |

The numbers 3, 4, 8, 12, 14, 15, 19, 26, 30, 32 and 33 do not occur.

## Other trigger properties

| Property                                         | Meaning                                  |
|--------------------------------------------------|------------------------------------------|
| `FireCount`                                      | how often it fires, -1 for always        |
| `MaxVolDistance`                                 | for ambient sounds, see below            |
| `PlayerEnterTrigger`, `PlayerInTrigger`, `PlayerLeaveTrigger`; the same for `Creature` and `Object`, but no `CreatureLeaveTrigger` | what fires a location trigger |
| `TriggerActivate`                                | the object that fires it, for the conditions with `Object` |
| `PickUpObject`, `PutDownObject`, `UseObject`     | what fires an object trigger             |
| `CreatureDie`                                    | fires a creature trigger                 |
| `BoundVol`                                       | 1 for a box instead of a sphere, see below |
| `PointTrigger`                                   | always false; not known                  |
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
- The point that is tested is the position the game displays for the player,
  about 1.445 above the ground, not the feet.
- `PlayerEnterTrigger` also fires when the player starts inside the volume.
- With a `FireCount` of 1 the trigger stays silent when the player enters again.

A trigger with a radius of 47.36 could still be heard, very quietly, at a
distance of 47.43, and no longer at 47.64. The position is displayed with one
decimal place.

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
silent there, also while a sound is playing.

Neither ambient sounds nor the speech of Anne and Hammond (action 0, several
triggers in `be`) have a direction: they do not change when the player turns.

A sound at an object (action 23) does. It was tested with `TrigVTourGuide-00` in
`be`, which has an `Attenuation` of 2 and the button it belongs to as its
`Emitter`: the sound moves between left and right when the player turns, clearly
from some distance and hardly when standing close to the button. It is quieter at a
distance of 5 than beside the button. The distance at which it becomes silent was
not reached.

Interpretation, not measured: `MaxVolDistance` is the part of the radius within
which the sound has its full volume. With 0.85 the sound was about as loud at
0.61 of the radius as near the center, and clearly fading at 0.92.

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

## Open questions

- Except for 0, 1 and 23, the meanings are interpreted from the names of the parameters only. A game test would confirm them, for example 22 (visibility) or 18 (teleport).
- The numbers 24 and 31 have no parameters.
- Whether `&` binds more strongly than `|`; no expression of the 10 files mixes them.
- Whether the 5 triggers with `BoundVol` and a model of 6 corners, all in `jr`, use the model or a box around it.
- The meaning of `AlphaChannel` (0, 1 or 8, almost only at triggers), `AI`, `MaxVelocity`, `EvaluateAll` and `OutsideVolume`.
- What the names that match no placement refer to, except the two sound materials.

