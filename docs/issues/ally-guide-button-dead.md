---
id: 314
title: The Ally's own buttons beside the screen do nothing in openSU
status: investigating
created: 2026-12-16
updated: 2026-12-16
---

# The Ally's own buttons beside the screen do nothing in openSU

Reported 2026-12-16 (ROG Ally, opensu-os): the Ally's guide button does not work.

On the Ally (read over ssh, 2026-12-16): opensu-os runs no HHD or InputPlumber, which on Bazzite
turned the Armoury Crate and Command Center buttons into Guide and the quick menu. The kernel's
`hid_asus_ally` driver sends them on its own keyboard device, "ASUS ROG Ally Config" (`KEY_PROG1`,
`KEY_F16`..`KEY_F18`), and openSU opens only the Xbox 360 pad, which never sends `BTN_MODE`.
