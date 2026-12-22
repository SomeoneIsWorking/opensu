---
id: 268
title: A game that stops drawing before the stage's stream connects shows black until it draws again
status: resolved
created: 2026-12-08
updated: 2026-12-22
---

# A game that stops drawing before the stage's stream connects shows black until it draws again

Seen 2026-12-08 on the Ally (found by the prism-pad agent, not the player; Prism's record is its
fork's `docs/issues/0012`): "Prism Launcher (Controller)" launched from openSU showed a black
screen. Prism painted its shelf at 23:21:35.63 and then idled, since it repaints only on input.
openSU logged "shows a window" at 36.032, "Gamescope streams 1920x1080 NV12" at 36.054 and
"Gamescope's stream is streaming" at 36.055, and nothing reached the screen after that. One Right
press on the virtual pad made Prism repaint, and the whole shelf showed at once.

Expected: the stage's current picture shows as soon as its stream starts, whether or not the game
draws again. A game that draws every frame (Minecraft) hides the defect.

Owner to trace: the stage capture, `stream/stage_link_pipewire.cpp`, which shows only frames
Gamescope commits after the stream connects.

## Trace so far

- The Ally's stage runs the Gamescope fork (53baf8b). Its `paint_pipewire` runs on every vblank
  while the stream is streaming, but it skips a frame whose windows have no new commit since the
  last frame it pushed. So the stage sends one frame of an idle window, then nothing until the
  window commits again. A frame lost on the way leaves the picture black until then.
- openSU's link drops a frame whose chunk Gamescope marked `SPA_CHUNK_FLAG_CORRUPTED`, which
  the fork does when the buffer's size is not the texture's. It now logs, as the link closes, how
  many frames it took and how many of those were marked corrupted.
- Fedora, 2026-12-09 01:09, Prism launched from the installed app: 1 frame taken, 0 corrupted,
  and it was drawn (`stage frames per present` total 1). That case was not black. The Ally's
  case has not been reproduced on a build with the counter; next: take the counter there when its
  openSU next starts.
- Ally, 2026-12-09 01:37 (prism-pad's run, Prism Flatpak 578d09b6, openSU 7f9b1f80): the
  shelf showed in full right after the start; at close "took 1502 frames from Gamescope, 0 of them
  marked corrupted and dropped". Not reproduced. That Prism draws its dialogs inside the shelf
  window, so the stage has one toplevel. The 23:21 black screen stays unexplained; the counter
  stays in place for the next time it shows.

## Reported by the player (2026-12-22, Fedora, 0.7.2-421)

Flashback from GOG showed openSU's blank ground instead of the game. Its first window, the 464x406 "Flashback
Configuration" dialog, had drawn once and stood still: a `gamescopectl screenshot` of the stage showed it whole, with its
Play! button, while openSU's presents did not advance. The window came at 01:29:12.359 and the stream was streaming at
01:29:12.680. Enter, sent through `/key`, reached Play! and the game went on. The mGBA session of issue 395 had the same
shape: its log counted 0 frames taken.

## Cause

`src/pipewire.cpp:dispatch_nudge` in the Gamescope fork. A new link renegotiates the stream, which removes the buffers.
The one frame a still window sends was being painted into a removed buffer, and was destroyed with it; nothing asked
for another, as the window had not changed. `src/steamcompmgr.cpp:paint_pipewire` could also paint into a buffer
removed while it waited to be dequeued.

Measured on Fedora 2026-12-22 with `tools/stage_frames.py` (an `xmessage` window, 4 Gamescopes, 6 links each, a new
size asked for in each): the installed fork (0.7.2-421) and 30b92111 gave no picture after the new size on 24 of 24
links, and none at all on 20.

Ruled out: asking for the picture once the stream runs (`pw_stream_trigger_process`), dropped again the same day.

## Fix

The fork moves its picture serial when it destroys such a buffer, and never paints into a removed one, so the current
picture is sent again. The same measurement gives a frame on 24 of 24 links, before and after the new size.

Seen 2026-12-22 on Fedora (0.7.2-465): Flashback's configuration window shows in openSU's window as soon as it
is up, with the Guide and Quick settings over it.
