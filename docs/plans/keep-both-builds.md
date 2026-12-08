---
id: 222
title: Keep a game's Windows and native builds installed and switch between them
status: planned
created: 2026-12-05
---

# Keep a game's Windows and native builds installed and switch between them

Asked 2026-12-05 (Mac, relayed by `dxmt-mac`): perhaps binaries can simply be swapped, keeping
the older ones. fumarole keeps every OS build side by side since 96d96a1 and lists them in
`fumarole installed --json` (Painted Wall reads it since 5bccd42e).

## What exists

- Painted Wall lists one game per app and launches this OS's own build where both are kept, else
  the Windows one, with that build's `--os`.
- The game page's Build row (`choosesBuild`, macOS) only changes which build the next install
  takes: "installs its Windows build next time; uninstall it to switch now". Uninstall removes
  every build (`fumarole uninstall` without `--os`).

## To build

- The library keeps every installed build of a fumarole game, not only the one it launches.
- The Build row switches at once when the picked build is installed: the next launch runs it.
- When the picked build is not installed, the game page offers to install it beside the other
  (`install --os`), which stays.
- Uninstall on the game page removes the build that is picked (`uninstall --os`); the other stays.
- Proof on the Mac through `dxmt-mac`: a game with both builds, switched both ways from the Build
  row, each launch running the picked build.
