---
id: 389
title: Gyro as mouse does nothing in a game streamed to the guest
status: open
created: 2026-12-20
---

# Gyro as mouse does nothing in a game streamed to the guest

Reported 2026-12-20 (the Ally, streaming Roboquest from the Fedora PC): holding M1, mapped to gyro
as mouse, did not move the mouse in the game.

Cause, from the code: `ShellApp::followPadMouse` (`src/app/shell_app.cpp`) unbinds the gyro mouse
whenever no game runs here or remote play is streaming, so on a guest it never aims. The guest
would have to turn the gyro into mouse moves and send them with its pointer through remote play's
input (`RemoteInput`), as it sends a held mouse's moves.
