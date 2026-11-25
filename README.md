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

Amber Render aims to run *Trespasser* on modern systems with an engine written
completely from scratch. Amber preserves what is trapped inside it for millions
of years. This project follows the same idea: keep the game intact so it can be
experienced again.

## Clean-room

- No leaked source code is used, read, or referenced.
- No third-party file-format documentation is used. Formats are analysed by us
  and documented by us.
- This repository contains no original game assets. You need your own copy of
  the game.

## Technology

[SDL3](https://libsdl.org), OpenGL 4.6, [Jolt Physics](https://github.com/jrouwe/JoltPhysics),
[toml++](https://github.com/marzer/tomlplusplus) and
[stb_truetype](https://github.com/nothings/stb). Built with C++20 and CMake.
Dependencies are fetched at configure time and are not part of this repository.

## Status

Pre-alpha. Nothing is playable yet.

## Building

Windows and Linux are supported. See [CONTRIBUTING.md](CONTRIBUTING.md) for
build instructions and the project rules.

## License

GPL-3.0. See [LICENSE](LICENSE).

*Trespasser is a trademark of its respective owners. This project is not
affiliated with or endorsed by them.*
