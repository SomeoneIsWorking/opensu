---
id: 646
title: A game tells openSU how it is modded, and openSU installs its mods
status: in-progress
created: 2026-12-30
---

Asked on 2026-12-30: modding becomes part of the SDK ([port-sdk](../design/port-sdk.md), 603). A game describes how its mods work, so
that the player installs them straight from openSU.

## Design

**The game describes its mods in a file**, not only over the socket, so that mods can be installed before its first start and while it
is closed. Its `.desktop` entry names the file, as it names online play; a game of several titles has a description for each.

| It says | For example |
| --- | --- |
| Where mods lie | A folder of the game's own, by title |
| What a mod is | A folder with its own description, or a file of given types (`.zip`, `.o2r`, `.pk3`), and whether an archive is unpacked |
| How it is known | Where its name, version, author, picture and game version stand |
| Where mods are found | The game's page at one or more mod sites, whose downloads openSU can read |
| What it cannot do | Whether the order matters, whether a change needs a restart |

**Over the socket**, a running game with the SDK answers what only it knows: the mods it sees, which are on, their order, and why one
does not load. openSU asks it to turn one on or off and to read its folder again.

**The game stays the owner**, as with its options: which mods are on is kept in its own file, and its own mod menu keeps working. openSU
places, updates and removes only the files of mods it installed, which it keeps a list of. Mods the player put there by hand are shown
and never touched.

**What the player sees:** Mods on the game's page and in the Guide, where the Workshop stands for Steam games, with the same two tabs:
Installed and Browse. A mod file opened with openSU, or picked from a folder, installs as well.

**A mod is somebody else's download.** An archive cannot write outside the mod's folder, its size is checked first, and a mod that holds
program code is said to before it is installed. openSU installs nothing by itself.

## Order

1. The description's format, its reader and its check in `tools/port_check`, with the example port taking one mod.
2. Installing from a file, the Installed tab, on and off.
3. Browse, for the mod sites that let a program list and download without a player's account; which ones do is looked up first.
4. A real game: its agent describes the mods it has.

A game without the SDK can be described by the same file, written for it by somebody else, as long as its mods are only files in a folder.

## Progress

2026-12-30: step 1. The format (`sdk/port/mods.schema.json`), its reader (`src/port/mod_rules.*`), `port_check --mods` and an example
port that takes a mod. openSU does not use any of it yet; the `.desktop` key `X-OpenSU-Mods` comes with step 2.

2026-12-31: step 2. The Mods page from the game's page and the Guide, installing from a picked file or one opened with openSU,
removing, and on, off and order over the socket. 
2026-12-31: step 3. Both Thunderstore and GameBanana list and give downloads without an account or key; mod.io and Nexus need one, and
ModDB has no interface for programs. Browse lists, orders, searches and pages a site, and installs from a mod's page there; shown in
a hidden run with a real mod of each site's list and one installed. A site's mods marked as unfit for all ages, withdrawn or
replaced, and files its scan did not find clean, are left out. Installed mods are compared with the site only on the mod's page.
2026-12-31: X-Men Legends II's mods are archives from the internet that say nothing of themselves, and the port unpacks them itself:
`unpacked` in the description, so that Remove takes the archive and the folder made from it. The description's file may be named from
the home folder (`~/`), since an AppImage's `.desktop` entry cannot hold a player's own path. Left: step 4, that port's file.
