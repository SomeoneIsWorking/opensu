# Left on an option row changes it instead of going back

Status: open.

Reported by the player three times:

- 2026-11-03: "I had DeepSeek make it so sliders activate deactivate instead of just accepting
  inputs so for example when I press right arrow to go in a submenu and land on a slider, left
  arrow will bring me back, without this we lose consistency"
- 2026-11-25: "This problem I talked about is still present: You are on a menu item that leads to
  a submenu, you press right and land on an item with multiple options, you press left to go back
  but that makes it toggle switch options instead of going back, this is a UX issue"
- 2026-12-01: "Also you remember the UX issue I told you about pressing right from a menu ending
  up at a left/right switch option"

Right from a menu into a submenu can land focus on a slider or a row of choices; Left then changes
that row instead of going back. A slider or choice row should take Left and Right only once it is
activated (A), and give them back when deactivated, so Left always goes back otherwise.

The PSX ports' menu has the same problem, worse (2026-12-01): "PSX also has a problem like that but
more severe, tab switch and left/right switch bound to same inputs so you can't change tabs if only
options are switch ones". That is the PSX agent's to fix in psxport.
