<!-- Title: [area] What the change does, such as "[audio] Add ...".
     The areas are listed in CONTRIBUTING.md. -->

## What changes and why

<!-- What is different after this change, and which problem does it solve?
     One or two sentences are enough for a small change. Add a screenshot if
     something looks different. If there is an issue for it, add "Fixes #42". -->

## How it was tested

<!-- Name the platform and compiler you built with, such as Windows with MSVC.
     Then say what you tried by hand: which program, which level, and what you
     saw or heard. Also say what you could not test. -->

## Source of format knowledge

<!-- Only for changes about the original files, otherwise delete this section.
     How did you find it in your own copy of the game: which files did you
     compare, and how can others verify it? For a public standard format, link
     the source you used. Say so if an AI tool helped to interpret the data. -->

## Checklist

- [ ] The branch is rebased onto `develop`, and this pull request goes there.
- [ ] `python tools/check.py --build` passes without new warnings.
- [ ] New logic and bug fixes in testable code have a test.
- [ ] The change follows the [clean-room rules](https://github.com/dMolite/amber-src/blob/develop/CONTRIBUTING.md#clean-room-rules)
      and contains no original game files or parts of them.
