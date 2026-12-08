---
id: 248
title: Minecraft from Painted Wall through Prism Launcher's controller mode
status: in-progress
created: 2026-12-08
---

# Minecraft from Painted Wall through Prism Launcher's controller mode

The player, 2026-12-08 (relayed by the Prism Launcher session, prism-pad): first, a gamepad UI for
Prism Launcher, added to Painted Wall on the Ally and here so games can be started and played
with a controller.

Prism's side lives in the fork `SomeoneIsWorking/PrismLauncher`, installed as the Flatpak
`org.prismlauncher.PrismLauncher` on Fedora and the Ally.

Phase 1: one tile. The Flatpak exports `org.prismlauncher.PrismLauncher.Gamepad.desktop`
("Prism Launcher (Controller)", `Categories=Game;`, Exec `prismlauncher --gamepad`), which the Flatpak
games listing picks up. Prism's own desktop entry is a launcher, not a game, and is not listed
(`library/game_folder.cpp` store clients). Close game ends the scope; Prism exits on SIGTERM within
5 s. With a desktop Prism already open on its data folder, `--gamepad` exits 1 with a reason.

Phase 2: one tile per instance, from `prismlauncher --list-instances` (JSON: id, name, icon path,
last played, running) and `--gamepad --launch <id>`; a Prism library source in Painted Wall reads
it. Waits on Prism's side.

Status: phase 1 shown 2026-12-08 (fork PrismLauncher c1169b3e1, Flatpak d4e794624d25). On Fedora
a hidden run listed "Prism Launcher (Controller)", launched it and Guide › Close game ended the
sandbox (`flatpak ps` empty, `inGame` false). On the Ally the installed app launched it, a pad A
started Minecraft, and Close game ended Prism and Minecraft within 0.5 s. Phase 2 is not started.
