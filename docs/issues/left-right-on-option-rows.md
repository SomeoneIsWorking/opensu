# Left on an option row changes it instead of going back

Status: open.

Reported by the player three times:

- 2026-11-03: "[quote removed]"


- 2026-11-25: "[quote removed]"


- 2026-12-01: "[quote removed]"


Right from a menu into a submenu can land focus on a slider or a row of choices; Left then changes
that row instead of going back. A slider or choice row should take Left and Right only once it is
activated (A), and give them back when deactivated, so Left always goes back otherwise.

The PSX ports' menu has the same problem, worse (2026-12-01): "PSX also has a problem like that but
more severe, tab switch and left/right switch bound to same inputs so you can't change tabs if only
options are switch ones". That is the PSX agent's to fix in psxport.
