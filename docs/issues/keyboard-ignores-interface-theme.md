---
id: 329
title: The on-screen keyboard draws light whatever the interface theme
status: resolved
symptom: on the Ally's dark desktop look (opensu-os plan 14) opensu-input-method's panel is a near-white card; in openSU's dark themes the shell's docked keyboard is light too
state_items: []
tags: [keyboard, theme, opensu-os]
created: 2026-12-16
updated: 2026-12-16
---

# The on-screen keyboard draws light whatever the interface theme

Seen 2026-12-16 on the Ally (opensu-os image `4af21b5b`, relayed by the coordinator): the input
method's panel on the desktop, lock screen and greeter is a near-white card over the system's dark
look (openSU Dark, from `glass-dark`'s palette).

Cause: `ui/on_screen_keyboard_painter.cpp` draws with its own constants (`dockFill`, `cardFill`,
`outlineInk`, `wheelFill`) and `ui::palette`, never the interface theme's palette, so plan 301's
dark themes left it light; and `opensu-input-method` has no theme at all (`opensu::theme` was built
only for the shell, after the product cut, since it linked all of `opensu::settings` for `SoundSet`).

Expected: the shell's keyboard draws in the interface theme in force; the input method draws in the
interface theme the compositor's configuration names (opensu-os names `glass-dark`, the theme its
desktop scheme comes from), Glass without one.

## Fixed (2026-12-16, 28cd8c637)

The painter takes its colours from the interface theme's palette; the shell hands it the current
theme, and `opensu-input-method --theme ID` opens that theme. opensu-os starts it with
`--theme glass-dark`.

Shown: a hidden openSU on Fedora in iiSU Dark draws the docked keyboard dark
(`scratch/kbd-theme/shell-glass-dark.png`); on the Ally (opensu-os image `df662836`) KWin's log reads
"drawn in the interface theme iiSU Dark" and the lock screen and the login greeter show the dark
card over the wallpaper.
