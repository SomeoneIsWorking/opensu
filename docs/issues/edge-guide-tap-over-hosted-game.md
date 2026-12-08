---
id: 190
title: The edge Guide button's tap goes to the game on the stage
status: resolved
created: 2026-12-03
updated: 2026-12-03
---

# The edge Guide button's tap goes to the game on the stage

Found 2026-12-03 (ROG Ally) checking step 6 of `plans/painted-wall-hosts-game-view.md`.

## Status

Fixed 2026-12-03.

## Observed

Tomba! on the stage, a finger swiped in from the left edge (`/pointer finger-down 2 540`, moves to
200, `finger-up`): the edge Guide button shows over the game (`edgeGuide:true`), but a finger's tap
on it (76, 540) leaves `guideMenuOpen:false`. Expected: the Guide menu opens, as Guide does.

## Cause

`app/shell_app.cpp:ShellApp::pointer` sends every pointer frame to the stage while it has the
controls and returns, so the band's touches never reach the navigator; in the shared Gamescope its
edge band (`GAMESCOPE_EDGE_TOUCH_LEFT`) gave them to the overlay instead. A game that hides its
cursor has the window hold the pointer, and each re-hold is a mouse frame between the finger's
events, so what decides a touch is the shell's must outlast frames that are not the finger's.

## Fix

`app::EdgeTouch`: a touch that goes down within `EdgeGuideChrome::band` is the shell's until it
lifts, over a game on the stage or a remote one; `ShellApp::pointer` forwards only the others.
