# The PSX library on the Ally lists incomplete downloads

Reported 2026-12-03 (ROG Ally): the PSX library on the Ally shows incomplete downloads, probably from scanning
the hidden folder

Status: fixed 2026-12-03.

Cause: 1978 of the 2042 files in the Ally's `~/ROM/PSX CHD` are empty, names a download left
without data; a Switch folder also holds macOS `._` files. `library/rom_systems.cpp:isGameFile`
took any file by its extension. Now a file that is hidden or empty is no game (`holdsData`), in
system folders, game folders and loose files alike.

Shown on the Ally: the library went from 2607 games to 629; Vagrant Story (a real file) is listed,
Ace Combat 2 (empty) is not.

- Painted Wall's PSX shelf on the Ally lists files that are downloads still in progress.
- The player suspects the ROM scan reads a hidden folder in the PSX ROM folder.
