---
id: 177
title: The PSX library on the Ally lists incomplete downloads
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# The PSX library on the Ally lists incomplete downloads

Reported 2026-12-03 (ROG Ally): the PSX library on the Ally lists incomplete downloads, probably from
scanning the hidden folder there.

Status: fixed 2026-12-03 (again).

Cause: 1978 of the 2042 files in the Ally's `~/ROM/PSX CHD` are empty, names a download left
without data; a Switch folder also holds macOS `._` files. `library/rom_systems.cpp:isGameFile`
took any file by its extension. Now a file that is hidden or empty is no game (`holdsData`), in
system folders, game folders and loose files alike.

Shown on the Ally: the library went from 2607 games to 629; Vagrant Story (a real file) is listed,
Ace Combat 2 (empty) is not.

- openSU's PSX shelf on the Ally lists files that are downloads still in progress.
- The player suspects the ROM scan reads a hidden folder in the PSX ROM folder.

2026-12-03 (ROG Ally): "You can also skip known incomplete torrent download folders like I think
qbit uses .incomplete ?"

Still listed after the fix: 17 files in `~/ROM/PSX CHD` with their full size but most of it not
written yet (Mega Man 8: 254 MB long, 11 MB on disk), which qBittorrent on the Ally is still
downloading into place (no temporary folder or `.!qB` names in its settings).

qBittorrent has no `.incomplete` (its source: an optional `.!qB` suffix, which no ROM extension
matches, and an optional `temp` folder under the save path); the Ally uses neither, and its
qBittorrent no longer lists these files, so no client record names them. What they share is holes:
`library/rom_tree.cpp:FileTree::node` marks a file with one (`RomNode::unwritten`, `SEEK_HOLE`), and
`rom_systems.cpp:holdsData` takes no compressed image (CHD, CSO, ZSO, RVZ, WIA, GCZ, zip, 7z, PBP,
NSZ, XCZ) that has one, since such a file written whole never does. A plain image (ISO, BIN) with
holes stays listed, as a sparse-aware copy can make them. This covers a download in any folder,
temporary or not, while it runs.

Shown on the Ally: 629 games to 612; Mega Man 8 and Mega Man X3 are gone, Vagrant Story and Tomba!
stay.
