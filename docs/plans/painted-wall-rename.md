# Less iiSU, and a new name: Painted Wall

Asked 2026-12-01 (fedora session): "I also wanna put less emphasis on openSU being an iiSU clone in
the repo because it's really not a clone atp and probably rename it, I was thinking of
"Painted Wall"".

## Less iiSU

- The README, goals and guides describe the shell on its own terms. iiSU stays named where it is a
  credit or a reference the work is checked against (`docs/reference/iisu/`, `docs/prior-art.md`),
  not as what the project is.
- The default theme is described by its own look, not as iiSU's.
- Code comments that measure a layout against iiSU keep the reference where it is the source of a
  number, and drop it where it only says "like iiSU".

## The name

- "Painted Wall" replaces "openSU" as the product's name: window title, tray, desktop entries,
  AppImage, Windows and macOS app names, Android's app label, README, docs and release names.
- Then the identifiers: executable, data and settings folders (moved once on first start),
  `OPENSU_*` environment variables, the control channel's names, the C++ namespace, the GitHub
  repository (GitHub keeps redirecting the old URL), and `docs/` paths.
- Android's application id `io.github.someoneisworking.opensu` stays: changing it makes a new
  app that installed copies cannot update to.

## State

- 2026-12-01: the user chose the full rename, visible name first, then the identifiers.
