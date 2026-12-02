# Menu dialogs (`.ddf`)

Derived by Isla Sorna Preservation from observing the files of an own copy of the game.\
No third-party documentation of the game was used.

The 18 `.ddf` files in the `menu` folder describe the dialogs of the menus: size, buttons, texts and lists. They are plain ASCII text with CRLF line ends. The images they name are `.tga` files in the same folder. `ngi.ddf` is not a dialog, see below.

A `.ddf` file is a dialog template, comparable to a `DIALOG` resource of Windows. It does not style something, it lists the controls of a dialog with their type, id, position and images. The game reads it with its own code and builds the controls from it. The behaviour of a control is not in the file. It is in the game code, which finds the control by its id. Only the text drawing is known to use Windows GDI, see the text flags. How the images are drawn is not known.

The engine does not read these files. It builds its own menus, so this page only records what the files contain.

## Layout of the text

- A `;` starts a comment up to the end of the line. Comments contain switched-off controls and the names of the fields.
- Strings are in `"..."`, a backslash is doubled (`"menu\\ok_0.tga"`), a quote inside a text is `\"`.
- Numbers are decimal, the text flags are hexadecimal (`0x24`).
- Line breaks and indentation do not matter. A block ends when all its fields are read.
- A file has one `BACKGROUND` line, then any number of `UICTRL` blocks.

## `BACKGROUND`

```
BACKGROUND x y width height "image"
```

The size of the dialog, almost always `320 x 200`. `newgame.ddf` is 400 x 200 and `directload.ddf` is 320 x 240. Only `mainscreen.ddf` names an image (`640 x 480`). In all other files it is the empty string.

## `UICTRL`

```
UICTRL "type" visible enabled id x1 y1 x2 y2 ...
```

| Field     | Meaning |
|-----------|---------|
| `type`    | one of the types below, case is not significant (`BUTTON`, `button`) |
| `visible` | 1 in 145 of 152 controls |
| `enabled` | 1 in 149 of 152 controls. 0 for `progress` and `editbox` of `gamewnd.ddf` and for the OK and Delete buttons of the save and load dialogs, see below. |
| `id`      | number of the control, -1 if the game does not address it |
| `x1 y1 x2 y2` | rectangle in dialog coordinates. For `button` and `static` the corner is `-1 -1` and the size is probably that of the image. |

### The id

The id is the key by which the game finds a control. What the file says is only a default which the game can replace:

- The text boxes 1002 of `okdlg`, `hint` and `yesno` have `""` as the initial text. The dialog text comes from the game.
- The list boxes (saved games, levels, video drivers) have no entries in the file.
- The text boxes 1030 and following in `controls.ddf` are empty. They show the key bindings.
- `ngi.ddf` holds a text without any control. It belongs to a text box such as 1002.
- Controls without a function in the game, like labels and background images, have the id -1.

The ids are used per dialog. Mostly 1000 is cancel, quit or close, 1001 is OK and 1002 is the main list or text. Exceptions are `mainscreen`, `options`, `options2` and `ingameopt`, where 1000 is another button. The meaning of a button follows from its images (`ms_new_0.tga` for a new game), not from the file. This has not been checked in the game.

Pairs of ids: in `audio.ddf` the hotspot 1100 + n lies over the check box 1020 + n. In `controls.ddf` the hotspot 1010 + n lies over the text box 1030 + n.

### Types

| Type       | Fields after the rectangle |
|------------|----------------------------|
| `button`   | `1`, then 4 image names: normal, mouse over, pressed, disabled. An empty string means no image. The video driver button has `0` instead of `1`. |
| `static`   | a number (1, 0 or -1), then one image name. 0 is the preview picture of a saved game, -1 is the frame of the save dialog. |
| `checkbox` | 4 image names (off, on and two more states) |
| `hotspot`  | `0`. An invisible area which reacts to the mouse. |
| `slider`   | image name, number of units (5, 10 or 101), default unit, border or ticks |
| `progress` | frame rect, minimum, maximum, current value, step, then the colour as 3 numbers |
| `textbox`  | see below |
| `editbox`  | point size, weight, then the same as `textbox` from "transparent" on |
| `listbox`  | see below |

`textbox`, in this order, one value per line in the files:

| Field               | Notes |
|---------------------|-------|
| transparent         | 1 = transparent background |
| back lit            | 1 = text with a shadow |
| back lit offset     | pixels |
| back lit colour     | 3 numbers |
| initial text        | string |
| point size          | 10 to 20 |
| weight              | 500 or 600 mostly, 800 in a comment |
| background colour   | 3 numbers, 0 255 0 in all files (key colour) |
| text colour         | 3 numbers, 255 255 255 in all files |
| text flags          | hexadecimal, see below |
| border              | 0 or 1 |

`listbox`: point size, weight, allow selection, transparent, transparent colour (3 numbers), back lit text, back lit offset, back lit colour (3 numbers), background colour (3 numbers), text colour (3 numbers), vertical scroll bar always, border. The values are the same in all 5 list boxes.

The comments of the files carry the names of the fields, for example `; DT Flags`.

### Text flags

The flags are the `DT_*` flags of the Windows GDI text drawing function (`DrawText`). The comment `DT_WORDBREAK | DT_CENTER` in two files points to it, and the values and the way the texts are placed in the dialogs agree:

| Flags    | Bits                                                | Used for |
|----------|-----------------------------------------------------|----------|
| `0x0`    | top, left                                           | labels of the check boxes, simple texts |
| `0x11`   | `WORDBREAK` (0x10), `CENTER` (0x01)                 | `hint` text, as the comment says |
| `0x15`   | `WORDBREAK`, `CENTER`, `VCENTER` (0x04)             | `okdlg` and `yesno` text |
| `0x21`   | `SINGLELINE` (0x20), `CENTER`                       | headings of the loading screen |
| `0x24`   | `SINGLELINE`, `VCENTER`                             | edit boxes and the key binding fields, left aligned |
| `0x26`   | `SINGLELINE`, `VCENTER`, `RIGHT` (0x02)             | labels left of the key binding fields |
| `0x2015` | `EDITCONTROL` (0x2000), `WORDBREAK`, `CENTER`, `VCENTER` | video driver name |

The meaning of each bit is from the general documentation of the Windows API. It was not tested in the game.

## `ngi.ddf`

A text of 25 lines, each in `"..."`. It is the introduction of the InGen Lab level and ends with the lines for the OK and Cancel buttons. There is no `BACKGROUND` and no `UICTRL`.

## Files

| File | Dialog |
|------|--------|
| `mainscreen` | main menu, 640 x 480 |
| `options`, `options2` | options (with and without the credits button) |
| `ingameopt` | menu during the game |
| `audio`, `render`, `controls` | settings |
| `newgame`, `directload`, `loadgame`, `savegame` | start, load and save |
| `loader` | loading screen with two progress bars |
| `okdlg`, `yesno`, `hint`, `quit` | message boxes |
| `gamewnd` | edit box in the game window |
| `ngi` | level introduction text |

## Open questions

- The meaning of the number before the image of a `static`, and of the 3rd and 4th image of a `checkbox`.
- Which values of the file the game replaces. Whether it also changes position, visibility or the enabled flag is not known.
