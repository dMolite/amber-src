<p align="center">
  <img src="images/logo.svg" alt="Amber Render logo" width="160">
</p>

<h1 align="center">Amber Render</h1>

<p align="center">
  An open-source engine reimplementation for <i>Trespasser</i> (1998).<br>
  A project by <b>Isla Sorna Preservation</b>.
</p>

<p align="center">
  <img alt="License: GPL-3.0" src="https://img.shields.io/badge/license-GPL--3.0-blue">
  <img alt="C++20" src="https://img.shields.io/badge/C%2B%2B-20-00599C">
  <img alt="OpenGL 4.6" src="https://img.shields.io/badge/OpenGL-4.6-5586A4">
  <img alt="Status: pre-alpha" src="https://img.shields.io/badge/status-pre--alpha-orange">
</p>

## What is this?

Amber Render aims to run *Trespasser* on modern systems with an engine written completely from scratch.\
Amber preserves what is trapped inside it for millions of years.\
This project follows the same idea: keep the game intact so it can be
experienced again.

## Clean-room

- No leaked source code is used or referenced.
- No third-party file-format documentation is used. Formats are analysed by us
  and documented by us.
- This repository contains no original game assets. You need your own copy of
  the game.

## Technology

[SDL3](https://libsdl.org), OpenGL 4.6, [OpenAL Soft](https://openal-soft.org),
[Jolt Physics](https://github.com/jrouwe/JoltPhysics),
[toml++](https://github.com/marzer/tomlplusplus),
[stb_image_write](https://github.com/nothings/stb) and
[Dear ImGui](https://github.com/ocornut/imgui), which draws the explorer and the
console and debug bar of the engine. Built with C++20 and CMake.
Dependencies are fetched at configure time and are not part of this repository.

## Project structure

The code is built in layers, and each one uses only those below it. What reads
the game files needs no window and no graphics card, so the engine, the explorer
and the command line tools share it.

```mermaid
flowchart TD
    render["<b>amber_render</b><br>the engine as a program"] --> engine
    explorer["<b>Amber Explorer</b><br>browses the game files"] --> engine
    tools["<b>Command line tools</b><br>list, extract, export"] --> toolkit
    engine["<b>Engine</b><br>window, input, picture, sound"] --> toolkit
    toolkit["<b>Toolkit</b><br>opens levels with their textures and sounds"] --> formats
    formats["<b>Formats</b><br>reads the file formats"] --> files[("Your copy<br>of the game")]
```

| Layer    | Folder in `src`     | What it does                                                 |
|----------|---------------------|--------------------------------------------------------------|
| Engine   | `engine`            | main loop, console commands and debug bar                    |
|          | `viewer`            | the views of a whole level and of single models              |
|          | `ui`                | windows and controls with Dear ImGui                         |
|          | `render`            | draws the picture, the only folder with OpenGL               |
|          | `audio`             | plays sounds, the only folder with OpenAL                    |
|          | `game`              | movement of the player                                       |
|          | `world`             | a level in memory: objects, terrain and camera               |
|          | `input`, `platform` | keyboard, mouse and gamepad; window and paths by SDL3        |
|          | `core`              | log, settings, console and time                              |
| Toolkit  | `toolkit`           | finds and lists what belongs to a level, writes PNG files    |
| Formats  | `formats`           | the file formats, described in [docs/formats](docs/formats)  |
|          | `math`              | vectors and matrices                                         |

The explorer and the command line tools are in `tools`, the tests in `tests`.

## Status

Pre-alpha. Nothing is playable yet.

## Building

Windows and Linux are supported. See [CONTRIBUTING.md](CONTRIBUTING.md) for
build instructions and the project rules.

## Running

Amber Render needs the files of your own copy of the game. After building, the
program is `build/amber_render` (`amber_render.exe` on Windows; with the Visual
Studio generator it is in `build/Release/`).

```sh
amber_render [--view|--world <level.grf> [object]]
```

| Arguments                      | What it shows                           |
|--------------------------------|-----------------------------------------|
| none                           | an empty window, for the console        |
| `--view <level.grf> [object]`  | the models of a level, one at a time    |
| `--world <level.grf> [object]` | a whole level, flying or walking        |

`object` is part of a model name, the case does not matter. The model viewer
starts with that model, the world viewer places the camera at it; without it,
the camera begins where the player does.

Examples in PowerShell, with the game files in `C:\Games\Trespasser`:

```powershell
.\build\amber_render.exe --view C:\Games\Trespasser\be.grf crate
.\build\amber_render.exe --world C:\Games\Trespasser\be.grf
.\build\amber_render.exe --world C:\Games\Trespasser\be.grf chair
```

The first start creates `cfg/amber.toml` next to the program;
`cfg/amber.example.toml` explains every setting. The Amber Explorer has its own
file, `cfg/amber_explorer.toml`. With the game folder set, the file name is
enough:

```toml
[game]
data_path = 'C:\Games\Trespasser'
```

```powershell
.\build\amber_render.exe --world be.grf
```

Without arguments, `F2` opens the console: `maps` lists the levels in the game
folder and `map be` opens one of them.

The textures are read from the files beside the level file. The log is written to
`amber.log` next to the program; the logs of the 20 runs before are kept in
`logs/`, named by date and time.

### Controls

See [docs/controls.md](docs/controls.md). Walking is an early version, see
[docs/player.md](docs/player.md).

## License

GPL-3.0. See [LICENSE](LICENSE).

*Trespasser is a trademark of its respective owners. This project is not
affiliated with or endorsed by them.*
