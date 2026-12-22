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

## Check

I Am Fish installed on Fedora from another device's openSU, its progress seen on both, then played.
