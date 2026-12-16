---
id: 319
title: The input method's panel draws a frame every 16 ms, hidden or unchanged
status: resolved
symptom: opensu-input-method presents about 20 frames a second while its panel is hidden and about 50 while it is shown and nothing changes
state_items: []
tags: [keyboard, input-method, performance]
created: 2026-12-16
updated: 2026-12-16
---

# The input method's panel draws a frame every 16 ms, hidden or unchanged

Found 2026-12-16 while tracing issue 318. `KeyboardPanel::run` woke every 16 ms
(`SDL_WaitEventTimeout`) and painted and presented on every pass. It did so whether the panel was
shown or not, and whether anything on it had changed. The panel is started with KWin and stays
running for the whole session, so idle GPU and CPU work never stopped.

Cause: `src/input_method/keyboard_panel.cpp:KeyboardPanel::run` drew on a timer instead of when
there was something to draw.

Fix: `PanelFrames` (`src/input_method/panel_frames.hpp`) owes a frame only when what the panel shows
changed (a pad button, a tap, a fit to the output, a window size or exposure), and only after the
compositor has shown the last one. `InputMethodLink` asks for a frame callback with each present.
KWin sends none while the panel is hidden, so a hidden panel draws at most the frame it is waiting
on. The loop sleeps in `SDL_WaitEvent`; the link wakes it with a pushed SDL event when the output
changes or a frame is shown. The focused test is `panel_frames`.

Measured in the opensu-os image's nested KWin (`kwin_wayland --virtual`, 1920x1080), counting the
method's `wl_surface.commit` requests with `WAYLAND_DEBUG=client`:

| 10 s window | before | after |
|---|---|---|
| hidden | 196 | 0 |
| shown, idle | 514 | 0 |
| hidden again | 282 | 0 |

After the fix, the first frame is committed 66 ms after the panel fits its output (80 ms before).
Showing the panel draws one frame. In one of six starts the first frame's commit waited 16 s,
until KWin activated the panel, and went out 5 ms after the activation; the panel was hidden all
that time. It did not recur in the other five starts and is unexplained. The loop no longer feeds
the pads' Guide stand-in between events, so a held Guide pair reaches the panel at the next event;
the panel ignores Guide.

Shown on the Ally (2026-12-16 10:08, opensu-os image `3e9cdc64`): at the first activation after
sign-in (KWin's `forceActivate`), the panel is drawn in a screenshot that finished 0.6 s after the
activation call.
