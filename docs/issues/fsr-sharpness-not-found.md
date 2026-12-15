---
id: 284
title: FSR sharpness cannot be found or applied, locally and in remote play
status: open
created: 2026-12-15
updated: 2026-12-15
---

# FSR sharpness cannot be found or applied, locally and in remote play

Reported 2026-12-15 (Fedora): playing at a lower render resolution and upscaling, both in a local
game and in remote play, the player could not work out how to apply FSR sharpness. They asked for
the whole resolution and sharpness picture to be looked into.

The setting exists: `scaling.filter` and `scaling.sharpness` (`src/settings/scaling_settings.*`),
written to Gamescope's `GAMESCOPE_FSR_SHARPNESS` by `src/app/game_presentation_gamescope.cpp`.
Not yet reproduced: where the row is offered, whether a change reaches the picture, and what
upscaling a remote guest's picture gets.

The player, 2026-12-15 (Fedora): Fedora drives a 4K TV, yet a game's settings name its Resolution
choices by a size of about 800p, and the stage came up at 1536x864; both should follow the TV's own
3840x2160.

The player, the same day: they do not know whether openSU has game scaling options at all, so
finding them is part of this. For remote play they agree the host streams at the game's resolution
(or lower) and the guest upscales; the guest gets scaling settings of its own: FSR, Sharpness, and
other filters where they fit.
