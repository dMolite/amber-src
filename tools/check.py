#!/usr/bin/env python3
"""
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    check.py
 * Purpose: The checks to run before pushing. The CI on GitHub runs the same
 *          checks for every pull request (.github/workflows/ci.yml).
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

Usage (from the repository root):
  python tools/check.py            file headers, formatting, repository content,
                                   OpenGL only in src/render, OpenAL only in
                                   src/audio, layers of src
  python tools/check.py --build    also build, report own warnings, run tests
  python tools/check.py --tidy     also run clang-tidy (slow, implies --build)
  python tools/check.py --fix      apply clang-format before checking
  python tools/check.py --strict   count a skipped check as failed, as the CI does
  python tools/check.py --only build
                                   run one part: static, build, tests or tidy;
                                   the CI runs each part as a step of its own

Needs Python 3.8 or newer and Git. A missing optional tool skips its check.
On Windows the tools shipped with Visual Studio are found automatically.
"""
import argparse
import glob
import os
import re
import shutil
import sys
from concurrent.futures import ThreadPoolExecutor

from toolchain import ROOT, build_environment, find_tool, run, use_safe_output

BUILD_DIR = "build-debug"
# The programs of a normal build and the targets built only on request.
BUILD_TARGETS = ["amber_render", "amber_explorer", "amber_tools", "amber_tests"]
# Writes the generated headers that clang-tidy needs, without compiling.
GENERATED_TARGET = "amber_generated"
# Folders with our own sources.
SOURCE_FOLDERS = ("src", "tests", "tools")

CPP_EXTENSIONS = {".cpp", ".hpp", ".h", ".inl"}
# Shaders, embedded into the programs by cmake/EmbedShaders.cmake.
SHADER_EXTENSIONS = {".vert", ".frag"}
HEADER_EXTENSIONS = CPP_EXTENSIONS | SHADER_EXTENSIONS | {".py", ".cmake"}
HEADER_LINES = 20

# Everything that may be committed. Anything else could be original game data.
ALLOWED_NAMES = {"CMakeLists.txt", "LICENSE", ".clang-format", ".clang-tidy", ".editorconfig",
                 ".gitattributes", ".gitignore"}
ALLOWED_EXTENSIONS = HEADER_EXTENSIONS | {".md"}
# Binary and image files and example settings are only expected in these
# folders.
ASSET_EXTENSIONS = {".svg", ".png", ".ico", ".toml"}
ASSET_FOLDERS = ("images/", "resources/")
# The workflows of the CI on GitHub, with a file header like the sources.
WORKFLOW_FOLDER = ".github/workflows/"
WORKFLOW_EXTENSION = ".yml"
# The forms for new issues on GitHub, without a file header.
ISSUE_FORM_FOLDER = ".github/ISSUE_TEMPLATE/"
ISSUE_FORM_EXTENSION = ".yml"
MAX_FILE_BYTES = 1024 * 1024

# OpenGL is used only inside src/render; everything else goes through its
# classes, so that the renderer stays the one place that knows the graphics
# interface.
OPENGL_FOLDER = "src/render/"
OPENGL_PATTERN = re.compile(r"\bgl::|\bGL_[A-Z0-9_]+|\bGL(?:u?int|enum|sizei|float|boolean|bitfield|char)\b"
                            r"|\bSDL_GL_|SDL_opengl|ImGui_ImplOpenGL3|imgui_impl_opengl3|render/gl/")

# OpenAL likewise only inside src/audio.
OPENAL_FOLDER = "src/audio/"
OPENAL_PATTERN = re.compile(r"<AL/|\bALC?_[A-Z0-9_]+|\balc?[A-Z]\w*\(|\bALC?(?:u?int|enum|sizei|float|boolean|char)\b"
                            r"|audio/openal\.hpp")

# Which folders of src a folder may include from, so that the layers of the
# engine stay apart. core is the lowest; audio plays sounds; platform wraps SDL
# and holds the sound output; world holds the level data without OpenGL and
# SDL, which the renderer, the game and the tools share; render draws it;
# viewer holds the development views of the engine on top of both; engine puts
# them all together for amber_render. Folders not listed are not checked.
LAYER_INCLUDES = {
    "core": {"core", "formats", "toolkit"},
    "audio": {"core", "math", "audio"},
    "platform": {"core", "formats", "toolkit", "audio", "platform"},
    "world": {"core", "math", "formats", "toolkit", "world"},
    "render": {"core", "math", "formats", "toolkit", "world", "render"},
    "viewer": {"core", "math", "formats", "toolkit", "world", "render", "input", "game", "viewer"},
}
# Libraries a layer must not use itself.
LAYER_FORBIDDEN = {
    "world": re.compile(r"<SDL3/"),
}
INCLUDE_PATTERN = re.compile(r'^\s*#\s*include\s*"([A-Za-z0-9_]+)/')

PASSED = "passed"
FAILED = "FAILED"
SKIPPED = "skipped"


# ---------------------------------------------------------------- files

def repository_files():
    """Tracked files plus new ones that are not ignored, with forward slashes."""
    git = shutil.which("git")
    if not git:
        sys.exit("Git was not found on PATH.")
    code, output = run([git, "-c", "core.quotepath=false", "ls-files", "--cached", "--others",
                        "--exclude-standard"])
    if code != 0:
        sys.exit("git ls-files failed:\n" + output)
    # Files deleted but not yet staged are still listed.
    return sorted({f for f in output.splitlines() if os.path.isfile(os.path.join(ROOT, f))})


def is_workflow(name):
    return name.startswith(WORKFLOW_FOLDER) and name.endswith(WORKFLOW_EXTENSION)


# ---------------------------------------------------------------- checks

def check_headers(files):
    problems = []
    for name in files:
        base = os.path.basename(name)
        if (os.path.splitext(base)[1] not in HEADER_EXTENSIONS and base != "CMakeLists.txt"
                and not is_workflow(name)):
            continue
        with open(os.path.join(ROOT, name), encoding="utf-8", errors="replace") as f:
            head = "".join(f.readline() for _ in range(HEADER_LINES))

        missing = []
        if "Copyright (c)" not in head:
            missing.append("copyright")
        if "SPDX-License-Identifier: GPL-3.0-or-later" not in head:
            missing.append("SPDX line")
        if "Purpose:" not in head:
            missing.append("Purpose")
        file_line = re.search(r"File:\s+(\S+)", head)
        if not file_line:
            missing.append("File")
        elif file_line.group(1) != base:
            missing.append("File says '%s'" % file_line.group(1))
        if missing:
            problems.append("%s: %s" % (name, ", ".join(missing)))
    return (FAILED if problems else PASSED), problems


def check_content(files):
    problems = []
    for name in files:
        base = os.path.basename(name)
        extension = os.path.splitext(base)[1].lower()
        allowed = (base in ALLOWED_NAMES or extension in ALLOWED_EXTENSIONS
                   or (extension in ASSET_EXTENSIONS and name.startswith(ASSET_FOLDERS))
                   or is_workflow(name)
                   or (extension == ISSUE_FORM_EXTENSION and name.startswith(ISSUE_FORM_FOLDER)))
        if not allowed:
            problems.append("%s: unexpected file type or location" % name)
        size = os.path.getsize(os.path.join(ROOT, name))
        if size > MAX_FILE_BYTES:
            problems.append("%s: %d KiB is larger than expected" % (name, size // 1024))
    return (FAILED if problems else PASSED), problems


def check_library(files, pattern, home):
    """Finds what pattern matches in source files outside the folder home."""
    problems = []
    for name in files:
        if (os.path.splitext(name)[1] not in CPP_EXTENSIONS or name.startswith(home)
                or not name.startswith(tuple(folder + "/" for folder in SOURCE_FOLDERS))):
            continue
        with open(os.path.join(ROOT, name), encoding="utf-8", errors="replace") as f:
            for number, line in enumerate(f, 1):
                found = pattern.search(line)
                if found:
                    problems.append("%s:%d: '%s' outside %s" % (name, number, found.group(0), home))
    return (FAILED if problems else PASSED), problems


def check_layers(files):
    problems = []
    for name in files:
        parts = name.split("/")
        if os.path.splitext(name)[1] not in CPP_EXTENSIONS or len(parts) < 3 or parts[0] != "src":
            continue
        layer = parts[1]
        allowed = LAYER_INCLUDES.get(layer)
        if allowed is None:
            continue
        forbidden = LAYER_FORBIDDEN.get(layer)
        with open(os.path.join(ROOT, name), encoding="utf-8", errors="replace") as f:
            for number, line in enumerate(f, 1):
                found = INCLUDE_PATTERN.match(line)
                if found and found.group(1) not in allowed:
                    problems.append("%s:%d: src/%s must not include %s/" % (name, number, layer, found.group(1)))
                if forbidden and line.lstrip().startswith("#") and forbidden.search(line):
                    problems.append("%s:%d: src/%s must not use %s" % (name, number, layer, line.strip()))
    return (FAILED if problems else PASSED), problems


def check_format(files, fix):
    tool = find_tool("clang-format")
    if not tool:
        return SKIPPED, ["clang-format not found"]
    problems = []
    for name in files:
        if os.path.splitext(name)[1] not in CPP_EXTENSIONS:
            continue
        if fix:
            code, output = run([tool, "-i", "--style=file", name])
        else:
            code, output = run([tool, "--dry-run", "--Werror", "--style=file", name])
        if code != 0:
            lines = re.findall(r":(\d+):\d+: (?:error|warning):", output)
            detail = "lines " + ", ".join(sorted(set(lines), key=int)) if lines else output.strip()
            problems.append("%s: %s" % (name, detail))
    if problems:
        problems.append("Run 'python tools/check.py --fix' to format.")
    return (FAILED if problems else PASSED), problems


def configure(cmake, env):
    """Configures BUILD_DIR as a debug build, unless it is configured already.
    Returns the code and output of CMake."""
    if os.path.isfile(os.path.join(ROOT, BUILD_DIR, "CMakeCache.txt")):
        return 0, ""
    command = [cmake, "-S", ".", "-B", BUILD_DIR, "-DCMAKE_BUILD_TYPE=Debug"]
    if shutil.which("ninja", path=env.get("PATH")):
        command += ["-G", "Ninja"]
    return run(command, env, show=True)


def check_build():
    env = build_environment()
    cmake = shutil.which("cmake", path=env.get("PATH"))
    if not cmake:
        return SKIPPED, ["cmake not found"]

    code, output = configure(cmake, env)
    if code != 0:
        return FAILED, output.strip().splitlines()[-20:]

    # Recompile our own sources, otherwise an incremental build hides warnings.
    # The dependencies stay built.
    for pattern in ("CMakeFiles/amber_*.dir", "tests/CMakeFiles/amber_*.dir"):
        for folder in glob.glob(os.path.join(ROOT, BUILD_DIR, pattern)):
            shutil.rmtree(folder, ignore_errors=True)
    # The folders also hold generated build files, so let CMake restore them.
    code, output = run([cmake, "-S", ".", "-B", BUILD_DIR], env)
    if code != 0:
        return FAILED, output.strip().splitlines()[-20:]
    code, output = run([cmake, "--build", BUILD_DIR, "--config", "Debug", "--target"] + BUILD_TARGETS, env,
                       show=True)

    own = [os.path.join(ROOT, folder, "").replace("\\", "/").lower() for folder in SOURCE_FOLDERS]
    findings = []
    for line in output.splitlines():
        normalized = line.replace("\\", "/").lower()
        if any(p in normalized for p in own) and re.search(r"(warning|error)( [a-z]+\d+)?:", normalized):
            findings.append(line.strip())
    findings = list(dict.fromkeys(findings))

    if code != 0:
        return FAILED, findings or output.strip().splitlines()[-20:]
    return (FAILED if findings else PASSED), findings


def check_tests():
    env = build_environment()
    ctest = shutil.which("ctest", path=env.get("PATH"))
    if not ctest:
        return SKIPPED, ["ctest not found"]
    code, output = run([ctest, "--test-dir", BUILD_DIR, "--build-config", "Debug", "--output-on-failure",
                        "--no-tests=error"], env)
    if code != 0:
        return FAILED, output.strip().splitlines()[-40:]
    return PASSED, []


def tidy_file(tool, env, name):
    """Runs clang-tidy on one source file and returns its findings."""
    code, output = run([tool, "-p", BUILD_DIR, "--quiet", name], env)
    found = [line.strip() for line in output.splitlines() if re.search(r":\d+:\d+: (warning|error):", line)]
    if code != 0 and not found:
        found = ["%s: clang-tidy failed with code %d" % (name, code)]
    return found


def check_tidy(files):
    tool = find_tool("clang-tidy")
    if not tool:
        return SKIPPED, ["clang-tidy not found"]

    # clang-tidy needs the compile commands, the headers of the dependencies,
    # which configuring provides, and our generated headers, but no build.
    env = build_environment()
    cmake = shutil.which("cmake", path=env.get("PATH"))
    if not cmake:
        return SKIPPED, ["cmake not found"]
    code, output = configure(cmake, env)
    if code != 0:
        return FAILED, output.strip().splitlines()[-20:]
    code, output = run([cmake, "--build", BUILD_DIR, "--config", "Debug", "--target", GENERATED_TARGET], env,
                       show=True)
    if code != 0:
        return FAILED, output.strip().splitlines()[-20:]
    commands = os.path.join(ROOT, BUILD_DIR, "compile_commands.json")
    if not os.path.isfile(commands):
        return SKIPPED, ["no compile_commands.json in " + BUILD_DIR]

    # The test macros of doctest produce findings we cannot act on.
    names = [name for name in files if name.startswith(("src/", "tools/")) and name.endswith(".cpp")]
    # Every file is a clang-tidy process of its own, so one thread for each
    # core keeps all cores busy. map returns the results in the order of the
    # files, so the output is the same as one file after the other.
    findings = []
    with ThreadPoolExecutor(max_workers=os.cpu_count() or 1) as pool:
        for name, found in zip(names, pool.map(lambda name: tidy_file(tool, env, name), names)):
            print("  clang-tidy %s" % name, flush=True)
            findings += found
    # Headers are reported once for every source file that includes them.
    findings = list(dict.fromkeys(findings))
    return (FAILED if findings else PASSED), findings


# ---------------------------------------------------------------- main

def main():
    use_safe_output()
    parser = argparse.ArgumentParser(description="Local checks for Amber Render.")
    parser.add_argument("--build", action="store_true", help="build, report own warnings and run tests")
    parser.add_argument("--tidy", action="store_true", help="run clang-tidy, implies --build")
    parser.add_argument("--fix", action="store_true", help="apply clang-format")
    parser.add_argument("--strict", action="store_true", help="count a skipped check as failed")
    parser.add_argument("--only", choices=("static", "build", "tests", "tidy"),
                        help="run only this part of the checks; tests need a finished build")
    arguments = parser.parse_args()

    files = repository_files()
    parts = {"static": [("File headers", lambda: check_headers(files)),
                        ("Repository content", lambda: check_content(files)),
                        ("OpenGL in src/render", lambda: check_library(files, OPENGL_PATTERN, OPENGL_FOLDER)),
                        ("OpenAL in src/audio", lambda: check_library(files, OPENAL_PATTERN, OPENAL_FOLDER)),
                        ("Layers", lambda: check_layers(files)),
                        ("Formatting", lambda: check_format(files, arguments.fix))],
             "build": [("Build", check_build)],
             "tests": [("Tests", check_tests)],
             "tidy": [("clang-tidy", lambda: check_tidy(files))]}
    if arguments.only:
        checks = parts[arguments.only]
    else:
        checks = parts["static"]
        if arguments.build or arguments.tidy:
            checks = checks + parts["build"] + parts["tests"]
        if arguments.tidy:
            checks = checks + parts["tidy"]

    results = []
    for title, check in checks:
        print("== %s" % title, flush=True)
        status, messages = check()
        # Without --strict a missing tool is fine on a computer that lacks it;
        # the CI has every tool, so there it means the check did not run.
        if status == SKIPPED and arguments.strict:
            status = FAILED
        for message in messages:
            print("  " + message)
        results.append((title, status))

    print("\nSummary")
    for title, status in results:
        print("  %-20s %s" % (title, status))
    return 1 if any(status == FAILED for _, status in results) else 0


if __name__ == "__main__":
    sys.exit(main())
