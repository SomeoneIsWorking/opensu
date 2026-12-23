---
id: 30
title: Several things open at once: browse, launch, switch
status: resolved
created: 2026-10-22
updated: 2026-12-23
---

# Several things open at once: browse, launch, switch

Status: open, partly built. Several games run at once, each closed or brought to the front by itself
(plan [concurrent-games](../plans/concurrent-games.md), shown on Fedora 2026-12-16), the library opens
over a running game, and Guide › Now playing lists the open games. Not built: the "In the background"
setting (pause or mute), and the switcher on a double press of Guide.

The player: browsing the library and starting another game while one runs, perhaps with suspending, or a silent minimised game and switching between what is open

Decided:
- While a game runs, Guide opens the full shell (library, search, details), not only the quick menu.
- Launching another game leaves the first one open in the background. What happens to a background
  game is a layered setting, "In the background":
  - Pause (default for ROM games): the runner pauses itself over its control channel (no frames,
    no audio, state kept); a standalone emulator's scope is frozen with the cgroup freezer
    (`systemctl --user freeze`), thawed when it comes back.
  - Keep running, muted (default for Steam and store games, which online play or a launcher's
    watchdog may not survive frozen): its PipeWire streams muted, still drawing.
- A switcher (Guide double-press, and a row in the quick menu) lists the open games and apps with
  their state; picking one brings it in front, thawed or resumed and unmuted.
- Close game closes the one in front; quitting openSU closes them all (each the normal way).
- Owners: the running-game owner becomes a list of open things with one in front; focus follow,
  pad ownership, frame generation and the overlay act on the one in front.

To find out: whether Gamescope keeps a frozen client's last frame or drops its window; memory with
two GPU cores loaded; how Steam treats a second game launch while one runs (it refuses some).

## In the background, and the switcher (2026-12-23)

Built: Game settings › Sound › When another game is in front: Automatic (a ROM game pauses, any
other falls silent), Keeps playing, Silent, Paused (`app::BackgroundGames`). Pausing freezes the
game's whole scope (`launch::freezeGroup`); it is let go when it comes to the front and before it is
closed. While a guest plays here nothing is paused. Guide pressed twice opens Now playing, where a
held game reads Paused. A game on openSU's own runner still runs alone, so it is never behind
another.

Left: two games in one run, the one behind frozen, silent, resumed and closed.

## Shown (2026-12-23)

Fedora, a hidden run of the built openSU with two of the player's own games, each a window and a
tone, read from PipeWire and the scopes' `cgroup.events`: starting the second silenced the first's
stream (`softMute` on) while its scope ran on; set to Paused, the scope read frozen; in front again
it ran, unmuted at its full level, and the other fell silent; frozen again behind, it closed in 3.4
s and the other played on.
