# Sky and fog

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All values are properties from the value table, see [valuetable.md](valuetable.md).

Sky and fog have no block of their own. They are described by the property sets
of a few placements. The values are listed here; what they do in the game is
mostly not known, and everything said about it is an interpretation.

## Placements

A level has at most one of each. The names contain the abbreviation of the level,
for example `Trig_BEStart_Fog-00`. In `testscnnght` they carry the abbreviation
of `sum`, with partly different values.

| Name             | `Class`         | `ActionType` | Levels | Content        |
|------------------|-----------------|--------------|--------|----------------|
| `..Start_Fog`    | `CStartTrigger` | 5            | 9      | fog            |
| `..Start_Sky`    | `CStartTrigger` | 13           | 9      | sky layer      |
| `..Start_Ambient`| `CStartTrigger` | 6            | 9      | ambient light  |
| `..GlobalClut`   | none            | none         | 8      | two colours    |

`testscene` has none of them, `lab` has no `..GlobalClut`. The properties are
direct members of the property set.

## Fog (`ActionType` 5)

| Property   | Type    | Values                          |
|------------|---------|---------------------------------|
| `R`        | integer | colour, red, 0 to 255           |
| `G`        | integer | colour, green                   |
| `B`        | integer | colour, blue                    |
| `FogHalf`  | float   | 0.22; 0.12 on `jr`, `testscnnght` |
| `FogPower` | float   | always 0.8                      |

In a screenshot of the original game on the level `be`, the colour at the horizon
is exactly the colour of its fog (253, 246, 233).

Interpretation: `FogHalf` is the distance at which half of the light is replaced
by the fog, in an unknown unit.

## Sky layer (`ActionType` 13)

| Property      | Type    | Values                                             |
|---------------|---------|----------------------------------------------------|
| `Height`      | float   | 1004, 1060, 1070; 1970 on `testscnnght`            |
| `Scale`       | float   | 0.075; 0.055 on `lab`                              |
| `WindSpeedX`  | float   | 1.6 to 1.8                                         |
| `WindSpeedY`  | float   | always 0.8                                         |
| `FogNear`     | float   | 0.7; 0.77 on `be`, `jr`                            |
| `FogFar`      | float   | 0.85 to 0.92, always larger than `FogNear`         |
| `Subdivision` | integer | always 32                                          |

Interpretations: the sky is a layer at the height `Height` which moves with the
wind, `Scale` sets the size of its picture, and `FogNear` and `FogFar` describe
how it fades into the fog towards the horizon.

## Ambient light (`ActionType` 6)

| Property       | Type  | Values                |
|----------------|-------|-----------------------|
| `AmbientLight` | float | 0.2; 0.17 on `be`     |

## Colours (`..GlobalClut`)

Two groups, `DefaultClutStartColor` and `DefaultClutStopColor`, each with the
integers `R`, `G` and `B`. The start colour is always darker than the stop
colour. Their use is not known.

## Sky picture

Placements of the class `CSky` use a polygon model with a single triangle, see
[geometry.md](geometry.md). Its only material slot names an 8 bit texture of
256 x 256 texels without a third texture, see [texture.md](texture.md).

| Levels             | Texture name      |
|--------------------|-------------------|
| `as`, `as2`        | `sky_acnt128.bmp` |
| `be`, `it`, `jr`   | `sky_bch128.bmp`  |
| `ij`               | `sky_ij128.bmp`   |
| `lab`              | `sky_lb128.bmp`   |
| `sum`              | `sky_su128.bmp`   |
| `testscnnght`      | `sky_night04.bmp` |
| `testscene`        | `sky.bmp`         |

`ij` and `lab` have a second placement of the class, named `TheSky-00`, with the
textures `sky_ij.bmp` and `sky_su.bmp`. It comes after the first one in the
region block.

Interpretation: the model only serves to name the texture of the sky.

## Verification

On the 10 level files: 9 fog, sky and ambient sets and 8 colour sets have the
properties above. All 12 placements of the class `CSky` have a texture as
described.

## Open questions

- Meaning of `FogPower` and `Subdivision`.
- Units of `FogHalf`, `Height`, `Scale` and the wind speeds.
- Use of the colours of `..GlobalClut`.
- Purpose of the second `CSky` placement.
