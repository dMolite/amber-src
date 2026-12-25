# Contributing to Amber Render

Thanks for your interest. Amber Render is built by Isla Sorna Preservation.
Everyone who takes part follows the [code of conduct](CODE_OF_CONDUCT.md).

## Clean-room rules

These rules protect the project and are not negotiable.

- Do not use or reference leaked source code of the original game.
- Do not use third-party documentation, tools or code that describe the
  original file formats or game internals.
- Do not use AI tools as a source of knowledge about the original formats or
  game internals. Using them for other work is allowed, see below.
- General, publicly documented standard formats that are not specific to the
  game (for example TGA, BMP, Smacker or Microsoft's SZDD compression) may be
  looked up and used. Name the source in the pull request. Anything about how
  the game itself uses or builds on them still comes from your own analysis.
- Derive format knowledge from your own analysis of your own copy of the game,
  and describe how you found it in the pull request.
- Never commit or attach original game files, extracted assets or parts of them.

### AI tools

AI tools are not banned. You may use them to write or review code, as long as
they are not where knowledge about the original game comes from: an AI model
may repeat information from sources this project excludes. If an AI tool helps
you interpret format data, only use conclusions that you can verify against the
files yourself. You are responsible for everything you submit.

## Building

You need Git, CMake 3.24 or newer and a C++20 compiler. Dependencies are
downloaded during the first configure.

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

This builds the two programs, `amber_render` and `amber_explorer`. The tests
and the command line tools (`amber_extract`, `amber_export_textures`,
`amber_export_obj`, `amber_container_list`, `amber_container_roundtrip`,
`amber_scene_check`) are built only on request:

```sh
cmake --build build --config Release --target amber_tests
cmake --build build --config Release --target amber_tools
```

Supported platforms are Windows and Linux. The CI builds and tests on Windows
with MSVC and on Linux (Ubuntu) with GCC; the programs themselves are only run
on Windows so far. macOS is not supported, as it lacks OpenGL 4.6.

## Tests

The tests use [doctest](https://github.com/doctest/doctest). Build and run them
with:

```sh
cmake --build build --config Release --target amber_tests
ctest --test-dir build --output-on-failure
```

- New logic and bug fixes in testable code (parsers, math, toolkit, core) come
  with a test. Trivial fixes don't need one. UI layout and visual output are
  checked by hand.
- If logic in a UI is worth testing, move it into a lower layer.
- Tests create their own data. Never commit original game files or parts of them.
- Format descriptions of the original files belong in `docs/formats/`.

## Coding standard

- C++20. Code, comments and commit messages are written in English.
- Format with the provided `.clang-format`; `.clang-tidy` checks naming.
- Comment public interfaces and explain *why*, not *what*.
- A member of a struct that initializations may leave out gets a default,
  `{}` if nothing else fits. GCC warns about left-out members without one;
  MSVC does not, so only the Linux build of the CI reports them.

Every source file starts with this header:

```cpp
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    renderer.hpp
 * Purpose: What this file is and what it is used for.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/
```

Files that read original formats add a `Source:` line that points to our own
format description.

### Naming

| Element                         | Style                          | Example               |
|---------------------------------|--------------------------------|-----------------------|
| Functions, methods              | PascalCase                     | `LoadTexture`         |
| Namespaces                      | lowercase                      | `amber`               |
| Files                           | snake_case                     | `frame_timer.cpp`     |
| Class, struct, interface, enum  | prefix `C`, `S`, `I`, `E`      | `CEngine`, `SBinding` |
| Constants, enum values          | UPPER_CASE                     | `TICK_SECONDS`        |

Variables use Hungarian notation:

| Prefix | Meaning                  | Prefix      | Meaning             |
|--------|--------------------------|-------------|---------------------|
| `b`    | bool                     | `p`         | raw pointer         |
| `i`    | signed integer           | `up` / `sp` | unique / shared ptr |
| `u`    | unsigned integer         | `vec`       | std::vector         |
| `fl`   | float                    | `m_`        | class member        |
| `d`    | double                   | `s_`        | static              |
| `sz`   | C string                 | `g_`        | global / file level |
| `str`  | std::string, string_view |             |                     |

Variables of other types need no type prefix.

`g_` is used for every variable at file or namespace level, including those in
anonymous namespaces. `s_` is only for static class members and static local
variables. Only `constexpr` and global constants are UPPER_CASE; a local `const`
variable is named like any other variable.

Use `struct` for plain data with public fields (without `m_`), and `class` for
data with behavior and private members.

## Commits

- A title names the area in brackets and then says in the English imperative
  what the commit does, in about 70 characters with the area:
  `[audio] Add ...`, `[explorer] Fix ...`, `[build] Remove ...`
- One logical change per commit. Add a body if the title is not enough.
- The titles of pull requests follow the same form.

| Area         | What belongs to it                                               |
|--------------|------------------------------------------------------------------|
| `[explorer]` | Amber Explorer                                                   |
| `[render]`   | graphics and shaders                                             |
| `[audio]`    | sound output                                                     |
| `[formats]`  | reading the game files, with their descriptions                  |
| `[toolkit]`  | the toolkit and the command line tools                           |
| `[engine]`   | `engine`, `viewer`, `world`, `input`, `platform`, `core`, `math` |
| `[ui]`       | windows and controls shared by the programs, such as the console |
| `[game]`     | game logic                                                       |
| `[build]`    | CMake, CI, check scripts and packages                            |
| `[docs]`     | readme, contributing and other documents                         |

Choose the area where the change takes effect, not every folder it touches: a new
function in the toolkit made for a window of the explorer is `[explorer]`. Tests
belong to the area of the code they test. If two areas fit equally well, the
commit may be better as two.

## Branches

- `main` holds the released versions. Only `develop` is merged into it, as a
  merge commit, by whoever makes a release.
- `develop` is the shared state of work and the default branch. Changes reach
  it only through pull requests.
- Work happens on a branch of its own, made from `develop`:
  - `fix/<name>` for a bug fix, such as `fix/terrain-seams`,
  - `feature/<name>` for everything else, such as `feature/skeleton-viewer`
    or `feature/update-sdl`.

  The name says in two to four English words what the branch does, in lower
  case with hyphens. With an issue, its number comes first:
  `fix/42-terrain-seams`.

## Pull requests

1. Fork the repository and create a branch from `develop`.
2. Make sure the project builds without new warnings.
3. Before you open the pull request, and again whenever `develop` has moved
   on, rebase your branch onto `develop` instead of merging `develop` into it:

   ```sh
   git fetch origin
   git rebase origin/develop
   git push --force-with-lease
   ```

   On GitHub, the button Update branch does the same with Update with rebase.
4. Open the pull request against `develop` and describe what changed, why, and
   how you tested it.
5. Once it is merged, delete your branch.

Run the local checks before you open the pull request, and state the platform
you built on:

```sh
python tools/check.py --build    # headers, content, format, build, tests
python tools/check.py --tidy     # additionally clang-tidy
python tools/check.py --fix      # apply clang-format
```

They need Python 3.8 or newer and Git. The CI on GitHub runs the same checks
for every pull request and every push to `develop` and `main`. First come the
static checks and, for a pull request, clang-tidy, on Windows with MSVC. When
they pass, the build and the tests follow on Windows with MSVC and on Linux
with GCC. The CI uses `--strict`, so a check whose tool is missing counts as
failed there instead of being skipped.

## Releases

A program is released from `main` under Actions > Release > Run workflow.
Raise its version in `CMakeLists.txt` first. The workflow builds and packs it
with `tools/dist.py` and publishes the ZIP file and its checksum as a release
of this repository, tagged as `explorer-v<version>` for the Amber Explorer.
`python tools/dist.py explorer` makes the same package locally, without
publishing it.

## Reporting bugs

Report vulnerabilities privately instead, as described in
[SECURITY.md](SECURITY.md).

Open an issue with your operating system, GPU, driver version, steps to
reproduce and the log file next to the executable, `amber.log` or
`amber_explorer.log`. If the problem happened in an earlier run, its log is in
`logs/`, named by date and time. The log contains folder paths, so check it
before you attach it.

## License

Contributions are licensed under GPL-3.0-or-later. By submitting one you
confirm that you wrote it yourself or may license it this way.
