---
id: 557
title: Home's corner prompts stand side by side
status: done
created: 2026-12-25
---

# Home's corner prompts stand side by side

Asked 2026-12-25: the prompts at the bottom left (Search, Flat, Layout) belong next to each other
instead of one above another, and those at the bottom right (Details, Menu) too. Said with it: openSU
has not followed iiSU for a while, so iiSU's stack is no reason to keep one.

## Design

- One layout for every input: a row per corner. A finger's row is a finger's height; a pad's, a mouse's
  and a keyboard's is as tall as one line. Both corners keep the same distance to the edges.
- No room is reserved for a stack any more: the tiles end above one line whatever the page offers.
- Channels' time and date stand beside the dock only where the rows leave them room. Elsewhere, as on a
  phone, the time goes into the top bar's pill, not onto a line of its own over the dock, so the tiles
  keep that height.

Done 2026-12-25: looked at in Home's default and Channels themes at 1280 x 800, 1920 x 1080 (1 and 1.5 px per
dp) and a phone's 2400 x 1080; `home_screen_flow_test` holds both corners to one row.
