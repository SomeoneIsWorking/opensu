---
id: 216
title: Losing an X connection closes Painted Wall
status: resolved
created: 2026-12-04
updated: 2026-12-04
---

# Losing an X connection closes Painted Wall

Found 2026-12-04 (Fedora desktop), reported by `fitgirl-extract`: "Painted Wall is down:
paintedwall-1796381130.service failed at 14:04:16 local, after a GPU page fault in the
paintedwall process".

## Observed

- 14:04:08 amdgpu page fault (CPG, pasid of paintedwall pid 2115670) while Astro Bot ran in the
  stage beside a second Astro Bot on the desktop; radv in Painted Wall: "The CS has been cancelled
  because the context is lost. This context is innocent."
- 14:04:16 the stage's Gamescope ended (status 134); Painted Wall closed the game and restarted the
  stage, then "XIO: fatal IO error 125 (Operation cancelled) on X server ":2"" and exit 1.
- The next start died the same way on ":0": KDE's Xwayland, its GPU context lost in the reset,
  crashed in `glamor_get_image` under `ProcRenderCreateCursor`; KWin started a new one and the
  start after it ran.

## Cause

Xlib's default IO error handler calls `exit` when a display connection breaks. Painted Wall keeps
X connections to the stage's Xwayland and to the desktop's; a stage that ends, which Painted Wall
already recovers from, takes the whole app down through that handler.

## Expected

A broken X connection to the stage ends that connection and the stage restarts as it does now;
Painted Wall stays up. The GPU fault itself is not Painted Wall's to fix unless the devcoredump
(root-only) says otherwise.

## Fix

Fixed 2026-12-04: `src/session/x_display.*` (`XDisplay`) owns every X connection and replaces
Xlib's exiting handlers: a failed request is logged, a broken connection is logged and its calls
fail. The long-lived owners (`GamescopeWindows`, `RootProperties`, `XTestInput`, `GameKeys`) reopen
through `XReconnecting` once the display is back. The same walk found a second exit: the stage's
window watcher (`stream::GameWindow`) asked X about a Wayland game's xdg window id, which X answers
with BadWindow; it now skips xdg windows (`session::isXdgWindow`).

Shown on fedora: the stage's Gamescope aborted by hand, Painted Wall logged "the X display :2 to
watch Gamescope's windows was lost", restarted the stage, "is back" a second later, and then
launched Final Fantasy Adventure (mGBA, an xdg window): "shows a window", streamed, closed, and
Painted Wall stayed up. mGBA showed a white screen in a decorated window there, not looked into.
