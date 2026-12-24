# Amber Explorer

A tool to look into the files of *Trespasser* (1998): levels, scenes, textures,
models and sounds.\
A project by **Isla Sorna Preservation**, part of
Amber Render, an open-source engine reimplementation for *Trespasser*.

The explorer only reads the files of the game. It never changes them.

## Download

Get the ZIP file from the **Releases** of this project, unpack it into a
folder of its own and start `amber_explorer.exe`.

Each release lists the SHA-256 checksum of its ZIP file. To check a download in
PowerShell:

```powershell
Get-FileHash AmberExplorer-<version>-windows-x64.zip -Algorithm SHA256
```

## Requirements

- Windows 10 or 11, 64-bit
- A graphics card with OpenGL 4.6
- The latest [Microsoft Visual C++ Redistributable (x64)](https://learn.microsoft.com/cpp/windows/latest-supported-vc-redist).
  If the explorer reports a missing `MSVCP140_2.dll` or `VCRUNTIME140.dll`,
  install or update it.
- Your own copy of *Trespasser*. The explorer contains no files of the game.

The explorer writes its settings and log beside the program, so unpack it to a
folder where you may write, not into `C:\Program Files`.

The program is not signed. On the first start, Windows may show "Windows
protected your PC". Choose **More info**, then **Run anyway**.

## Getting started

1. Start `amber_explorer.exe`.
2. Choose **File > Open...** (Ctrl+O) and open a file from the data folder of
   the game:
   - `.grf`: a level with its objects, terrain and textures; the sound archives
     (`.tpa`) in its folder open with it
   - `.scn`: a scene file
   - `.tpa`: an archive with sounds of the game, beside those already open
3. Choose the panels you want under **View**. You can move, dock and stack them
   as you like; **View > Reset Layout** brings back the default arrangement.

You can also give a file on the command line:

```powershell
.\amber_explorer.exe C:\Games\Trespasser\be.grf
```

Under **File > Options...** you can set the game data folder, so that file
dialogs start there, choose the sound archives that open with a level, and
change the audio output, colors and camera.

## Panels

| Panel      | What it shows                                                                 |
|------------|-------------------------------------------------------------------------------|
| Start      | A welcome page with the first steps and an Open button                        |
| Entries    | All entries of the open file as a sortable table, with search and a filter by type; levels also as a tree of their placements |
| Properties | What was read from the selected entry, texture or sound, with links to the entries it refers to and that refer to it |
| Hex        | The bytes of the selected entry as a hex dump, which can be copied            |
| Textures   | The textures of the open level as a table that can be searched and sorted     |
| Texture    | One texture in its colors, as relief or lit through the relief, with zoom     |
| Model      | The model of one object, textured or flat                                     |
| Level      | The whole level with terrain, fog and sky, seen through a flying camera       |
| Sounds     | The sounds of the audio archive, searchable and sortable, with playback       |
| Log        | The messages of the program, with a filter by level                           |

## Controls

**Level panel** (the keys work while the mouse is over the view)

| Input                | Action                           |
|----------------------|----------------------------------|
| Left click           | Select an object                 |
| Drag with the mouse  | Turn the camera                  |
| W A S D              | Fly forward, left, back, right   |
| Q / E                | Fly down / up                    |
| Shift                | Fly faster                       |
| Mouse wheel          | Fly forward and back             |
| F                    | Fly to the selected object       |
| H                    | Show or hide hidden objects      |
| T                    | Show or hide triggers            |

**Model panel**: drag to turn the model, mouse wheel to zoom.

**Everywhere**: Ctrl+O opens a file, Ctrl+W closes it, Ctrl+Q quits.

## Files beside the program

| File                              | Content                                                       |
|-----------------------------------|---------------------------------------------------------------|
| `cfg/amber_explorer.toml`         | The settings, made at the first start and changed by Options  |
| `cfg/amber_explorer.example.toml` | Explains every setting of `amber_explorer.toml`               |
| `cfg/amber_explorer.ini`          | The arrangement of the panels and the recently opened files   |
| `amber_explorer.log`              | The log of the last run                                       |
| `logs/`                           | The logs of the 20 runs before, named by date and time        |
| `soundcache.ae`                   | The names of the sounds, collected from the levels you opened |

Delete `cfg/amber_explorer.ini` to start again with the default layout.

## Reporting problems

Please open an issue on this project and attach `amber_explorer.log`. It
names the OpenGL version of your graphics driver and shows where something
went wrong. Never attach files of the game.

## Clean-room

The formats of the game were analyzed by us, from our own copies of the game.
No leaked source code is used or referenced, and no third-party documentation
of the formats was used. This package contains no original game assets.

## License

Amber Explorer is licensed under the GNU General Public License, version 3 or
later; see `LICENSE.txt` in the ZIP file.

It contains these libraries, which keep their own licenses. Their full license
texts are in `THIRD_PARTY_LICENSES.txt` in the ZIP file.

| Library                                              | License                      |
|------------------------------------------------------|------------------------------|
| [SDL 3](https://libsdl.org) with HIDAPI               | zlib License; HIDAPI under its BSD-style license |
| [OpenAL Soft](https://openal-soft.org)                | LGPL 2.0 or later, parts under their own licenses |
| [Dear ImGui](https://github.com/ocornut/imgui)       | MIT License                  |
| [Jolt Physics](https://github.com/jrouwe/JoltPhysics) | MIT License                 |
| [toml++](https://github.com/marzer/tomlplusplus)     | MIT License                  |
| [stb](https://github.com/nothings/stb)               | MIT License or public domain |

*Trespasser is a trademark of its respective owners. This project is not
affiliated with or endorsed by them.*
