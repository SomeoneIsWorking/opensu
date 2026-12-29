---
id: 613
title: Guide gestures are not the ones agreed on
status: resolved
symptom: a double tap of quick settings turns the screen off unexpectedly; screens swap on holding Guide, not on its double tap; Start + Select held still opens Guide
state_items: []
tags: [input, handheld]
created: 2026-12-29
updated: 2026-12-29
---

# Guide gestures are not the ones agreed on

Reported 2026-12-29, about 502 and 514 as shipped. What is wanted:

1. Holding Start + Select no longer stands in for Guide anywhere; its chords and hints go too.
2. A double tap of Guide swaps the screens, from a dark screen as well. Holding Guide does nothing by default.
3. A double tap of quick settings does nothing by default. Turning the screen off stays an action to choose and a row of
   the Power menu.

Now playing stays reachable. An installation that saved the old defaults moves to the new ones; what the player picked
stays.

Asked the same day in addition: an action can be set for holding and for double pressing each of the two buttons, and the
four settings have to be easy to find.

Cause: 514 shipped other defaults than these, and put the settings on the strip of the Global chords card.

Fix: `gamepad::GuideStandIn` is gone with the extra Guide + Right chord it needed. The defaults are in `gestureInfos`
(`src/input/shortcuts.cpp`); only what the player changed is ever saved, so an installation on the old ones gets the new
ones. A button whose hold has an action is told as held by `gamepad::ChordGate` when it is let go alone
(`Event::Kind::Held`). The rows are `ShortcutSettings::buttonRows`, on Settings › Devices › Controllers. Now playing is a
row of the Guide menu.
