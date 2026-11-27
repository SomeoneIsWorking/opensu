# A games folder's `.desktop` lists as its file name, not the game it starts

Status: open.

Reported by the player (2026-11-27, Fedora): the PSX revamped games on Fedora show their
.desktop files as entries; the entries should take the .desktop contents instead, and
the library here needs reorganizing, since they are listed as tomba_port and should
read like Tomba Revamped Collection.

Expected: a `.desktop` in a games folder lists under the `Name` it gives, with its `Icon`, and
starts its `Exec`, so the PSX revamped ports read as their titles ("Tomba Revamped Collection"), not
`tomba_port`.
