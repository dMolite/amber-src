# Controls

How to control the two development views of Amber Render. How to start them is
described in the [README](../README.md#running). The key bindings are fixed for
now.

## General

Click into the window to look around with the mouse. `Esc` clears the
selection, else closes the debug overlay or frees the mouse; once none of
these is left, it quits. A gamepad can be used as well.

## Debug bar

`F12` shows and hides a bar at the top. While it is there the mouse is free:
dragging in the scene turns the camera, and a click selects the object below the
mouse.

`Render` opens a menu with the settings of the view and their keys. It stays
open while they are changed; a click beside it or `Esc` closes it. What the
level does not have is grey there. The other buttons each open or close a
window:

| Button        | Window                                                      |
|---------------|-------------------------------------------------------------|
| `Performance` | the frame rate, the times of the frames and V-Sync          |
| `Placements`  | searches the objects of the level by name or class          |
| `Triggers`    | the triggers that fire by themselves, see below             |
| `Sounds`      | what plays in the level and what waits, see below           |
| `Selected`    | the object selected, opens by itself with a new selection   |
| `Hardware`    | the graphics card and the computer                          |
| `Help`        | the keys and the version                                    |

`F12` brings back the windows that were open. They can be moved by their title,
and `cfg/amber_render.ini` keeps their places for the next start.

`Triggers` lists the triggers that fired, the last one first, and those that
notice the player now, in green; `Show All` adds the rest that wait for the
player or the start of the level. `Fired` counts how often each did, `Left` how
often it still can: `always` without a limit, `waits` while other triggers have
to fire first. A click selects the trigger and leaves the camera where it is.
`Fire` is `g_triggers`, and `Start Over` is `resettriggers`, see
[Console](#console).

`Sounds` lists what the triggers play and wait for, speech first, in the order of
its queue. `Time` says where a sound is or when it comes, `Level` how loud it
arrives at the camera, in decibels below its full volume and without `s_volume`;
what waits or is silent here is grey. `by chance` stands for the next sound of a
sequence that is not chosen yet, and `Console` for sounds of `play` and `playat`.
A click selects the trigger. `Stop` ends one sound, and a sequence or conversation
goes on with the next one; `Stop All` is `stopsound`. For 10 seconds the window
also names music that was left out, as other music played.

At the top right, below the bar, stand the frame rate and the average time of a
frame in milliseconds, both of the last second. `cl_showfps 1` in the console
shows them without the bar too. `cl_showloc 1` adds where the camera is below
them, as `x y z` in meters; `getpos` tells it more exactly.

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
| `developer 0\|1`    | hides or shows debug messages and loudspeakers        |
| `saveconfig`        | keeps some variables for the next start, see below    |

In debug builds `developer` always starts with 1, else with 0 or what was
saved. With 1, `r_triggers 1` also shows a loudspeaker at every trigger that
plays sounds; with the bar open, a click on it selects the trigger.

These commands open levels and move through them:

| Line                              | Effect                                                  |
|-----------------------------------|---------------------------------------------------------|
| `maps`                            | lists the levels in the game folder                     |
| `map <name>`                      | opens a level by its name, such as `as`, or its path    |
| `noclip`                          | switches between flying and walking                     |
| `getpos`                          | shows where the camera is, as a line for `setpos`       |
| `setpos <x> <y> <z> [yaw] [pitch]`| puts the camera there, with angles in degrees           |
| `select <name>`                   | selects a placement by its name or a part of it         |
| `goto [name]`                     | flies to a placement, without a name to the selected one|
| `play <sound>`                    | plays a sound of the archives by its name               |
| `playat <sound>`                  | plays it at the selected placement                      |
| `playtrigger`                     | plays the sounds of the selected trigger                |
| `resettriggers`                   | lets the triggers fire as if the level had just begun   |
| `stopsound`                       | stops the sounds that play now                          |
| `outputs`                         | lists the sound outputs                                 |
| `stats`                           | shows the frame rate and the times of the last second   |
| `hardware`                        | shows the graphics card and the computer                |

`goto`, like `Fly There` in the window of the selection, stops where all of the
object is in view. Into the volume of a trigger with a radius above 10 meters
the camera flies instead, to its middle.

If several placements fit the name, typing the line again goes to the next one.

The sound archives (`.tpa`) beside the level are read in the background once it
is open. `play` plays a sound the same everywhere, as the game does with speech.
`playat` lets it come from the placement and get quieter with the distance as
measured in the game. Several sounds can play at once.
While a line is typed, the sounds of the triggers are suggested; others work
too.

Triggers that wait for the player, for the start of the level or for some time fire
by themselves and play their sounds, with the camera as the eyes of the player,
also while it flies. How often each fires comes from the scene file (`.scn`)
beside the level. `g_triggers 0` turns this off and stops the sounds, the texts and
the reverb of the triggers; with `g_triggers 1` the level starts over for them, so
that each can fire again, as with `resettriggers`. With `developer 1` the log names each
trigger that fires. A trigger can also ask whether others have fired. Those that
wait for creatures or objects, or only for other triggers, do not fire yet, and
actions other than sounds, the reverb, texts and hints are left out.

`Play` in the window of the selection, or `playtrigger`, plays the sounds of a
trigger as if it fired, whatever it waits for and however often it already did.
`Stop` beside it ends them, and several triggers can play at once. What they
sound like follows our tests of the game, see
[triggers.md](formats/triggers.md):

- Ambient sounds have no direction. They fade towards the edge of the volume and
  are silent outside; the window tells how loud they are at the camera. One that
  plays only once ends there, unless `s_originalcutoff` is off. A sequence goes on
  after each pause until it is stopped, in its order or by chance.
- Speech and music are equally loud everywhere. Lines of speech follow each other,
  also those of several triggers that fire by themselves.
- Music that fires while other music plays is left out. On request it ends the
  other.
- A sound at an object comes from there, as with `playat`.

Triggers that fire by themselves also set the reverb of the room, at once and with
the values that the game gives to the sound card. Only sounds that come from a place
have it, as in the game, also those of `playat`. `s_reverb 0` turns it off.

Their texts stand at the top of the picture, one after the other for 3 seconds each.
Only the level `be` has some; they name the keys of the original game, not ours.

What is spoken stands at the bottom of the picture, line by line as in the game, also for
sounds from the console. The lines are in the sound archives, so they have the language of
the game. `s_subtitles 0` turns them off.

`F1` shows the hint that a trigger set last. Until it is closed, with `OK`, `Enter`,
`F1` or `Esc`, the level and all sound stand still; then comes the click of the
buttons in the menus. The texts of the hints are in the
program of the game, `trespass.exe`. It is looked for beside the level, in the folder
of `data_path` and in the folders above both; `program_path` in `cfg/amber.toml` names
another one. Only the texts are read, the program is not run.

The volumes in the properties of the trigger count. What was not tested is an
estimate, for example whether a trigger that fires again starts its speech over.

These variables change the view. They hold for all levels until the program
ends. `saveconfig` keeps `r_vsync`, the `cl_` and `s_` variables and
`developer` in `cfg/amber.toml`; the others always start with the normal
picture:

| Variable         | Values                    | Effect                                     |
|------------------|---------------------------|--------------------------------------------|
| `r_style`        | `flat`, `textured`, `colors` | how objects are drawn                   |
| `r_terrain`      | `off`, `surface`, `grid`  | the terrain                                |
| `r_bounds`       | `off`, `box`, `hull`      | bounds of the objects                      |
| `r_wireframe`    | `0`, `1`                  | edges of the objects, grid of the terrain  |
| `r_relief`       | `0`, `1`                  | relief of the textures                     |
| `r_fog`          | `0`, `1`                  | fog                                        |
| `r_sky`          | `0`, `1`                  | clouds                                     |
| `r_hidden`       | `0`, `1`                  | objects the game does not draw             |
| `r_triggers`     | `0`, `1`                  | volumes of the triggers                    |
| `r_vsync`        | `0`, `1`                  | waits for the screen for each picture      |
| `cl_showfps`     | `0`, `1`                  | the frame rate, also without the debug bar |
| `cl_showloc`     | `0`, `1`                  | where the camera is, below the frame rate  |
| `cl_fov`         | 20 to 120                 | vertical field of view in degrees          |
| `cl_speed`       | 1 to 500                  | flying speed in meters per second          |
| `cl_sensitivity` | 0.1 to 10                 | speed of the mouse, times the usual one    |
| `cl_invertmouse` | `0`, `1`                  | moving the mouse up looks down             |
| `g_triggers`     | `0`, `1`                  | triggers fire by themselves                |
| `s_volume`       | 0 to 1                    | volume of everything that plays            |
| `s_output`       | a name from `outputs`     | the sound output, `""` for the default one |
| `s_originalpanning` | `0`, `1`               | left and right as in the original game, for stereo |
| `s_originalcutoff` | `0`, `1`                | ambient sounds that play once end where their trigger ends |
| `s_reverb`       | `0`, `1`                  | reverb of the rooms, for sounds that come from a place |
| `s_subtitles`    | `0`, `1`                  | what is spoken, at the bottom of the picture |

While a line is typed, the names that fit are shown below it. Without any,
the arrow keys bring back earlier lines; an empty line has none.

| Key                   | Effect                                                 |
|-----------------------|--------------------------------------------------------|
| `Tab`                 | completes the word, then goes through the suggestions  |
| `Shift` + `Tab`       | goes through the suggestions backwards                 |
| `↑` `↓`               | choose a suggestion, else earlier lines of the session |
| click on a suggestion | puts it into the line                                  |
| `Page Up` `Page Down` | scrolls the log, as does the mouse wheel               |
| left mouse button     | selects text of the log                                |
| `Ctrl` + `C`          | copies the selected text                               |

## World viewer

Started with `--world` or with `map` in the console. The camera begins, flying,
at the eyes of the player at the start of the level.

| Action                            | Keyboard        | Gamepad            |
|-----------------------------------|-----------------|--------------------|
| move                              | `W` `A` `S` `D` | left stick         |
| look around                       | mouse           | right stick        |
| switch between flying and walking | `V`             | D-pad down         |
| fly up, jump when walking         | `Space`         | lower face button  |
| fly down                          | left `Ctrl`     | right face button  |
| fly faster, run when walking      | left `Shift`    | left shoulder      |
| terrain: off, surface, grid       | `G`             | press left stick   |
| fog and sky together              | `F`             | press right stick  |
| textures or their colors          | `T`             | upper face button  |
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
triggers in translucent magenta, as the sphere or box in which they react, and
in green those that notice the player, with the camera as the eyes. The window
of the selection tells how far the player is from the edge of the volume. What
counts is a point 0.6 below the eyes or, for some triggers, the whole body, see
[triggers.md](formats/triggers.md). Grey surfaces are those whose texture is
missing in the files.

`T` switches between the textures and their colors: every texture is then shown
as one color, and what is transparent in it stays so. It is the color the game
data stores for the texture, or for textures with a relief their average. Parts
without a texture have the color of their material in both. The style "Flat" of
the menu "Render" shows everything in one color instead, without fog, sky and
flat objects on the terrain.

`X` draws the bounds of every shown object. "Box" is the box around its
vertices, along the axes of the model, in yellow. "Hull" is the body the extra
points of the model form in the game data, see [geometry.md](formats/geometry.md),
in red: its edges if they are the corners of a box, else a small cross at every
point. The menu "Render" of the debug bar chooses the bounds too.

"Wireframe" in the menu "Render" draws the edges of all objects onto them, and
the grid of the terrain too while the terrain is shown. Flat objects on the
terrain are part of its surface then and have no edges of their own. For the grid
alone choose the terrain view "Grid".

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
| textures or colors   | `T`      | upper face button |
| relief               | `B`      | D-pad up          |
| free the mouse, quit | `Esc`    | Start             |
