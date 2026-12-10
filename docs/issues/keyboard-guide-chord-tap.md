---
id: 138
title: Tapping Shift+Tab shows the chord list instead of the Guide menu
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# Tapping Shift+Tab shows the chord list instead of the Guide menu

Reported 2026-12-01 on the Mac: pressing Shift-Tab on macOS acts as if both were held and shows the
chord display; it should only open on Tab tapped while Shift is held, yet it opens when both are
tapped together. The screenshot shows the "Shift+Tab Hold and press" panel (Quick settings, volume,
Mute, Keyboard, Guide to the game).

Expected: Shift and Tab tapped together open the Guide menu, as tapping Tab with Shift held does.

Cause: `src/input/shortcuts.cpp` `Shortcuts::keyEdges` matched a key's release against the modifiers
still down, so Tab let go with or after Shift released nothing, Guide stayed held and the hold
showed its chords. The modifiers now pick a key's action when it goes down, and its release ends
that action whatever is down by then (`HeldKeys`, kept by `app::ShortcutRouter`).

Shown in a hidden run on fedora: `POST /key shift+tab` (both keys down in one frame, both up in the
next) left `chordHint` "guide" and no Guide menu before; after, the Guide menu opens and a second
tap closes it, with no chord list.
