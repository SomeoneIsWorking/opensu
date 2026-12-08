---
id: 155
title: Holding Start and Select is no Guide to the game in front
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# Holding Start and Select is no Guide to the game in front

Reported 2026-12-02 (ROG Ally, Bazzite, the Ally's Guide button not answering): with the Guide
button broken, psxport's RmlUi menu cannot open, and holding Start and Select then pressing Y
did not work either.

Status: fixed 2026-12-02 (`src/gamepad/guide_stand_in.*`, fed ahead of each pad's chord gate).

psxport opens its RmlUi menu on the pad's Guide (`runtime/ui/rmlui_overlay.cpp`, SDL's
`SDL_GAMEPAD_BUTTON_GUIDE`), read from the pad it is given. The Start and Select stand-in
(then `input::GuideStandIn`, plans/pad-guide-chord.md) added its Guide only to the shell's own events in
`ShellApp::handlePads`, so the game never saw a Guide press.

2026-12-02, the user: the chord menu lists Guide + Y as Guide pass-through, and even if it worked
the problem stays in general; psxport needs another button for its menu,
such as Start + Select or R3 + L3. The stand-in's Guide is fed ahead of each pad's chord gate, so
holding Start and Select then Y plays Guide + Y (Guide pass-through) as Guide does. A menu button of
psxport's own is psxport's change, sent to the psxport agent 2026-12-02.

The stand-in also pressed Guide the moment the hold was reached and kept it down until Start or
Select was let go, so a hold past the chord gate's hold delay ended as a long hold and no Guide
menu opened (`gamepad/guide_stand_in.cpp:GuideStandIn::feed`). Now letting go after the hold is a
Guide tap, and a press during it presses Guide just before it.

Proof (2026-12-02, Fedora, Super Metroid in the built-in runner, a uinput test pad): Start and
Select held 1.3 s and let go open the Guide menu; held 1 s, then Y, put `BTN_MODE` 1 then 0 on
the game's virtual pad and leave the Guide menu shut.

On the ROG Ally's install (2510e99e), over Spyro Classic Collection: Start and Select held 1 s,
then Y, opened psxport's RmlUi menu, and Painted Wall's Guide menu stayed shut.
