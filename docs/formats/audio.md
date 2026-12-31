# Audio archives (`.tpa`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.\
All integers are unsigned little-endian, 32 bit unless noted otherwise; all floating point values are 32 bit IEEE.

An audio archive holds sounds which are found by an ID. There are four archives:
`ambient.tpa`, `Effects.tpa`, `Menu.tpa` and `Stream.tpa`.

    header
    directory
    sound blocks
    sound material table     (only in Effects.tpa)

## Header (24 bytes)

| Offset | Meaning                                                  |
|--------|----------------------------------------------------------|
| 0      | always `0x150`; probably the format version              |
| 4      | number of different sound blocks                         |
| 8      | offset of the directory, always 24                       |
| 12     | number of records of the sound material table, 0 if none |
| 16     | end of the sound blocks; the table starts here           |
| 20     | N: number of directory entries                           |

Without a table, offset 16 holds the size of the file.

## Directory (56 bytes per entry)

| Offset | Type     | Meaning                                        |
|--------|----------|------------------------------------------------|
| 0      | integer  | sound ID                                       |
| 4      | integer  | offset of the sound block                      |
| 8      | integer  | length of the sound block                      |
| 12     | float    | 0 to 2, see below; only set in `Effects.tpa`   |
| 16     | float    | 0 or negative, down to -30, see below          |
| 20     | 36 bytes | copy of the first 36 bytes of the sound block  |

The entries are not sorted by their ID. Several entries may name the same block.
The blocks start where the directory ends, follow each other without gaps and end
at the offset given in the header.

### The two floats

The first float is set in 172 entries. 168 of them belong to sounds of creatures,
by their names (`trex-`, `rapt-`, `dino-` and so on; some of these names do not
stand in the game files), one to `plastic crate small` and three to sounds
without a name. The values are mostly between 0.25 and 2. They differ by kind of
creature and of sound, for example 0.25 for `trex-bite-01`, 0.3 for
`trex-roar-01` and 1.75 for `rapt-roar-02`. They do not follow loudness, length
(correlation -0.08) or pitch of the sound. The footsteps of creatures, for example
`trex-foot-dirt`, have no value.

The level files hold property sets of the class `AI Command` whose names start
with `Vocal`, such as `VocalTrexBite`. They name 141 sounds in `A00`, `A01` and
so on. 139 of these have the first float set. The same kind of command mostly has
the same few values.

Interpretation, not confirmed: the value belongs to the voices of the creatures,
perhaps to their movement while they make the sound. What it controls is not
known.

The second float is set in 7 entries only.

Interpretation, not confirmed: the second float changes the volume in decibels.
The level files give volumes of sounds in the same range, in properties such as
`Volume` and `MasterVolumeMin`.

## Sound ID

Many IDs are the CRC32 (as in zlib) of a name in lower case. Names for 1052 of the
1248 different IDs are known:

| Archive       | IDs with a name |
|---------------|-----------------|
| `ambient.tpa` | 141 of 159      |
| `Effects.tpa` | 457 of 628      |
| `Menu.tpa`    | 16 of 16        |
| `Stream.tpa`  | 445 of 455      |

687 of these names stand in the game files, nearly all as text values of the value
table, see [valuetable.md](valuetable.md). 17 stand as plain text in the program,
`trespass.exe`, see below. The other 348 were found by completing
the patterns of the known names and comparing the CRC32. By the number of names
tried, single ones of them may be chance matches. The order of the directory helps to
tell: sounds of one kind mostly stand together, often sorted by their names. A name found this way for a
contact sound belonged to a spoken line; it was recognized by listening and
replaced by the name `vc h98 - a180`. Two of the names, `plastic crate metal` and
`wood hard metal`, are supported by the sound material table: the records which
use these sounds are pairs of such materials with metal. In the same way `plastic crate cement`
is only used by pairs with a plastic crate, and `water hand01` by the hand, a keycard or a
soda can with water. `silence` has the same samples as `missing`. Five names fit what is
heard: `trex-foot-watr` (a splash), `amb-ph-btrap01 dopl` (a bird), `spec-crane start` (an
engine starts), `gun - shotgun load` (a shotgun is loaded) and `spec-generator` (a hum). The names of the
speech and tutorial sounds below are supported by their texts.

8 of the 1248 IDs occur in more than one archive. For 6 of them the sound blocks
are identical. The other two are `F0A07BD9`, see below, and `F3C692B3`
(`water splash ij`): in `Effects.tpa` it is a sound of 4.8 s with one channel, in
`ambient.tpa` one of 2.6 s with two channels. Tested in the original game with
`water splash ij`: a trigger plays the one of `ambient.tpa` as an ambient sound
(action 1) and the one of `Effects.tpa` as a sound at an object (action 23). It
looks in no other archive, see [triggers.md](triggers.md).

| Pattern                            | Example                       | Sounds                       |
|------------------------------------|-------------------------------|------------------------------|
| `va<n>`                            | `va128`                       | speech, see below            |
| `vh<n>`                            | `vh146`                       | speech, see below            |
| `vc h<n> - a<m>`, `vc a<m> - h<n>` | `vc h98 - a180`               | speech of both, see below    |
| `anne<kind><n>`                    | `anneusegun2`, `annecaution1` | remarks of the player figure |
| `anneammonumeral<n><letter>`       | `anneammonumeral1a`           | spoken numbers               |
| `tutorial-<action>`                | `tutorial-pickup`             | hints, silent with a text    |
| `<creature>-<action>-<n>`          | `trex-call-01`                | creatures                    |
| `<creature>-foot-<terrain>`        | `trex-foot-dirt`              | footsteps                    |
| `amb-<place>-<letter><n>`          | `amb-pv-a01`                  | surroundings                 |
| `music - <name> #<n>`              | `music - trex encounter #3`   | music                        |
| `<material> <letter>`              | `metal pinging a`             | contact sounds               |
| `<material> <material>`            | `plastic crate metal`         | contact sounds of a pair     |

Names of the forms `va<n>` (164) and `vh<n>` (153) all belong to sounds of
`Stream.tpa` with text data. So do 6 of the 7 names `vc h<n> - a<m>` and
`vc a<m> - h<n>`; the 7th has no text. In the 5 cases where both parts exist as sounds of their own,
the lines of the `vc` sound are exactly those of `vh<n>` followed by those of
`va<m>`, or the other way round as the name says. What `vc` stands for is not
known.

The kinds of `anne<kind><n>` are `caution`, `dinoflee`, `dinokill`, `dinoshoot`,
`endgame`, `fear`, `general`, `idle`, `tire`, `effort` and a few more. Sounds with the
same kind have numbered lines of the same sort: those of `annecaution` are `Listen` and
`Watch the corners`, those of `annedinoflee` are `Gone` and `Scared it off.` The
10 names `tutorial-<action>` belong to sounds which are silent (0.5 s, all samples
0) and only carry a text such as `To pick up an item...`.

The ID `F0A07BD9` is silent in `Effects.tpa`, `Stream.tpa` and `ambient.tpa`
(0.75 s, 11025 Hz, mono, all samples 0) and the sound of 1 s with two channels
in `Menu.tpa`. Its name is `missing`. Interpretation: it stands in for a sound that is
not there.

The names of all sounds of `Menu.tpa` stand in the program:

| ID         | Name                  | ID         | Name                    |
|------------|-----------------------|------------|-------------------------|
| `58382169` | `options - main loop` | `C65EDAC7` | `bird 07`               |
| `2F3D7FF2` | `bird 01`             | `BA32758C` | `dino - rapt dist a`    |
| `B6342E48` | `bird 02`             | `233B2436` | `dino - rapt dist b`    |
| `C1331EDE` | `bird 03`             | `543C14A0` | `dino - rapt dist c`    |
| `5F578B7D` | `bird 04`             | `2FE69755` | `dino - trex dist a`    |
| `2850BBEB` | `bird 05`             | `B6EFC6EF` | `dino - trex dist b`    |
| `B159EA51` | `bird 06`             | `3F263B36` | `dino - trex dist misc` |
| `F0A07BD9` | `missing`             | `15E936B2` | `dino - trex foot`      |

Two of them are supported by the sound itself: `dino - trex foot` has the same samples
as `trex-foot-dirt` in `Effects.tpa`, and `dino - rapt dist b` the same as
`rapt-dist-02`. `dino - trex foot` (1.25 s) is also the click of the buttons in the
menus, found by listening. The 17th name is `placeholder vocal` (`8F4FEA56`) in
`Effects.tpa`.

Interpretation, not confirmed: `v` stands for voice, `a` for Anne, the player
figure, and `h` for John Hammond, followed by a number. In samples of the texts
those of `va` fit Anne, who is addressed by this name, and those of `vh` fit
Hammond, who introduces himself in `vh2`.

The `.scn` files were searched as well. Beyond what chance explains, they hold no
sound ID as a number at any offset, and their runs of printable characters give no
further names.

## Sound block

| Offset | Type     | Meaning                                              |
|--------|----------|------------------------------------------------------|
| 0      | 4 bytes  | magic key `WBOR`                                     |
| 4      | integer  | always 110; probably a version                       |
| 8      | integer  | H: size of the block header, at least 36             |
| 12     | integer  | compression: 0, `0x0404` or `0x0808`                 |
| 16     | integer  | S: number of bytes of stored sound data              |
| 20     | integer  | U: number of bytes of unpacked sound data            |
| 24     | integer  | sample rate: 11025, 22050 or 44100                   |
| 28     | 1 byte   | bits per sample: 16, rarely 8                        |
| 29     | 1 byte   | number of channels: 1 or 2                           |
| 30     | 1 byte   | 1 if compressed, else 0                              |
| 31     | 1 byte   | always 0                                             |
| 32     | integer  | offset of the text data in the block (36), 0 if none |

The sound data starts at offset H, and the length of the block is `H + S`.

### Compression

- Without compression S equals U.
- `0x0404` only occurs with one channel, `0x0808` only with two.
- Compressed blocks have 16 bit samples, stored as 4 bit codes (IMA ADPCM).

Uncompressed data is plain PCM.

### Compressed data

The sound data consists of **data blocks** of `1028 * C` bytes for C channels; the
last one is shorter. A data block starts with one state of 4 bytes per channel:

| Offset | Type    | Meaning                          |
|--------|---------|----------------------------------|
| 0      | signed 16 bit | first sample of the data block |
| 2      | 1 byte  | step index, 0 to 88              |
| 3      | 1 byte  | always 0                         |

The codes follow, 2048 per channel in a full data block. The low half of a byte
comes first. With two channels, groups of 4 bytes (8 codes) alternate: first
channel, second channel, and so on.

So a data block holds 2049 samples per channel: the sample of the state, and one
sample for every code. The state of the first data block has the step index 0.

### Decoding

This is the common IMA ADPCM method. Each channel keeps a sample and a step
index, both taken from the state. For every code:

```cpp
const std::int32_t nStep = nStepTable[nIndex];
std::int32_t nDifference = nStep >> 3;
if (uCode & 4) nDifference += nStep;
if (uCode & 2) nDifference += nStep >> 1;
if (uCode & 1) nDifference += nStep >> 2;
nSample += (uCode & 8) ? -nDifference : nDifference;
nSample = std::clamp(nSample, -32768, 32767);  // this is the output sample
nIndex = std::clamp(nIndex + nIndexTable[uCode & 7], 0, 88);
```

```cpp
const std::int32_t nIndexTable[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };
const std::int32_t nStepTable[89] =
{
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230,
    253, 279, 307, 337, 371, 408, 449, 494, 544, 598, 658, 724, 796, 876, 963,
    1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
    3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442,
    11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794,
    32767
};
```

The difference can also be computed as `((2 * (uCode & 7) + 1) * nStep) >> 3`.
The files fit the way shown above better: in 2857 quiet data blocks, the last
decoded sample differs from the first sample of the next block by 13 on average,
with the other way by 28. It is the closer one in 2025 of these blocks, the other
way in 546.

### Size of the compressed data

The unpacked data has `F = U / (2 * C)` samples per channel, in `N = F / 2049`
data blocks (rounded up). The last one stands for `r = F - (N - 1) * 2049`
samples, 1 to 2049. It is cut short (all divisions rounded down):

| Channels | Bytes of the last data block |
|----------|------------------------------|
| 1        | `4 + (r - 2) / 2`            |
| 2        | `8 + 8 * ((r - 2) / 8)`      |

So the codes of the last 1 or 2 samples (two channels: 1 to 8) are not stored.
What the game plays in their place is not known. Of the 891 compressed sounds with
one channel, 445 lack 1 sample and 446 lack 2. That is 0.1 ms at most. These
sounds end close to silence, as the uncompressed ones do: the last sample is below
2 % of the root mean square of the sound in 78 % of them (86 % of the uncompressed
sounds), so the loss is not audible.

### Text data

Present when the header is longer than 36 bytes.

| Size     | Meaning                                              |
|----------|------------------------------------------------------|
| 4        | number of bytes which follow, `H - 40`               |
| 4        | number of lines                                      |
| variable | the lines: an integer and a zero terminated text     |
| 4        | unknown, see below                                   |

The sizes are given in bytes. The texts are spoken sentences.

The texts are the subtitles of the game. A few contain `0D`, where the game begins a new
line. The integer of a line (3 to 43) is the time it is shown, in units of 0.2 s.
Evidence:

- a recording of the game shows the lines of `va6`, `va7`, `vh2`, `va8` and `vh5` at the
  bottom of the picture, white and as large as the texts of the triggers. With 0.2 s, all
  line changes fit the pictures: three in `va8` and `vh5` were seen to 0.1 s, the others
  in pictures 1 s apart,
- the first line comes with the start of the sound. The last one keeps its time when the
  sound is over: `vh5` lasts 2.8 s, its line of 16 units stayed for 3.2 s,
- the lines of the next sound wait for that: `va8` began 0.4 s before the 6 s of the line of
  `vh2` were over, and its first line came only after them; the line of `vh5` waited in the
  same way,
- the integer grows with the length of its text (correlation 0.80 over 975 lines), and
  the sum over a block with the length of the sound (0.93).

The speech itself is a little slower than the lines: in 11 clearly audible starts of
spoken lines, the start divided by the sum of the preceding integers is 0.20 s to 0.22 s.

The 4 bytes after the last line are 0 in 235 of the 478 blocks. In the other 243
they have 242 different values, 189 of them with all four bytes set, such as
`33 00 0b 00` after `One`. About half of the blocks of every group (`va`, `vh`,
`anne...`, the unnamed ones) have them, regardless of length or number of lines.
Interpretation: these bytes are no value but memory which was never cleared.

## Sound material table

Only `Effects.tpa` has it, with 2598 records of 152 bytes. A record belongs to a
pair of **sound materials** and names up to three sounds.

| Offset | Type         | Meaning                                         |
|--------|--------------|-------------------------------------------------|
| 0      | integer      | first sound material                            |
| 4      | integer      | second sound material, not smaller than the first |
| 8      | integer      | flags, see below                                |
| 12     | float        | unknown, 0 to 59                                |
| 16     | integer      | always 0                                        |
| 20     | 3 integers   | sound ID of the slots 0, 1 and 2                |
| 32     | 3 x 10 float | values of the slots 0, 1 and 2                  |

A sound material is the CRC32 (as in zlib) of a name in lower case. 81 of the 84
different numbers are the text of a property `SoundMaterial` of the level files,
for example `Metal Soft` or `Terrain - Grass`. A further one is the CRC32 of
`bullet`, found by trying words: its 72 records pair it with almost every other
material. Two numbers have no name: `64205f14` (4 records, with `anne-body`,
`cattle prod`, `bullet` and itself) and `e3c52b3b` (3 records, with `anne-foot`,
`terrain - wood loose` and `metal resonate 2`). Every pair occurs once.

The lowest 7 bits of the flags are 1 or 2: slot 0, or the slots 0 and 1, are
used. Bit 7 (`0x80`) says that slot 2 is used. Every used slot names a sound of
the same archive. An unused slot has the ID 0; its values are meaningless.

| Value of a slot | Observed range   | Most frequent |
|-----------------|------------------|---------------|
| 0               | 0.005 to 1       | 1             |
| 1               | 0 to 0.002       | 0             |
| 2               | 0 to 2.88        |               |
| 3               | -1.1 to 10       | 0             |
| 4               | always 1         | 1             |
| 5               | -1 to 0.031      | -1            |
| 6               | -0.24 to 0.63    | 0             |
| 7               | -0.55 to 0.24    | 0             |
| 8               | 0.001 to 7       |               |
| 9               | 0 to 0.89        | 0.2           |

### What the values show

- The slots 0 and 1 mostly hold sounds which are typical for the two materials:
  the most frequent sound of a material occurs in 57 % (median) of the records
  with this material. Which slot belongs to which material is not fixed. Some of
  these sounds are named after the material, for example `wood crate small` or
  `metal pinging a`.
- The slot 2 is used in 160 records, mostly of a terrain and an object. It has 12
  different sounds of 0.75 to 2.6 s, none of them with a known name; one of
  them is the silent sound.
- None of the 9 values which vary follows the loudness, the length or the peak of
  the sound of its slot (correlations between -0.11 and 0.16 over 4604 slots of
  sounds with one channel).
- Six of the slot 2 sounds, which 148 of these records use, were checked by
  listening. Five sound like something scraping or being pushed, or like metal
  which moves, clatters or creaks; for one of the five this was heard with some
  doubt. The sixth could not be identified.
- The values 0, 6 and 9 are in about 94 % equal for all uses of the same sound,
  value 7 in 82 %. They may describe the sound.
- The values 2, 3 and 8 mostly differ between uses of a sound. They depend on the
  pair of materials. The values 2 and 3 are opposed (correlation -0.64); their sum
  is between 0.9 and 1.1 in 56 % of the slots.
- The values 2, 3, 6, 7 and 9 are multiples of 0.01. Value 0 is a multiple of
  1/128 in 94 % of the slots. Value 8 is `0.001 + k * 6.999 / 500` with a whole
  number k, or exactly 1.
- The float at offset 12 is mostly 0.35. 28 of its 35 values of 2 or more belong
  to pairs with a water material or a material named `fall`.

Interpretation, not confirmed: the table chooses the sounds heard when things
made of these two materials touch. The slots 0 and 1 may be the sounds of an
impact, and slot 2 the sound while one thing slides over the other. Value 0 may
be a volume, and the float at offset 12 a time before the pair sounds again.

## Structures

The structures illustrate the layout; they are not the types of the engine. All
values are little-endian and follow each other without padding.

```cpp
struct SArchiveHeader
{
    std::uint32_t uVersion;         // 0x150
    std::uint32_t uBlockCount;      // different sound blocks
    std::uint32_t uDirectoryOffset; // 24
    std::uint32_t uMaterialRecords; // 0 without a table
    std::uint32_t uDataEnd;         // start of the table
    std::uint32_t uEntryCount;      // N
};
static_assert(sizeof(SArchiveHeader) == 24);

struct SArchiveEntry
{
    std::uint32_t uSoundId;
    std::uint32_t uOffset;
    std::uint32_t uLength;
    float         flUnknown0;
    float         flUnknown1;
    std::uint8_t  uBlockStart[36];  // copy of the sound block header
};
static_assert(sizeof(SArchiveEntry) == 56);

struct SSoundHeader
{
    char          cMagic[4];        // "WBOR"
    std::uint32_t uVersion;         // 110
    std::uint32_t uHeaderSize;      // H
    std::uint32_t uCompression;     // 0, 0x0404 or 0x0808
    std::uint32_t uStoredSize;      // S
    std::uint32_t uUnpackedSize;    // U
    std::uint32_t uSampleRate;
    std::uint8_t  uBitsPerSample;
    std::uint8_t  uChannels;
    std::uint8_t  uCompressed;      // 0 or 1
    std::uint8_t  uZero;
    std::uint32_t uTextOffset;      // 36, or 0 without text data
};
static_assert(sizeof(SSoundHeader) == 36);

struct STextHeader                  // only with text data
{
    std::uint32_t uSize;            // H - 40
    std::uint32_t uLineCount;
    // per line: std::uint32_t uValue; char szText[];
    // std::uint32_t uUnknown;
};
static_assert(sizeof(STextHeader) == 8);

struct SChannelState                // start of a compressed data block
{
    std::int16_t nSample;
    std::uint8_t uStepIndex;        // 0 to 88
    std::uint8_t uZero;
};
static_assert(sizeof(SChannelState) == 4);

struct SSoundMaterialRecord
{
    std::uint32_t uFirstMaterial;
    std::uint32_t uSecondMaterial;
    std::uint32_t uFlags;
    float         flUnknown;
    std::uint32_t uZero;
    std::uint32_t uSoundId[3];      // one per slot
    float         flSlotValues[3][10];
};
static_assert(sizeof(SSoundMaterialRecord) == 152);
```

## Verification

On the 4 archives (1258 entries, 1248 different IDs, 1245 sound blocks):

- the blocks fill the space between directory and end of data without gaps,
- every directory entry repeats the first 36 bytes of its block,
- every block has the magic, the value 110 and the length `H + S`,
- all 478 blocks with text data are read exactly by the layout above,
- all 940 compressed blocks satisfy the relation of the sizes.

The compressed blocks hold 48219 pairs of a data block and its successor (counted
per channel). In every pair, the step index after decoding the first one equals the
step index stored in the second one. The sample stored there continues the decoded
signal. Of 99.8 million decoded samples, 1765 are limited to the 16 bit range.

A few sounds of both kinds, uncompressed and decoded, have been checked by
listening to them.

All 2598 table records have the flags, the zero and the slot IDs as described.

## Open questions

- Meaning of the first float of a directory entry.
- Names of the other 196 sound IDs, and of the
  two sound materials without a name.
- Meaning of the values of the table.
