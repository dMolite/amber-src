# Security policy

## Supported versions

Security fixes go into `develop` and reach users with the next release. Only the
latest release of each program and the current state of `develop` are supported;
older versions get no fixes of their own.

## Reporting a vulnerability

Please do not open a public issue or pull request for a vulnerability. Report it
privately on GitHub: open the
[report form](https://github.com/dMolite/amber-src/security/advisories/new), or
choose Security > Report a vulnerability in this repository. Only the
maintainers can read the report.

Please include:

- the version of the program or the commit, and your operating system,
- what an attacker could achieve, and what the user has to do for it,
- the steps to reproduce it, and the output of a debugger or sanitizer if you
  have one.

Do not attach original game files or parts of them. If a damaged file triggers
the problem, describe which bytes you changed, or attach a small script that
builds such a file from scratch.

## What counts as a vulnerability

Amber Render opens files that may come from strangers, such as modified levels.
A file must never be able to do more than fail to load. Examples of
vulnerabilities:

- a prepared game file or settings file that makes a program read or write
  memory out of bounds, or run code,
- a prepared file that makes a program write outside the chosen folder,
- a way to change the published releases or to misuse the workflows of this
  repository.

A program that only closes or hangs on a damaged file has an ordinary bug.
Please open an issue for it, as described in
[CONTRIBUTING.md](CONTRIBUTING.md#reporting-bugs). If you are not sure which of
the two it is, report it privately.

Vulnerabilities in a library such as SDL or OpenAL Soft belong to the project
that develops it. Tell us as well if Amber Render is affected, so that we can
update our copy.

## What happens next

We look into the report, tell you in the same place whether we can confirm it,
and work on a fix there. This is a volunteer project, so we cannot promise fixed
times. Please keep the details private until a fix is released. After that we
publish the vulnerability and name you as the finder, if you want.
