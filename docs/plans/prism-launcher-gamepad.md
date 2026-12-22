---
id: 248
title: Minecraft from openSU through Prism Launcher's controller mode
status: done
created: 2026-12-08
updated: 2026-12-22
---

# Minecraft from openSU through Prism Launcher's controller mode

The player, 2026-12-08 (relayed by the Prism Launcher session, prism-pad): first a gamepad interface
for Prism Launcher, added to openSU on the Ally and on Fedora, so games can be started and played
with a controller.

Prism's side lives in the fork `SomeoneIsWorking/PrismLauncher`, installed as the Flatpak
`org.prismlauncher.PrismLauncher` on Fedora and the Ally.

Phase 1: one tile. The Flatpak exports `org.prismlauncher.PrismLauncher.Gamepad.desktop`
("Prism Launcher (Controller)", `Categories=Game;`, Exec `prismlauncher --gamepad`), which the Flatpak
games listing picks up. Prism's own desktop entry is a launcher, not a game, and is not listed
(`library/game_folder.cpp` store clients). Close game ends the scope; Prism exits on SIGTERM within
5 s. With a desktop Prism already open on its data folder, `--gamepad` exits 1 with a reason.

Phase 2: one tile per instance, from `prismlauncher --list-instances` (JSON: id, name, icon path,
last played, running) and `--gamepad --launch <id>`; a Prism library source in openSU reads
it. Waits on Prism's side.

Status: done, as the one tile of phase 1; phase 2 was built and taken back.

Phase 1 shown 2026-12-08 (fork PrismLauncher c1169b3e1, Flatpak d4e794624d25). On Fedora
a hidden run listed "Prism Launcher (Controller)", launched it and Guide › Close game ended the
sandbox (`flatpak ps` empty, `inGame` false). On the Ally the installed app launched it, a pad A
started Minecraft, and Close game ended Prism and Minecraft within 0.5 s.

Phase 2 built 2026-12-08 (fork PrismLauncher 981184519, Flatpak 60bb7635e6a5): `library/prism_instances`
runs the controller entry's command with `--list-instances` in place of `--gamepad` on each library
listing and gives each instance a game of its own, named and pictured as Prism shows it, started by
the controller entry with `--launch <id>`; its id comes from the entry and the instance id, so it
stays the same across listings. The "Prism Launcher (Controller)" tile stays, for Prism's own shelf.
Shown on Fedora in a hidden run: "Better MC" listed with its icon, its tile launched Prism on that
instance (Prism applied Fabric and fetched its libraries), and Close game ended it (`flatpak ps`
empty). On the Ally (prism-pad's run, Prism ee00acc02): the "Minecraft" tile
(`own:folder-d7f43d35843d82db`) started `--gamepad --launch Minecraft`, Minecraft 1.21.7 booted, and
Controllable played it in a world from openSU's virtual pad. Save and Quit, then Quit Game,
brought back Prism's shelf, and quitting Prism ended the tile ("Minecraft is over", `inGame` false).
Not yet played by the player.

Phase 2 taken back. The player, 2026-12-08 (Fedora, relayed by the fedora session): the individual
Minecraft instances should leave openSU's library. Only the "Prism Launcher (Controller)" tile
stays; the per-instance tiles go at their source, `library/prism_instances`.
Removed 2026-12-08: `library/prism_instances` is gone and the library no longer runs
`--list-instances`; nothing in openSU passes Prism `--list-instances` or `--launch` now.
