# Value table (`.grf`, block type `0x2000`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are little-endian, unsigned 32 bit unless noted otherwise.

The value table holds the properties of the placements of a level, see
[region.md](region.md). There is one per `.grf` file. It has two lists: all
strings, then all values. The values form trees.

## Layout

| Size     | Meaning                    |
|----------|----------------------------|
| 6        | always 0                   |
| 4        | N: number of strings       |
| 6        | always 0                   |
| 4        | N again                    |
| variable | N string records           |
| 5        | always 0                   |
| 4        | M: number of values        |
| 5        | always 0                   |
| 4        | M again                    |
| variable | M value records            |

The block ends after the last value record.

## String record

| Size     | Meaning                                  |
|----------|------------------------------------------|
| variable | text, zero terminated                    |
| 4        | number of the string, counting from 0    |
| 4        | use count, see below                     |

Every string occurs once per file. The use count is the number of values that use
the string as their name plus the number of text values with this text. Three
strings per file differ from this rule: `Class`, `Wrap` and `NoCache`.

## Value record

| Size     | Meaning                                                      |
|----------|--------------------------------------------------------------|
| 1        | type, see below                                              |
| 2        | always the bytes 1, 0                                        |
| 4        | number of the value, counting from 0                         |
| 4        | always 1                                                     |
| 4        | name: number of a string                                     |
| 4        | unknown; mostly counts the values with this name from 1 on   |
| 8        | always 0                                                     |
| variable | data, depends on the type                                    |
| 4        | number of the value again                                    |
| 4        | always 1                                                     |

| Type | Data                                                | Count |
|------|-----------------------------------------------------|-------|
| 1    | 1 byte, 0 or 1: truth value                         | 36265 |
| 3    | signed integer, 4 bytes                             | 19816 |
| 4    | float, 4 bytes                                      | 18908 |
| 5    | text, zero terminated                               | 34498 |
| 6    | group: a count, then per member two integers        | 16415 |

Type 2 does not occur.

The first integer of a group member is the number of a value, the second is
always 1. Every text value also occurs in the string list.

## Trees

- A group only refers to values with a smaller number.
- No value is a member of more than one group.
- The groups which are not a member of another group are the property sets of
  placements. Every one of them is used by at least one placement record.

## Properties

A property set usually has a text value named `Class`. Examples of its texts, with
the number of placements on all levels:

| Class               | Placements |
|---------------------|------------|
| `CInstance`         | 46828      |
| `CTerrainObj`       | 25975      |
| no `Class` property | 3478       |
| `AI Command`        | 860        |
| `CMagnet`           | 829        |
| `CLocationTrigger`  | 741        |
| `CGun`              | 436        |
| `CAnimal`           | 207        |

There are further classes, among them more kinds of triggers.

Interpretations, not confirmed:

- Trigger classes describe actions in groups named `Action00`, `Action01` and so
  on. Each has a number `ActionType` and further parameters.
- A property `Visible` with the value false marks placements which are not drawn.

## Sounds

Many text values are names of sounds in the `.tpa` archives, see
[audio.md](audio.md): the ID of a sound is the CRC32 (as in zlib) of its name in
lower case. The text values of the 10 levels match 686 of 1248 sound IDs. Such
names are found in properties such as `Sample`, `RingSample`, `EmptyClipSample`
and `A00`.

The property `SoundMaterial` names the sound material of a placement, which the
table in `Effects.tpa` uses.

## Verification

On the 10 level files all 25322 strings and 125902 values have this layout, and
every block is read exactly to its end.

## Open questions

- Meaning of the unknown integer of a value record.
- Why the use count of three strings differs.
- Meaning of the properties and of the action numbers.
