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
| 12     | float    | unknown; 0 to 2, only set in `Effects.tpa`     |
| 16     | float    | unknown; 0 or negative, down to -30            |
| 20     | 36 bytes | copy of the first 36 bytes of the sound block  |

The entries are not sorted by their ID. Several entries may name the same block.
The blocks start where the directory ends, follow each other without gaps and end
at the offset given in the header.

## Sound ID

Many IDs are the CRC32 (as in zlib) of a name in lower case. The names are found
in the level files, mostly as text values of the value table, see
[valuetable.md](valuetable.md). They match 686 of the 1248 different IDs; for
`Menu.tpa` none is known. The same ID may occur in more than one archive.

## Sound block

| Offset | Type     | Meaning                                              |
|--------|----------|------------------------------------------------------|
| 0      | 4 bytes  | `WBOR`                                               |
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
- Compressed blocks have 16 bit samples. With `n = U / 2` samples (all channels
  together), S is `(n + 1) / 2` (rounded down) plus 7 for every started group of
  4096 samples, minus 1 to 15.

So a sample takes about 4 bits. How the data is decoded is not known.

Interpretation: uncompressed data is plain PCM. This has not been checked by
playing it.

### Text data

Present when the header is longer than 36 bytes.

| Size     | Meaning                                              |
|----------|------------------------------------------------------|
| 4        | number of bytes which follow, `H - 40`               |
| 4        | number of lines                                      |
| variable | the lines: an integer and a zero terminated text     |
| 4        | unknown, mostly 0                                    |

The sizes are given in bytes. The texts are spoken sentences.

Interpretation: the texts are subtitles. The integer of a line (3 to 43) grows
with the length of its text, and the sum over a block grows with the length of
the sound (correlation 0.93). It may control how long a line is shown; its unit
is not known.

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
for example `Metal Soft` or `Terrain - Grass`. Every pair occurs once.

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

Interpretation, not confirmed: the table chooses the sounds heard when things
made of these two materials touch.

## Verification

On the 4 archives (1258 entries, 1248 different IDs, 1245 sound blocks):

- the blocks fill the space between directory and end of data without gaps,
- every directory entry repeats the first 36 bytes of its block,
- every block has the magic, the value 110 and the length `H + S`,
- all 478 blocks with text data are read exactly by the layout above,
- all 951 compressed blocks satisfy the relation of the sizes.

All 2598 table records have the flags, the zero and the slot IDs as described.

## Open questions

- Decoding of the compressed sound data.
- Meaning of the two floats of a directory entry.
- Names of the other sound IDs.
- Meaning of the values of the table, and of the three numbers without a name.
- Unit of the integer of a text line.
