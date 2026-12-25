---
id: 359
title: A copy from a paired device and a Steam install of the same game run at once
status: resolved
created: 2026-12-19
updated: 2026-12-25
---

# A copy from a paired device and a Steam install of the same game run at once

Reported by the player (2026-12-19, Ally): copying a game from Fedora and installing it through
Steam could both be started for the same game at the same time. One game should have one
install in progress: starting either while the other runs should be refused.

Cause: `Installs::check` (`src/app/installs.cpp`) and `LanRoms::copyHere` (`src/app/lan_roms.cpp`)
each looked only at their own jobs.

Fix: an install, now or when its turn in the queue comes, is refused while a copy of any version of
the title is on its way, and a copy is refused while a store here installs one or has it waiting,
which opens Downloads. Versions are one game by the library's own rule (`library::copiesOf`). The
copy's own take-over (`Installs::adopt`) is not held up. Checked by `update_job` and
`settings_controller`.

Left to show in the product, with a game a paired openSU holds and the account owns: Copy to this
device on its details page (`POST /details/open` `<game id>`), then Install on the same page says it
is being copied; cancel the copy in Downloads, Install, then Copy to this device opens Downloads.

2026-12-23: what is left needs Fedora and a guest running openSU at the same time, on a game Fedora shares and
the account owns; Fedora's openSU was in use.

2026-12-25: shown between two paired hidden openSUs with a stand-in `legendary`, on a game the host has installed and the
guest owns. Install during the copy: "Couldn't install Demo Epic Game. It is being copied from another device." Copy again
opens Downloads. With the copy cancelled there, Install starts; Copy to this device then says the game is already being
installed and opens Downloads.
