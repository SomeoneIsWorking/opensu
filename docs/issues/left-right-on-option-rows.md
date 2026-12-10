---
id: 117
title: Left on an option row changes it instead of going back
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# Left on an option row changes it instead of going back

Reported by the player three times:

- 2026-11-03: in an earlier build (made with DeepSeek) sliders were activated and deactivated
  rather than taking input at once, so pressing Right into a submenu and landing on a slider, Left
  still went back; without that, navigation is inconsistent.
- 2026-11-25: still present: Right from a menu item into its submenu lands on a row with several
  options, and Left then switches the option instead of going back.
- 2026-12-01: the same issue, Right from a menu landing on a Left/Right option row, raised again.

Right from a menu into a submenu can land focus on a slider or a row of choices; Left then changes
that row instead of going back. A slider or choice row should take Left and Right only once it is
activated (A), and give them back when deactivated, so Left always goes back otherwise.

The PSX ports' menu has the same problem, worse (2026-12-01): "PSX also has a problem like that but
more severe, tab switch and left/right switch bound to same inputs so you can't change tabs if only
options are switch ones". That is the PSX agent's to fix in psxport.

Fixed in openSU's toolkit by gpu2d ab03c85 (2026-11-25): a choice row opens its options as a list
on A and leaves Left and Right to the focus, and a slider takes them only between A and A (or B).
Checked on HEAD (2026-12-01, a hidden run on this PC): Settings › Appearance, Right lands on
Interface theme, Left goes back to the Appearance tab with iiSU kept; the same from Icon size leaves
it at 8.

The PSX ports' menu: fixed in psxport 501c9058 (psxport issue 0212), with the same rule; Left and
Right change tab unless A has started editing a row.
