---
id: 117
title: Left on an option row changes it instead of going back
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# Left on an option row changes it instead of going back

Reported by the player three times:

- 2026-11-03: sliders were made to activate and deactivate rather than take input
  directly, so that after pressing Right into a submenu and landing on a slider, Left
  goes back; without it navigation is inconsistent
- 2026-11-25: the problem is still present: from a menu item that leads to
  a submenu, Right lands on a multi-option item, and Left then changes the option
  instead of going back, a UX issue
- 2026-12-01: the UX issue of pressing Right from a menu ending
  on a left/right switch option is still open

Right from a menu into a submenu can land focus on a slider or a row of choices; Left then changes
that row instead of going back. A slider or choice row should take Left and Right only once it is
activated (A), and give them back when deactivated, so Left always goes back otherwise.

The PSX ports' menu has the same problem, worse (2026-12-01): the PSX menus have a worse form of
this: tab switching and left/right option changes share the same inputs, so tabs cannot change when
every row is a switch. That is the PSX agent's to fix in psxport.

Fixed in Painted Wall's toolkit by gpu2d ab03c85 (2026-11-25): a choice row opens its options as a list
on A and leaves Left and Right to the focus, and a slider takes them only between A and A (or B).
Checked on HEAD (2026-12-01, a hidden run on this PC): Settings › Appearance, Right lands on
Interface theme, Left goes back to the Appearance tab with iiSU kept; the same from Icon size leaves
it at 8.

The PSX ports' menu: fixed in psxport 501c9058 (psxport issue 0212), with the same rule; Left and
Right change tab unless A has started editing a row.
