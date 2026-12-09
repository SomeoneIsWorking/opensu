---
id: 136
title: Less iiSU, and the name in one place
status: open
created: 2026-12-01
updated: 2026-12-09
---

# Less iiSU, and the name in one place

Asked 2026-12-01 (fedora session): the repo should stress less that openSU is an iiSU clone,
since it no longer is one, and it should probably be renamed, perhaps
to Painted Wall.

## Less iiSU

- The README, goals and guides describe the shell on its own terms. iiSU stays named where it is a
  credit or a reference the work is checked against (`docs/reference/iisu/`, `docs/prior-art.md`),
  not as what the project is.
- The default theme is described by its own look. 2026-12-03: its name is "iiSU", the look it was made to resemble (issues/iisu-theme-named-glass.md).
- 2026-12-01 (fedora session): the README can say it was initially inspired by iiSU. The
  README's opening says Painted Wall was first inspired by iiSU.
- Code comments that measure a layout against iiSU keep the reference where it is the source of a
  number, and drop it where it only says "like iiSU".

## The name

- "Painted Wall" replaces "openSU" as the product's name: window title, tray, desktop entries,
  AppImage, Windows and macOS app names, Android's app label, README, docs and release names.
- Then the identifiers: executable, data and settings folders (moved once on first start),
  `PAINTEDWALL_*` environment variables, the control channel's names, the C++ namespace, the GitHub
  repository (GitHub keeps redirecting the old URL), and `docs/` paths.
- Android's application id `io.github.someoneisworking.opensu` stays: changing it makes a new
  app that installed copies cannot update to.

## State

- 2026-12-01: the user chose the full rename, visible name first, then the identifiers.
- 2026-12-01: renamed throughout: the name, `paintedwall` (executable, folders, namespace, targets),
  `PAINTEDWALL_*`, the wire names (`_paintedwall._tcp`, `X-PaintedWall-*`, the LAN's signing
  labels, the online lobby), the Lua global `paintedwall`, the default interface theme (Glass) and
  paged Home (Pages). An older install's folders move into the new ones on first start
  (`config/locations`), keyring items move to the new schema the first time each is read, and the
  older spellings of the frame generator, the box art key and resume files still read. The root
  installers remove what they placed under the old names; the login session and ring lights need
  installing again from the app. Older Painted Walls (openSU) and these no longer see each other on
  the LAN or pair.
- Kept, with why:
  - Android's application id and Java package `io.github.someoneisworking.opensu` (above).
  - The virtual pad's device name `opensu virtual pad`: it makes the SDL GUID Steam and the
    emulators know the pad by.
  - The save share's folder and bundle header `opensu-saves`: shares already hold them.
  - Records that quote the player keep the words as said.
- 2026-12-01: the dependency layer took the name too (`PAINTEDWALL_*` pins, `PaintedWall*` packages,
  `paintedwall-thirdparty`, the `paintedwall-build` images, the macOS triplet), in the change that
  fetches each pinned source once into a shared cache, which rebuilt every prefix anyway.
- 2026-12-01: `--help` answers before the folder move and the log, so it changes nothing on disk.

## Back to openSU

The player, 2026-12-09 (Ally): asked about "xopal" (x cross-platform, op open source, a all,
l launcher) and "Polywall?", then since it keeps being called openSU, the name may as well go back to openSU.

Then, 2026-12-09: none of the names work. The rename back was stopped before it was
committed and the tree put back; the name stays Painted Wall until the player picks one.

2026-12-09, the player: the code name can be opensu, as it came first, and the display name is a
single variable that is easy to change, set to openSU for now. Every identifier goes back to `opensu`;
the name shown to the player is one variable, openSU for now.

- 2026-12-09: the code name is `opensu` again everywhere Painted Wall had renamed it (executable,
  folders, namespace, targets, `OPENSU_*`, wire names, the Lua global, the dependency layer). The
  shown name was `display-name.txt` at the repository root: CMake defines `OPENSU_DISPLAY_NAME` from
  it for the C++ strings and the desktop entry, and `tools.package` reads it for the macOS bundle,
  the Windows installer, Android's label (Gradle's `app_name`) and the release file names. Folders,
  keyring items, the box art key, resume files and the frame generator's spelling from the Painted
  Wall builds still read and move as above; the folder names follow the code name, not the shown
  one, so changing the shown name moves nothing on disk. The ring lights and the login session
  need installing again from the app; Painted Wall builds and these do not see each other on the
  LAN.

2026-12-09 (fedora session), asked whether the OS repo (painted-wall-os) takes the rename too, with
its shown name from `display-name.txt`: "Sure, I don't think we need display-name.txt, you can make
it a const".
- 2026-12-09: the shown name is the constant `set(OPENSU_DISPLAY_NAME "openSU")` in the top-level
  `CMakeLists.txt` instead of a file; `tools.package` reads that line for the packages.
