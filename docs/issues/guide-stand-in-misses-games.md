# Holding Start and Select is no Guide to the game in front

Reported 2026-12-02 (ROG Ally, Bazzite, the Ally's Guide button not answering): with the Guide
button broken, psxport's RmlUi menu cannot open, and holding Start and Select then pressing Y
did not work either.

Status: open.

psxport opens its RmlUi menu on the pad's Guide (`runtime/ui/rmlui_overlay.cpp`, SDL's
`SDL_GAMEPAD_BUTTON_GUIDE`), read from the pad it is given. The Start and Select stand-in
(`input::GuideStandIn`, plans/pad-guide-chord.md) adds its Guide only to the shell's own events in
`ShellApp::handlePads`, so the game never sees a Guide press.

2026-12-02, the user: the chord menu lists Guide + Y as Guide pass-through, and even if it worked
the problem stays in general; psxport needs another button for its menu,
such as Start + Select or R3 + L3. The stand-in's Guide is fed ahead of each pad's chord gate, so
holding Start and Select then Y plays Guide + Y (Guide pass-through) as Guide does. A menu button of
psxport's own is psxport's change, sent to its agent.
