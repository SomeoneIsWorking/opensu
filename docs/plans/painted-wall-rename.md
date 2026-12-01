# Less iiSU, and a new name: Painted Wall

Asked 2026-12-01 (fedora session): "I also wanna put less emphasis on openSU being an iiSU clone in
the repo because it's really not a clone atp and probably rename it, I was thinking of
"Painted Wall"".

## Less iiSU

- The README, goals and guides describe the shell on its own terms. iiSU stays named where it is a
  credit or a reference the work is checked against (`docs/reference/iisu/`, `docs/prior-art.md`),
  not as what the project is.
- The default theme is described by its own look, not as iiSU's.
- 2026-12-01 (fedora session): "We can say like initially inspired by iiSU or something". The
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
  - The dependency layer (`cmake/ThirdParty.cmake`, `cmake/thirdparty/`, `cmake/toolchains/`, the
    build image's `Containerfile`, `opensu-thirdparty`, the `opensu-build` images): their bytes
    key the prebuilt dependency prefix and image, so renaming them alone rebuilds every dependency
    and fetches each from GitHub again. They take the name at their next pin change, which rebuilds
    them anyway.
  - Records that quote the player keep the words as said.

