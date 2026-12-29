---
id: 414
title: Install a game on a paired device from this one
status: in-progress
created: 2026-12-22
---

# Install a game on a paired device from this one

Asked for by the player 2026-12-22: start an install on another device without going to it. The first
one to do is I Am Fish (`steam:1472560`) on Fedora, which is wanted there anyway.

## Design

- **On a game's page**: a game a paired device in reach could install and has not offers "Install on
  <device>", under this device's own Install or Play. With several such devices, one row opens the choice.
- **Games this device does not know** (a tablet or TV with no store of its own): the device's page in
  Devices gets "Install games", its not installed store games as a searchable list, with its covers.
- **The other device does the work**: it queues the install in its own `app::Installs`, as its own
  Install button does, into its own folder for that store. It needs nobody at it: no question there.
- **Who may ask**: a paired device let control games there (`Peer::control`), as closing a game needs.
- **While it runs**: the asking device shows "Installing on <device> · 42%" on the game's page and in
  Downloads, with Cancel; the other device shows it in its own Downloads as any install. Both keep
  going when the asking device leaves; it picks the progress up again when it is back.
- **A licence agreement** (Epic) is asked on the device that asked, not the one installing.
- **When it cannot**: the refusal is the installing device's own sentence (folder, disk space, store
  signed out, already queued).
- **At the end** the game is listed as playable on that device without a reload by hand.

Not part of it: updating or uninstalling remotely, and picking the folder from afar.

## Progress

- Built: the wire (`/lan/installs`, `/lan/install*`), the host's queue side, the asking side, the
  rows on a game's page and in Downloads, Devices › Paired devices with Install games, the licence
  agreement asked where the install was, and the probes `/install/on`, `/install/cancel` and
  `/install/games` ([lan.md](../design/lan.md#installing-on-a-paired-device)).
- Epic's installer never asks for a licence agreement (its plugin has none to show); Steam's does, and
  that one is passed on.
- Shown between hidden openSUs on one machine with a stand-in `legendary` that downloads nothing: the
  row, the question and the choice of two devices, the percent on both sides, Cancel, a refusal in the
  installing device's words, the end told, and the game then listed there as installed. The licence
  question and a device that leaves and comes back are covered by tests only.
- A cover the installing device has not fetched itself yet shows as an icon on the asking one until
  that device next reads its catalog.
- Shown 2026-12-23 between two devices: the tablet (Android, 0.7.2-579) asked Fedora (0.7.2-549) for
  I Am Fish. The percent rose on both, the install ended after 14 minutes, the game counted as installed
  on Fedora without a reload, and the tablet, asleep meanwhile, read it as finished on waking.
- Open: playing it. I Am Fish does not start on Fedora: fumarole's SteamStub shell is refused under umu
  (fumarole issue 16), which starting fumarole's games without umu (375) is to lift.

## Check

I Am Fish installed on Fedora from another device's openSU, its progress seen on both, then played.
