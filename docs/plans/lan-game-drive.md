---
id: 89
title: Play a paired openSU's Windows game from where it is installed
status: in-progress
created: 2026-11-24
---

# Play a paired openSU's Windows game from where it is installed

Requested 2026-11-24: the tablet and the Mac playing games installed here under Wine, not streamed but as from a network drive that needs no setting up, to make
testing easier: the Mac and the tablet run fedora's installed Windows games under their own Wine, so a
runner change there is checked against real games without copying each one over first. Players get
the same row.

Decided 2026-12-23: the Mac is given up, so the devices are Linux ones and the tablet.

## What it does

A paired openSU's game (GOG and games folders now, Steam through fumarole and Epic after), on its details page, has
**Play from <host>** wherever this device runs Windows games under Wine: the game runs here, on
this device's CPU and GPU, with its files read from the host as Wine asks for them. Nothing is
copied first, and nothing is set up: no share, no mount, no password beyond the pairing.

- Reads come from the host's existing install file service (`/lan/roms/file`, `/lan/roms/chunk` of
  kind `install`, `docs/design/lan.md`), sealed like every LAN request, and are kept in a block
  cache here (`<cache>/lan-drive/<key>`, the key a hash of the host's and the install's ids), so a second
  run reads from disk.
- The game sees a read-only folder. A write inside it (a config or save some games keep beside the
  executable) goes to a layer here (`<data>/lan-drive/<key>/written`), which later reads see first; the game is
  mounted at `<data>/lan-drive/<key>/game`, the same path each time.
  Saves in the Wine prefix are this device's, as for a local game.
- The launch goes through the same runner as a local copy of that game (`wine::prepare`, fumarole
  for Steam), pointed at the mounted folder.
- The host must be reachable while the game runs. A read that fails ends the game with the reason;
  it does not hang Wine.

## One file source, one mount per OS

`lan::InstallDrive` (guest) owns the file tree: the host's file list (`POST /lan/roms/install`),
ranged sealed reads, the block cache, read-ahead along a file being read in order, and the local
write layer. Each OS exposes it as a folder in the way that OS allows without root or setup:

| OS | Exposed as | Needs |
| --- | --- | --- |
| Linux | FUSE (`libfuse3`, `fusermount3`, unprivileged) | the fuse3 package; refused naming it when missing |
| Android | no mounts exist for an app: the FEX syscall layer that runs Wine maps the game folder's path to `InstallDrive` | `windows-games-on-android.md`'s Wine and FEX first |

Only one implementation of the reads, cache and write layer exists (`InstallDrive`); each OS piece only
translates its file system calls to it.

## Order

1. `InstallDrive` with its cache and write layer, tested against a fake host's file service. Built.
2. Linux FUSE (`lan::DriveMount`, `app::LanDrive`), proven with two hidden openSUs: a games-folder
   Windows game installed only on the host, played from the guest under Wine. Built for games that
   start from their folder alone: GOG and games folders.
3. Epic (its launch needs legendary's token for the game) and Steam (fumarole pointed at a mounted
   folder), each through its own runner.
4. Android after `windows-games-on-android.md` runs a local Windows game on the tablet.

## State

Steps 1 and 2 are built. Shown 2026-12-23 with two hidden openSUs on one PC: the guest's details page has Play from
<host>; a Windows game that only the host has ran on the guest under GE-Proton to its first scene; through the mount
the file list and the largest file matched the host's; a file changed, made, renamed or deleted there left the host's
as they were; the folder was gone after the game. With the host quit, a read failed, the game was closed, and the
guest said that the host's files can't be reached.

Not shown: two machines over Wi-Fi, a GOG game, a system without `fusermount3`. Steps 3 and 4 are not started.
