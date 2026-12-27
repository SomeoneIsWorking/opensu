---
id: 583
title: Zuma's Revenge is squished in openSU's window, its cursor is off and stops short, and it freezes on the Mac
status: resolved
symptom: the picture is squished, the cursor is misaligned and can't go further right and is clipped, and the game often freezes
state_items: []
tags: [macos, wine]
created: 2026-12-26
updated: 2026-12-27
---

# Zuma's Revenge is squished in openSU's window, its cursor is off and stops short, and it freezes on the Mac

Reported 2026-12-26 on the Mac (M2 MacBook Air) with two pictures, on the runner with 580's two fixes put in:

- The game's picture looks squished in openSU's window, with black bars at its sides.
- It freezes often. An openSU build ran on every core at the time (load average 50), so that has to be told apart.
- The cursor isn't where the game takes it to be.
- The cursor can't go further right than about two thirds of the picture, and is drawn cut off there.

openSU's window is 1280x769, and the game's first window was 1470x956, the size of the display.

## Cause

The picture and the cursor are one fault, in the runner (geproton-mac issue 18). openSU starts the Wine session ahead of the
game, so Wine stored the Mac's display, 1470x956. The switch to openSU's display then failed on a Wine bug and the game's window fell back to
1024x768 with a 1470x956 picture squeezed into it. Fixed in the Wine fork, `95dbd3b` and `51b42ee`.

Hidden runs of the game on a local build, 2026-12-26, started as openSU starts it with a 1280x769 screen: window and picture are both
1280x769 from start to finish, clicks land on the menu's buttons, and the aim reaches every side of level 1.

The freezes didn't show there: 80 to 100 frames a second through 25 s of level 1, with one second at 43 as the level began. The user's
session shared the Mac with an openSU build on every core. Waits for a check in openSU with nothing else running.

Reported 2026-12-26 on the Mac, on openSU 259e0d6f3 and the runner with the display fix: the picture still freezes at regular
intervals. The game seems to play on underneath, so the showing of it is the suspect, not the game.
Reported in the same session: the frog doesn't turn after the mouse either.

## The frog and the freezes

Both are in the runner (geproton-mac issue 19). Wine passed a mouse move on only with the next click; fixed in the Wine fork, `e02c1e0`,
and shown in a hidden run. The picture came from the game's hidden window, which reports no frame as shown; Metal games now draw to a
layer that openSU's window shows directly (`1f91ea0`), and their frames are reported shown. Put into the Mac's installed runner on
2026-12-26. Whether the freezes are gone waits for a game played in openSU.

Reported 2026-12-26 on the Mac, playing in openSU with both fixes in: the freezes are gone. Two things are left:

- The mouse moves unevenly, in small jumps.
- After level 2's score, a plain blue screen shows with a frog-shaped, white-edged hole over the frog and the sand (picture). It may be a fault or the
  game's own change of level.

## The uneven mouse

`ShellApp::run` in `src/app/shell_app.cpp` slept up to a screen refresh between passes, and a mouse move waits in Cocoa's queue until the
main thread takes it, so the moves reached the game in bunches, up to 17 ms late. The loop now waits in Cocoa while a game in
openSU's window has the input (`awaitCocoaInput`) and hands on each move as it comes. The `cocoa_input_wait` test posts events 8 ms apart
to its own queue: half are taken within 2 ms. How it feels in the game waits for a run in openSU.

## The blue screen

A fault in the runner's Direct3D 9 (geproton-mac issue 20), found 2026-12-26 in a hidden run with shortened levels. The new level opens
as a frog-shaped hole in the score screen. DXMT gave the game's shader 0,0 for every point of the score screen, so one corner pixel of blue sky
filled the display. Fixed in the DXMT fork, `ca7df2d`: the same run shows the hole opening over the score screen. The fix is in
the release `wine-arm64-1f91ea0-fex-829c048`, installed on the Mac 2026-12-27, where the same hidden run passes. 

## The mouse, played

Reported 2026-12-27 on the Mac: better, but not perfectly smooth, which may be the game itself. The user then asked
for the frames to be fixed before any frame generation.

The Direct3D 9 part never waited for the display: 100 frames a second were drawn on a 60 Hz display and an uneven share of them shown. Fixed in the
runner (geproton-mac issue 21): 60 frames a second, all shown. What is left is Zuma's own: it updates 100 times a second, so
each frame moves the pointer and the balls by one step or two. With the game's own pointer switched off (`CustomCursors=0` in its registry
settings) openSU shows the Mac's pointer instead, which doesn't depend on the game's frames.

That runner changes only its DXMT, so its release name carries that commit too (`wine-arm64-<wine>-fex-<fex>-dxmt-<dxmt>`), which openSU accepts
and shows since 2026-12-27, as the user asked. An older openSU doesn't list it.

Reported 2026-12-27 on the Mac, playing on that runner: the mouse is smooth now.
