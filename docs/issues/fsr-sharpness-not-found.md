---
id: 284
title: FSR sharpness cannot be found or applied, locally and in remote play
status: resolved
created: 2026-12-15
updated: 2026-12-16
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

## Remote play: the host sends the game's size, the guest upscales

Chosen (a): the host streams at the game's own resolution or lower and the guest enlarges it. The
host already worked that way: a hosted game renders at `ScalingSettings::renderSize` of the
guest's screen (`GamePresentation::applyScaling`, `shownOn`), and `HostVideo::fit` caps the capture
to the game's window (`inside(wanted, game_)`), so a 640x360 game is sent at 640x360 or less
whatever the guest's screen. What was missing was the guest's side.

- A remote game's and Streaming's layers declare Upscaling for the guest (`settings::Upscaler`,
  `guestFilterKey`): Linear, AMD FSR (the default), Nearest and Integer; NIS, which only Gamescope
  has, is not offered there and resolves to FSR. Sharpness shows under FSR.
- The guest draws the host's picture as they say (`RemotePicture::scaleAs`, `ui::PictureScaling`):
  Linear or Nearest sampling, Integer in the largest whole step that fits, centred
  (`display::wholeSteps`), FSR's EASU then its RCAS at the game's Sharpness (gpu2d's sharpen pass,
  pin 1125b50). The built-in runner's own filter still wins for runner games.

## Finding the settings

- A game's settings list Resolution and upscaling right after Video, and its row reads what it does
  now (`AMD FSR · sharpness 100%`; the resolution and filter for a game here) rather than a count.
- Quick settings' Game tab over a remote game showed "No game is running"; it and the Guide's Game
  settings now open the game being played, here or over remote play (`ShellApp::gamePlaying`).

Where they are: Guide › Game settings › Resolution and upscaling over a running game; Quick
settings › Game tab (the play icon) › Resolution and upscaling; and a game's page › Settings ›
Resolution and upscaling.

## Shown (2026-12-15, Fedora, hidden host and guest)

A hidden host in a 640x360 headless Gamescope playing an own game (a still, through ffplay), a
hidden 1500x900 guest (`scratch/fsr/filters.py`). The host sent hevc 600x360 (the guest's 5:3 inside
the game's 640x360). The still's lit area and the mean step between neighbouring pixels on the
guest's frame:

| Upscaling | picture on the 1500x900 guest | mean step |
| --- | --- | --- |
| Linear | 1352x848, filling the height | 0.149 |
| Nearest | 1350x844 | 0.194 |
| Integer | 1080x676 at 210,112: twice the host's pixels, centred, black around | 0.220 |
| AMD FSR, Sharpness 0% | 1352x846 | 0.177 |
| AMD FSR, Sharpness 100% | 1352x846 | 0.244 |

Over the running remote game, Quick settings' Game tab and the Guide's Game settings both showed
"Resolution and upscaling — AMD FSR · sharpness 100%" first.

## Shown (2026-12-15, the Ally as guest of Fedora, docked to the TV at 1920x1080)

Baba Is You from Fedora's Steam library, played on the Ally over remote play, Fedora's own layer
for the game set to Resolution 50% for the run (restored after): Fedora rendered and sent hevc
960x540 (`games see a 960 x 540 screen`, `coding 960x540 pictures`), the Ally enlarged it to the
TV's 1920x1080. Its frames with Linear (soft edges on the pixel art), Integer, AMD FSR at 0% and at
100% (hard, haloed edges), and Quick settings' Game tab over the game reading
`Resolution and upscaling — AMD FSR · sharpness 100%` first.

### The 20 frames a second on those frames

The stream meter on the Ally's frames read 20 fps at 27.5 Mbit/s on Baba Is You's splash. That is
neither the game nor a cap of the stream: the meter counts the pictures the guest presented, and the
Ally's desktop was behind its lock screen, where KWin gives openSU's window about 20 frames a second.

- Fedora's capture took 25197 frames in 468 s of the session (54 a second, splash and menus
  included); the guest asked for every frame (`asking for 0 frames a second`) and lost none.
- The Ally's shell loop made 9111 passes in 464 s of that session (19.6 a second). Its passes the
  same day: 60 a second while the desktop was unlocked and the TV on (16:41Z to 16:50Z), about 20
  while locked or with the output off (also seen on Fedora in
  [renders-while-screen-off](renders-while-screen-off.md)).
- Super Metroid on the Ally's own stage under the same lock (18:05Z): Gamescope's capture took 2034
  frames in 34.4 s (59 a second) while the shell's window presented 677 (19.7 a second). An Ally
  host under the lock still captures and sends at the game's rate.

The settings page over the remote game also logged `This game:  is not a resolution` on every
pass: the guest's summary read `scaling.resolution`, which a remote game's settings do not have.
`settings::resolveScaling` reads it only for Gamescope's scaling now.

## Shown (2026-12-16, the tablet, BKY-W09, as guest of Fedora, clean main `cbebb4eb`)

Little Kitty, Big City from Fedora streamed to the tablet, Fedora's own layer for the game at
Resolution 50% for the run (restored after): Fedora coded 1400x920 hevc and the tablet enlarged it
to its 2800x1840 screen. Its frames (`adb exec-out screencap`) with Linear, Integer (exactly twice,
filling the screen, blocky edges), AMD FSR at 0% and at 100% (the hardest edges, with halos), the
same crop of each side by side, and Quick settings' Game tab over the remote game reading
`Resolution and upscaling — AMD FSR · sharpness 100%` first.

## Shown (2026-12-16, Fedora, a hidden run)

Celeste's settings page (`/details/settings Celeste`) led with "Resolution and upscaling — Full size
· Linear"; with the game's Resolution at 50% the row read "1920 x 1080 · Linear", half of
Fedora's 3840 x 2160.

## A local game's FSR sharpness does not reach openSU's window (2026-12-16, Fedora)

Absolute Drift (GOG, native) on the stage in an ordinary run inside a 1920x1080 headless
Gamescope, its Resolution at 50% (`games see a 960 x 540 screen`) and AMD FSR. It was launched
once at Sharpness 0% and once at 100% (`upscaled with fsr, Gamescope sharpness 20`, then `0`).
The title screen's static "PRESS ANY BUTTON" box in openSU's frame read the same both times:
mean step between neighbouring pixels 2.626 and 2.621, largest step 38 in both, the crops alike
by eye.

Cause: openSU shows a stage game through Gamescope's PipeWire capture. In the Gamescope fork,
`paint_pipewire` (src/steamcompmgr.cpp) paints the focused window with `vulkan_screenshot`, a
plain blit, and never sets `useFSRLayer0` or `useNISLayer0`. Only `vulkan_composite`, the
display path, runs FSR's EASU and RCAS passes, and a headless stage has no display. The only other
way FSR reaches a commit, Gamescope's preemptive upscale, needs a FIFO commit. So FSR and its
Sharpness, and NIS, change nothing in what the player sees of a local game. The same capture feeds
remote play, where the guest's own upscaling (above) does the work.

Fixed in the fork (`10d5db2f`, pinned by `cmake/ThirdParty.cmake`): `paint_pipewire` picks layer
0's upscaler with the display path's own `choose_layer0_upscaler` and, when FSR, NIS or SGSR
applies, composites through `vulkan_composite` into the capture's RGB texture, then converts to
NV12; anything else keeps the blit.

## Shown fixed (2026-12-16, Fedora)

The same run with the fixed build (`scratch/fsr284/run.py`): Absolute Drift at 960 x 540 and AMD
FSR on the stage of a 1920x1080 headless Gamescope, launched at Sharpness 0% (`Gamescope sharpness
20`) and 100% (`0`). The same crop of openSU's frame: mean step 2.282 and 2.488, largest step 80
and 110; side by side the 100% letters have hard edges with a dark halo, the 0% ones are soft.
