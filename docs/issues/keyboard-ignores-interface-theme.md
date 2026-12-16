---
id: 329
title: The on-screen keyboard draws light whatever the interface theme
status: open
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
