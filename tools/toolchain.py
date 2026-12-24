#!/usr/bin/env python3
"""
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    toolchain.py
 * Purpose: Finds the build tools for the scripts in tools/: CMake, Ninja and
 *          the compiler, on Windows also inside a Visual Studio installation,
 *          runs commands from the repository root and keeps the output of the
 *          scripts printable.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/
"""
import glob
import os
import platform
import shutil
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def visual_studio_paths(pattern):
    """Paths below any Visual Studio installation, newest version first."""
    found = []
    for variable in ("ProgramFiles", "ProgramFiles(x86)"):
        base = os.environ.get(variable)
        if base:
            found += glob.glob(os.path.join(base, "Microsoft Visual Studio", "*", "*", pattern))
    return sorted(found, reverse=True)


def find_tool(name):
    path = shutil.which(name)
    if path or os.name != "nt":
        return path
    arch = "ARM64" if platform.machine().upper() == "ARM64" else "x64"
    matches = visual_studio_paths(os.path.join("VC", "Tools", "Llvm", arch, "bin", name + ".exe"))
    return matches[0] if matches else None


def build_environment():
    """Environment for building. On Windows loads the MSVC variables if needed."""
    env = dict(os.environ)
    if os.name != "nt" or (shutil.which("cl") and shutil.which("cmake")):
        return env

    scripts = visual_studio_paths(os.path.join("VC", "Auxiliary", "Build", "vcvars64.bat"))
    if not scripts:
        return env
    # Run the batch file and take over the variables it leaves behind.
    result = subprocess.run('"%s" >nul 2>nul && set' % scripts[0], shell=True, capture_output=True)
    for line in result.stdout.decode("mbcs", errors="replace").splitlines():
        key, separator, value = line.partition("=")
        if separator and key:
            env[key.upper()] = value

    studio = os.path.normpath(os.path.join(scripts[0], "..", "..", "..", ".."))
    cmake = os.path.join(studio, "Common7", "IDE", "CommonExtensions", "Microsoft", "CMake")
    extra = [os.path.join(cmake, "CMake", "bin"), os.path.join(cmake, "Ninja")]
    # Tools already on PATH keep priority, so the user's own versions win.
    env["PATH"] = os.pathsep.join([env.get("PATH", "")] + extra)
    return env


def use_safe_output():
    """Prints characters the console cannot show as replacements instead of
    failing. The Windows console and redirected output use the code page of
    the system, while the output of the tools may hold any character."""
    for stream in (sys.stdout, sys.stderr):
        stream.reconfigure(errors="replace")


def run(command, env=None, show=False):
    """Runs a command and returns its code and output. With show, every line is
    also printed as soon as it arrives, for commands that take long."""
    lines = []
    with subprocess.Popen(command, cwd=ROOT, env=env, stdout=subprocess.PIPE, stderr=subprocess.STDOUT) as process:
        for data in process.stdout:
            line = data.decode("utf-8", errors="replace")
            lines.append(line)
            if show:
                print("  " + line.rstrip(), flush=True)
    return process.returncode, "".join(lines)
