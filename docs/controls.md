# Controls

How to control the two development views of Amber Render. How to start them is
described in the [README](../README.md#running). The key bindings are fixed for
now.

## General

Click into the window to look around with the mouse. `Esc` clears the
selection, else closes the debug overlay or frees the mouse; once none of
these is left, it quits. A gamepad can be used as well.

## Console

`F2` or the key left of the `1` opens and closes the developer console, `Esc`
closes it. While it is open, the keyboard belongs to it and the mouse is free;
the world goes on. It shows the log and runs the line typed below it: the name
of a command or variable, followed by its values. A text with spaces needs
quotation marks.

| Line                | Effect                                                |
|---------------------|-------------------------------------------------------|
| `help [name]`       | explains the console, a command or a variable         |
| `cmdlist`           | lists all commands                                    |
| `cvarlist`          | lists all variables with their values                 |
| `find <text>`       | lists those with the text in their name or help       |
| `<variable>`        | shows the value, the default and what is allowed      |
| `<variable> <value>`| changes the value                                     |
| `toggle <variable>` | switches to the next value                            |
| `reset <variable>`  | sets the default                                      |
| `echo [text...]`    | shows the text                                        |
| `clear`             | empties the console, but not the log file             |
| `version`           | shows the version                                     |
| `quit`              | ends the program                                      |
| `developer 0\|1`    | hides or shows debug messages                         |

In debug builds `developer` starts with 1, else with 0.

While a line is typed, the names that fit are shown below it.

| Key                   | Effect                                                |
|-----------------------|-------------------------------------------------------|
| `Tab`                 | completes the word, then goes through the suggestions |
| `Shift` + `Tab`       | goes through the suggestions backwards                |
| `↑` `↓`               | earlier lines of this session                         |
| `Page Up` `Page Down` | scrolls the log, as does the mouse wheel              |
| left mouse button     | selects text of the log                               |
| `Ctrl` + `C`          | copies the selected text                              |

## World viewer

Started with `--world`.

| Action                            | Keyboard        | Gamepad            |
|-----------------------------------|-----------------|--------------------|
| move                              | `W` `A` `S` `D` | left stick         |
| look around                       | mouse           | right stick        |
| switch between flying and walking | `V`             | D-pad down         |
| fly up, jump when walking         | `Space`         | lower face button  |
| fly down                          | left `Ctrl`     | right face button  |
| fly faster, run when walking      | left `Shift`    | left shoulder      |
| terrain: off, surface, grid       | `G`             | press left stick   |
| sky and fog                       | `F`             | press right stick  |
| textures                          | `T`             | upper face button  |
| relief                            | `B`             | D-pad up           |
| objects the game does not draw    | `H`             | Back               |
| volumes of the triggers           | `K`             | none               |
| bounds: off, box, hull            | `X`             | none               |
| name the object in the middle     | `I`             | none               |
| change the rotation order         | `←` `→`         | D-pad left, right  |
| clear selection, free mouse, quit | `Esc`           | Start              |

The result of `I` is shown in the window title and written to the log.

`H` shows the objects which the game does not draw: volumes such as water areas,
invisible bodies for collisions and hidden surfaces. They appear as translucent
blue shapes, whatever their material says. `K` shows the volumes of the
triggers in translucent magenta. Grey surfaces are those
whose texture is missing in the files.

`X` draws the bounds of every shown object. "Box" is the box around its
vertices, along the axes of the model, in yellow. "Hull" is the body the extra
points of the model form in the game data, see [geometry.md](formats/geometry.md),
in red: its edges if they are the corners of a box, else a small cross at every
point. The debug overlay (`F1`) chooses the bounds too.

Walking needs a level with terrain and starts on the ground below the camera. It
is an early version, see [player.md](player.md).

## Model viewer

Started with `--view`. The model turns by itself while the mouse is free.

| Action               | Keyboard | Gamepad           |
|----------------------|----------|-------------------|
| previous, next model | `←` `→`  | D-pad left, right |
| turn the model       | mouse    | none              |
| zoom                 | `W` `S`  | left stick        |
| wireframe            | `Space`  | lower face button |
| textures             | `T`      | upper face button |
| relief               | `B`      | D-pad up          |
| free the mouse, quit | `Esc`    | Start             |
