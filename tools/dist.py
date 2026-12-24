#!/usr/bin/env python3
"""
/*****************************************************************************
 * Copyright (c) 2026 Isla Sorna Preservation
 *
 * File:    dist.py
 * Purpose: Builds a program in its own release folder and packs it with its
 *          files, the license and the licenses of the libraries it contains
 *          into a ZIP file for a release, with its SHA-256 checksum. On
 *          request publishes it as a release of the repository on GitHub.
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 *****************************************************************************/

Usage (from the repository root):
  python tools/dist.py explorer            build and pack the Amber Explorer
  python tools/dist.py explorer --upload   also publish it as a release
  python tools/dist.py explorer --revision a   pack version 0.0.1 as 0.0.1a
  python tools/dist.py explorer --clean    first empty the release build folder
  python tools/dist.py --list              show the packages that can be made

The ZIP file and its checksum are written to build-release/dist. A package is
made only from a working tree without uncommitted changes, so that every
release matches a commit; --allow-dirty makes a test package anyway, which
cannot be uploaded.

--upload publishes the package as a release of the repository on GitHub,
named after the version, with the ZIP file and its checksum as assets and the
notes of --notes <file.md>. GitHub tags the commit the package was made from
as <prefix><version>, such as explorer-v0.0.2; git fetch --tags brings the tag
here. The release is made as a draft and only published once both files are
uploaded, so a failed upload leaves no half release behind. Before building,
the upload checks that the commit is on GitHub and that neither the release
nor the tag exist yet, so every release needs a new version of its program in
CMakeLists.txt. Releases are normally made by the workflow
.github/workflows/release.yml, which runs this script on GitHub.

--revision <letter> packs the same version of the program again, for a
change of the package only, such as its README: the letter is added to the
names of the ZIP file, the release, the package and the tags. The program
itself keeps the version from CMakeLists.txt, which allows only numbers. A
change of the program needs a new version instead.

The upload reads a GitHub token that may write the contents of the
repository from the environment variable GITHUB_TOKEN; it is never written
anywhere. The workflow gets one from GitHub for every run. The repository is
GITHUB_REPOSITORY (owner/name), which GitHub sets in a workflow, otherwise the
one of the remote origin.

A new package is one more entry in PACKAGES. A library it contains needs an
entry in LIBRARIES; its version and address are read from
cmake/Dependencies.cmake, its license texts from the downloaded sources.

Needs Python 3.8 or newer, Git and the build tools of check.py. Only Windows
is packaged for now.
"""
import argparse
import hashlib
import json
import os
import re
import shutil
import sys
import textwrap
import urllib.error
import urllib.parse
import urllib.request
import zipfile

from toolchain import ROOT, build_environment, run, use_safe_output

BUILD_DIR = "build-release"
DIST_DIR = os.path.join(BUILD_DIR, "dist")
PLATFORM = "windows-x64"

CONFIGURE_OPTIONS = [
    "-DCMAKE_BUILD_TYPE=Release",
    "-DAMBER_BUILD_TESTS=OFF",
    "-DAMBER_BUILD_TOOLS=OFF",
    # Always the pinned versions of cmake/Dependencies.cmake, never a library
    # of the system, so the license texts in the package belong to what was
    # built into it.
    "-DFETCHCONTENT_TRY_FIND_PACKAGE_MODE=NEVER",
]

# The libraries that can end up in a program, by their name in
# cmake/Dependencies.cmake. "licenses" are files in the downloaded sources,
# each with a heading for the notices file.
LIBRARIES = {
    "SDL3": {
        "title": "SDL",
        "license": "zlib License",
        "licenses": [
            ("LICENSE.txt", None),
            # SDL3.dll contains HIDAPI for game controllers, which offers a
            # choice of licenses; the package uses its BSD license.
            ("src/hidapi/LICENSE-bsd.txt", "HIDAPI (part of SDL3.dll), used under its BSD-style license"),
        ],
    },
    "imgui": {
        "title": "Dear ImGui",
        "license": "MIT License",
        "licenses": [("LICENSE.txt", None)],
    },
    "JoltPhysics": {
        "title": "Jolt Physics",
        "license": "MIT License",
        "licenses": [("LICENSE", None)],
    },
    "OpenAL": {
        "title": "OpenAL Soft",
        "license": "LGPL 2.0 or later",
        "licenses": [
            ("COPYING", None),
            # Parts of OpenAL32.dll with licenses of their own.
            ("BSD-3Clause", "Parts of OpenAL32.dll under the BSD 3-Clause License"),
            ("LICENSE-pffft", "PFFFT (part of OpenAL32.dll)"),
            ("fmt-11.2.0/LICENSE", "{fmt} (part of OpenAL32.dll)"),
            ("gsl/LICENSE", "Guidelines Support Library (part of OpenAL32.dll)"),
        ],
    },
    "tomlplusplus": {
        "title": "toml++",
        "license": "MIT License",
        "licenses": [("LICENSE", None)],
    },
    "stb": {
        "title": "stb",
        "license": "MIT License or public domain",
        "licenses": [("LICENSE", None)],
    },
}

# What a package holds. "version" is the CMake cache variable with the version
# of the program, set in CMakeLists.txt. "files" are (from, path there, path in
# the package): "build" is the folder of the built programs, "source" the
# repository.
# "tag_prefix" comes before the version in the name of the tag of a release,
# so that the programs, which are released apart, have tags apart.
PACKAGES = {
    "explorer": {
        "title": "Amber Explorer",
        "archive": "AmberExplorer",
        "version": "AMBER_EXPLORER_VERSION",
        "targets": ["amber_explorer"],
        "files": [
            ("build", "amber_explorer.exe", "amber_explorer.exe"),
            ("build", "SDL3.dll", "SDL3.dll"),
            ("build", "OpenAL32.dll", "OpenAL32.dll"),
            ("build", "resources/explorer/amber-explorer.png", "resources/explorer/amber-explorer.png"),
            ("build", "resources/explorer/sound.png", "resources/explorer/sound.png"),
            ("source", "resources/amber_explorer.example.toml", "cfg/amber_explorer.example.toml"),
            ("source", "packaging/explorer/README.md", "README.md"),
            ("source", "LICENSE", "LICENSE.txt"),
        ],
        "libraries": ["SDL3", "OpenAL", "imgui", "JoltPhysics", "tomlplusplus", "stb"],
        "tag_prefix": "explorer-v",
    },
}

NOTICES_FILE = "THIRD_PARTY_LICENSES.txt"
# Anything else in a package could be original game data that slipped in.
PACKAGE_EXTENSIONS = {".exe", ".dll", ".png", ".md", ".txt", ".toml"}

RULE = "-" * 78

GITHUB_API = os.environ.get("GITHUB_API_URL", "https://api.github.com").rstrip("/")


class DistError(Exception):
    pass


def step(title):
    print("== %s" % title, flush=True)


# ---------------------------------------------------------------- steps

def check_working_tree(allow_dirty, upload):
    """The commit the package is made from, short and in full. Refuses
    uncommitted changes."""
    git = shutil.which("git")
    if not git:
        if upload:
            raise DistError("Git was not found on PATH; an upload needs it to check and tag the commit.")
        print("  Git was not found on PATH; the working tree is not checked.")
        return "unknown", ""
    code, output = run([git, "status", "--porcelain"])
    if code != 0:
        raise DistError("git status failed:\n" + output)
    changes = output.splitlines()
    if changes and not allow_dirty:
        raise DistError("The working tree has %d uncommitted changes. Commit them first, or make a test "
                        "package with --allow-dirty." % len(changes))
    code, output = run([git, "rev-parse", "HEAD"])
    full = output.strip() if code == 0 else ""
    commit = full[:7] or "unknown"
    if changes:
        commit += " with uncommitted changes"
    print("  Commit %s" % commit)
    return commit, full


def configure(env, clean):
    folder = os.path.join(ROOT, BUILD_DIR)
    if clean and os.path.isdir(folder):
        print("  Emptying %s" % BUILD_DIR)
        shutil.rmtree(folder)
    cmake = shutil.which("cmake", path=env.get("PATH"))
    if not cmake:
        raise DistError("CMake was not found.")
    command = [cmake, "-S", ".", "-B", BUILD_DIR] + CONFIGURE_OPTIONS
    first = not os.path.isfile(os.path.join(folder, "CMakeCache.txt"))
    if first:
        print("  First configure: the libraries are downloaded, this takes a while.", flush=True)
        if shutil.which("ninja", path=env.get("PATH")):
            command += ["-G", "Ninja"]
    code, output = run(command, env, show=True)
    if code != 0:
        raise DistError("Configuring failed:\n" + "\n".join(output.strip().splitlines()[-20:]))
    return cmake


def package_version(package):
    """The version of the program of the package, as CMake read it from
    CMakeLists.txt."""
    variable = package["version"]
    with open(os.path.join(ROOT, BUILD_DIR, "CMakeCache.txt"), encoding="utf-8", errors="replace") as f:
        match = re.search(r"^%s:\w+=(\S+)$" % re.escape(variable), f.read(), re.M)
    if not match:
        raise DistError("%s is missing in %s/CMakeCache.txt." % (variable, BUILD_DIR))
    return match.group(1)


def build(env, cmake, package):
    print("  Building %s" % ", ".join(package["targets"]), flush=True)
    code, output = run([cmake, "--build", BUILD_DIR, "--config", "Release", "--target"] + package["targets"], env,
                       show=True)
    if code != 0:
        raise DistError("Building failed:\n" + "\n".join(output.strip().splitlines()[-30:]))


def program_folder(package):
    """Where the programs are: the build folder, or its Release folder for the
    generators of Visual Studio."""
    first = package["targets"][0] + ".exe"
    for folder in (BUILD_DIR, os.path.join(BUILD_DIR, "Release")):
        if os.path.isfile(os.path.join(ROOT, folder, first)):
            return os.path.join(ROOT, folder)
    raise DistError("%s was not found in %s." % (first, BUILD_DIR))


def collect(package, stage):
    roots = {"build": program_folder(package), "source": ROOT}
    for origin, path, target in package["files"]:
        source = os.path.join(roots[origin], path)
        if not os.path.isfile(source):
            raise DistError("Missing %s file %s" % (origin, path))
        destination = os.path.join(stage, target)
        os.makedirs(os.path.dirname(destination), exist_ok=True)
        shutil.copyfile(source, destination)
        print("  %s" % target)


def declared_libraries():
    """Address and pinned version of every library in cmake/Dependencies.cmake."""
    with open(os.path.join(ROOT, "cmake", "Dependencies.cmake"), encoding="utf-8") as f:
        text = f.read()
    found = {}
    for match in re.finditer(r"FetchContent_Declare\(\s*(\w+)(.*?)\)", text, re.S):
        name, body = match.groups()
        address = re.search(r"GIT_REPOSITORY\s+(\S+)", body)
        tag = re.search(r"GIT_TAG\s+(\S+)", body)
        if address and tag:
            version = tag.group(1)
            if re.fullmatch(r"[0-9a-f]{40}", version):
                version = "commit " + version[:12]
            found[name] = (re.sub(r"\.git$", "", address.group(1)), version)
    return found


def write_notices(package, version, stage):
    declared = declared_libraries()
    rows = []
    texts = []
    for name in package["libraries"]:
        library = LIBRARIES[name]
        if name not in declared:
            raise DistError("%s is not declared in cmake/Dependencies.cmake." % name)
        address, library_version = declared[name]
        rows.append("  %-14s %-24s %-30s %s" % (library["title"], library_version, library["license"], address))
        source_folder = os.path.join(ROOT, BUILD_DIR, "_deps", name.lower() + "-src")
        for path, heading in library["licenses"]:
            license_file = os.path.join(source_folder, path)
            if not os.path.isfile(license_file):
                raise DistError("The license of %s is missing: %s" % (library["title"], license_file))
            with open(license_file, encoding="utf-8", errors="replace") as f:
                text = f.read().strip()
            title = heading or "%s %s, %s" % (library["title"], library_version, library["license"])
            texts.append("%s\n%s\n%s\n\n%s\n" % (RULE, title, address, text))
        print("  %s %s" % (library["title"], library_version))

    heading = "Third-party software in %s %s" % (package["title"], version)
    introduction = textwrap.fill("%s is licensed under the GNU General Public License, version 3 or later "
                                 "(LICENSE.txt). It contains the following libraries, which keep their own "
                                 "licenses. Their license texts follow below." % package["title"], len(RULE))
    content = "%s\n%s\n\n%s\n\n%s\n\n%s" % (heading, "=" * len(heading), introduction, "\n".join(rows),
                                            "\n".join(texts))
    with open(os.path.join(stage, NOTICES_FILE), "w", encoding="utf-8", newline="\n") as f:
        f.write(content)


def check_package(package, stage):
    expected = {target.replace("/", os.sep) for _, _, target in package["files"]} | {NOTICES_FILE}
    problems = []
    for folder, _, files in os.walk(stage):
        for name in files:
            relative = os.path.relpath(os.path.join(folder, name), stage)
            if relative not in expected:
                problems.append("%s: not part of the package description" % relative)
            if os.path.splitext(name)[1].lower() not in PACKAGE_EXTENSIONS:
                problems.append("%s: unexpected file type" % relative)
    if problems:
        raise DistError("The package holds unexpected files:\n  " + "\n  ".join(problems))
    print("  %d files as described" % len(expected))


def archive(stage, zip_path):
    top = os.path.basename(stage)
    with zipfile.ZipFile(zip_path, "w", zipfile.ZIP_DEFLATED, compresslevel=9) as bundle:
        for folder, folders, files in os.walk(stage):
            folders.sort()
            for name in sorted(files):
                path = os.path.join(folder, name)
                bundle.write(path, os.path.join(top, os.path.relpath(path, stage)).replace(os.sep, "/"))
    print("  %s, %.1f MiB" % (os.path.relpath(zip_path, ROOT), os.path.getsize(zip_path) / (1024 * 1024)))


def write_checksum(zip_path):
    digest = hashlib.sha256()
    with open(zip_path, "rb") as f:
        for block in iter(lambda: f.read(1024 * 1024), b""):
            digest.update(block)
    line = "%s *%s\n" % (digest.hexdigest(), os.path.basename(zip_path))
    with open(zip_path + ".sha256", "w", encoding="ascii", newline="\n") as f:
        f.write(line)
    print("  SHA-256 %s" % digest.hexdigest())
    return digest.hexdigest()


# ---------------------------------------------------------------- release

def repository():
    """owner/name of the repository on GitHub: GITHUB_REPOSITORY in a
    workflow, otherwise read from the address of the remote origin."""
    name = os.environ.get("GITHUB_REPOSITORY", "")
    if name:
        return name
    code, output = run(["git", "remote", "get-url", "origin"])
    match = re.search(r"github\.com[:/]([^/\s]+/[^/\s]+?)(?:\.git)?/?$", output.strip()) if code == 0 else None
    if not match:
        raise DistError("The remote origin is not a repository on GitHub. Set GITHUB_REPOSITORY to owner/name.")
    return match.group(1)


class Release:
    """Publishes one version of a package as a release on GitHub."""

    def __init__(self, package, version):
        """version: the version of the release, with the revision letter."""
        self.version_variable = package["version"]
        self.title = "%s %s" % (package["title"], version)
        self.tag = package["tag_prefix"] + version
        self.token = os.environ.get("GITHUB_TOKEN", "")
        self.repository = repository()
        self.api = "%s/repos/%s" % (GITHUB_API, self.repository)

    def request(self, method, path, data=None, content_type=None, missing=(404,)):
        """Status and decoded JSON answer of the API. path is below the
        repository, or a full address. The statuses in missing are answers,
        other errors raise."""
        address = path if path.startswith("https://") else self.api + path
        request = urllib.request.Request(address, data=data, method=method)
        request.add_header("Authorization", "Bearer " + self.token)
        request.add_header("Accept", "application/vnd.github+json")
        request.add_header("X-GitHub-Api-Version", "2022-11-28")
        request.add_header("User-Agent", "amber-dist")
        if content_type:
            request.add_header("Content-Type", content_type)
        try:
            with urllib.request.urlopen(request, timeout=300) as answer:
                body = answer.read()
                return answer.status, json.loads(body) if body else None
        except urllib.error.HTTPError as error:
            if error.code in missing:
                return error.code, None
            detail = error.read().decode("utf-8", errors="replace").strip()
            if error.code in (401, 403):
                detail = "the token in GITHUB_TOKEN is not valid or may not do this (%s)" % detail
            raise DistError("GitHub answered %d to %s %s: %s" % (error.code, method, path or "/", detail))
        except urllib.error.URLError as error:
            raise DistError("GitHub cannot be reached at %s: %s" % (GITHUB_API, error.reason))

    def check(self, commit):
        """Before building: the token works, the commit is on GitHub, and
        neither the release nor the tag of this version exist."""
        if not self.token:
            raise DistError("Set the environment variable GITHUB_TOKEN to a GitHub token that may write the "
                            "contents of %s." % self.repository)
        status, _ = self.request("GET", "")
        if status == 404:
            raise DistError("The repository %s was not found on GitHub, or the token has no access to it."
                            % self.repository)
        # GitHub answers 422 for a commit it does not know.
        status, _ = self.request("GET", "/commits/" + commit, missing=(404, 422))
        if status != 200:
            raise DistError("The commit %s is not on GitHub. Push it first." % commit[:7])
        status, _ = self.request("GET", "/releases/tags/" + self.tag)
        if status != 404:
            raise DistError("The release %s exists already. Raise %s in CMakeLists.txt, or give another "
                            "--revision." % (self.tag, self.version_variable))
        status, _ = self.request("GET", "/git/ref/tags/" + self.tag)
        if status != 404:
            raise DistError("The tag %s exists already. Raise %s in CMakeLists.txt, or give another "
                            "--revision." % (self.tag, self.version_variable))
        print("  %s will be published in %s as %s" % (self.title, self.repository, self.tag))

    def publish(self, files, checksum, notes, commit):
        """Makes the release as a draft, uploads the files and then publishes
        it, which tags the commit. A draft left by a failed upload is
        deleted again."""
        name = os.path.basename(files[0])
        body = "%s\n\n**SHA-256** of `%s`:\n\n```\n%s\n```\n\nBuilt from commit %s." % (
            notes.strip(), name, checksum, commit)
        release = {
            "tag_name": self.tag,
            "target_commitish": commit,
            "name": self.title,
            "body": body,
            "draft": True,
        }
        _, draft = self.request("POST", "/releases", json.dumps(release).encode("utf-8"), "application/json")
        try:
            upload = draft["upload_url"].split("{")[0]
            for path in files:
                with open(path, "rb") as f:
                    self.request("POST", "%s?name=%s" % (upload, urllib.parse.quote(os.path.basename(path))),
                                 f.read(), "application/octet-stream")
                print("  Uploaded %s" % os.path.basename(path))
            _, published = self.request("PATCH", "/releases/%d" % draft["id"],
                                        json.dumps({"draft": False}).encode("utf-8"), "application/json")
        except DistError:
            try:
                self.request("DELETE", "/releases/%d" % draft["id"])
                print("  The draft of the release was deleted again.")
            except DistError as error:
                print("  The draft of the release could not be deleted: %s" % error)
            raise
        print("  Release %s %s" % (self.tag, (published or {}).get("html_url", "")))


# ---------------------------------------------------------------- main

def read_notes(path, package, version, revision):
    """The notes of the release; a revision also says which version the
    program reports."""
    if path:
        with open(path, encoding="utf-8") as f:
            notes = f.read().strip()
    else:
        notes = "%s %s%s for Windows (64-bit)." % (package["title"], version, revision)
    if revision:
        notes += "\n\nRevision %s of the package; the program reports version %s." % (revision, version)
    return notes


def revision_letter(text):
    if not re.fullmatch(r"[a-z]", text):
        raise argparse.ArgumentTypeError("a revision is one letter from a to z, not '%s'" % text)
    return text


def make_package(name, arguments):
    if os.name != "nt":
        raise DistError("Only Windows is packaged for now.")
    package = PACKAGES[name]
    if arguments.upload and arguments.allow_dirty:
        raise DistError("A package with uncommitted changes cannot be uploaded.")
    if arguments.notes and not os.path.isfile(arguments.notes):
        raise DistError("The notes file %s does not exist." % arguments.notes)

    step("Working tree")
    commit, full_commit = check_working_tree(arguments.allow_dirty, arguments.upload)

    step("Configure")
    env = build_environment()
    cmake = configure(env, arguments.clean)
    version = package_version(package)
    revision = arguments.revision or ""
    print("  %s %s%s" % (package["title"], version, revision))

    release = None
    if arguments.upload:
        step("Release check")
        release = Release(package, version + revision)
        release.check(full_commit)

    step("Build")
    build(env, cmake, package)

    step("Files")
    base = "%s-%s%s" % (package["archive"], version, revision)
    stage = os.path.join(ROOT, DIST_DIR, base)
    if os.path.isdir(stage):
        shutil.rmtree(stage)
    os.makedirs(stage)
    collect(package, stage)

    step("Third-party licenses")
    write_notices(package, version + revision, stage)

    step("Package content")
    check_package(package, stage)

    step("Archive")
    zip_path = os.path.join(ROOT, DIST_DIR, "%s-%s.zip" % (base, PLATFORM))
    archive(stage, zip_path)
    checksum = write_checksum(zip_path)

    if release:
        step("Upload")
        release.publish([zip_path, zip_path + ".sha256"], checksum,
                        read_notes(arguments.notes, package, version, revision), full_commit)
        print("\n%s from commit %s is published as %s." % (release.title, commit, release.tag))
        return
    print("\n%s %s%s from commit %s is ready in %s" % (package["title"], version, revision, commit, DIST_DIR))


def main():
    use_safe_output()
    parser = argparse.ArgumentParser(description="Builds and packs a program of Amber Render for a release.")
    parser.add_argument("package", nargs="?", choices=sorted(PACKAGES), help="the package to make")
    parser.add_argument("--list", action="store_true", help="show the packages")
    parser.add_argument("--clean", action="store_true", help="empty the release build folder first")
    parser.add_argument("--allow-dirty", action="store_true", help="also pack uncommitted changes, for tests")
    parser.add_argument("--upload", action="store_true", help="publish the package as a release on GitHub")
    parser.add_argument("--notes", metavar="FILE", help="Markdown file with the notes of the release")
    parser.add_argument("--revision", metavar="LETTER", type=revision_letter,
                        help="pack the same version again, as <version><letter>")
    arguments = parser.parse_args()

    if arguments.list or not arguments.package:
        for name in sorted(PACKAGES):
            print("  %-12s %s" % (name, PACKAGES[name]["title"]))
        return 0
    try:
        make_package(arguments.package, arguments)
    except DistError as error:
        print("\nFAILED: %s" % error)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
