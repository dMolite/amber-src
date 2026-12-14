# Triggers and actions

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.

Triggers are placements whose property set describes something that happens in the level. The property sets are in the value table, see [valuetable.md](valuetable.md). The fog, light and cloud actions (5, 6, 7, 13) are also described in [atmosphere.md](atmosphere.md).


The classes `CLocationTrigger`, `CCollisionTrigger`, `CBooleanTrigger`,
`CStartTrigger`, `CObjectTrigger`, `CCreatureTrigger`, `CSequenceTrigger`,
`CTimerTrigger` and `CVariableTrigger` are triggers; the 10 files have 975 of
them. Each has an object with a geometry, which gives its volume. A trigger has a number `ActionType` and the
parameters of this action in the same property set. A trigger with more than one
action instead has groups named `Action00`, `Action01` and so on, each with an
`ActionType` and its parameters. The same numbers occur in both forms.

## Actions

The meanings below are read from the names of the parameters and their values in
the 10 files. They were not tested in the game.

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
| `PlayerEnterTrigger`, `PlayerLeaveTrigger`, `CreatureEnterTrigger`, `ObjectEnterTrigger`, `ObjectLeaveTrigger` | what fires it |
| `BoundVol`, `PointTrigger`                       | whether it uses the volume of the placement or a point |
| `Element1`, `Element2`                           | objects of a collision trigger           |
| `FireExpression`                                 | expression of trigger names with `\|` of a boolean trigger |
| `SequenceListenNames`, `SequenceOrderNames`      | names of the triggers of a sequence trigger |
| `RepeatPeriod`, `FireDelay`                      | times in seconds                         |

## Names of placements

These properties name other placements by their name, without regard to case:

| Property                                          | Form                                       |
|---------------------------------------------------|--------------------------------------------|
| `Target`, `ObjectName`, `TriggerName`, `Element1`, `Element2`, `Emitter`, `MasterObject`, `TeleportDestObjectName` | text: one name |
| `SequenceListenNames`, `SequenceOrderNames`       | group of texts `A00`, `A01` and so on, one name each |
| `FireExpression`                                  | expression of names, see below             |

The name `Player` stands for the player; no placement has it. In the 10 files
all names resolve to a placement or to `Player` except 17: names of body parts
such as `$AnneBody+Anne` and the names `Cattle Prod`, `Fence` and `FKeypad-01`.

A `FireExpression` is a list of terms joined by `&` or `|`, without brackets.
A term is a trigger name with the prefixes `!` (not) and `@` in front of it, in
this order, for example `!@TrigCodeLatch-00 & @TrigGateOverlayLatch-00`. Spaces
around the operators do not count. Interpretation: without `@` the term asks
whether the trigger has fired, with `@` whether its condition holds now.

## Open questions

- The meanings are interpreted from the names of the parameters only. A game test would confirm them, for example 22 (visibility) or 18 (teleport).
- The numbers 24 and 31 have no parameters.
- Whether `&` binds more strongly than `|`; no expression of the 10 files mixes them.
- What the 17 names that match no placement refer to.

