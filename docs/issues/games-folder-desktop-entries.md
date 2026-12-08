---
id: 113
title: A games folder's `.desktop` lists as its file name, not the game it starts
status: resolved
created: 2026-11-27
updated: 2026-11-27
---

# A games folder's `.desktop` lists as its file name, not the game it starts

Reported by the player (2026-11-27, Fedora): the PSX revamped games on Fedora show their
.desktop files as entries; the entries should take the .desktop contents instead, and
the library here needs reorganizing, since they are listed as tomba_port and should
read like Tomba Revamped Collection.

Expected: a `.desktop` in a games folder lists under the `Name` it gives, with its `Icon`, and
starts its `Exec`, so the PSX revamped ports read as their titles ("Tomba Revamped Collection"), not
`tomba_port`.

Seen (2026-11-27):

- Fedora: `~/Games/Projects/dev.someoneisworking.tomba.desktop` lists as "Tomba! Classic Collection",
  but its details page's File is the `.desktop` itself, not the program it runs.
- Ally: `~/Games/tomba2_port/` lists as `tomba2_port`, a subfolder game running its `play.sh`; the
  `.desktop` in `~/.local/share/applications` that runs that same `play.sh` and names it "Tomba!
  Classic Collection" (with its icon and box art) is never matched to it. The same for every
  `*_port` folder there.

Fixed (2026-11-27): a `.desktop`'s game is the program its `Exec` runs, past `env` and its
assignments (`game_folder.cpp:programOf`, `desktopEntry`); the `.desktop` itself only when that is
no file. A found game that one of the player's entries in `~/.local/share/applications` runs (its
program, or another in its folder) takes that entry's program, name, icon, box art and command
(`own_games.cpp:Provider::list`). On the Ally, searching "_port" finds nothing; "revamped" lists
"C-12: Final Resistance Revamped", "Crash Bash Revamped" and the rest with their box art, and
"Tomba! Classic Collection" is there.
