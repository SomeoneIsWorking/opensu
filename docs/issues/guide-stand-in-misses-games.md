# Holding Start and Select is no Guide to the game in front

Reported 2026-12-02 (ROG Ally, Bazzite, the Ally's Guide button not answering): "since my guide
button doesn't work, I can't open psxport RmlUi, also holding start and select and pressing Y
didn't work".

Status: open.

psxport opens its RmlUi menu on the pad's Guide (`runtime/ui/rmlui_overlay.cpp`, SDL's
`SDL_GAMEPAD_BUTTON_GUIDE`), read from the pad it is given. The Start and Select stand-in
(`input::GuideStandIn`, plans/pad-guide-chord.md) adds its Guide only to the shell's own events in
`ShellApp::handlePads`, so the game never sees a Guide press.
