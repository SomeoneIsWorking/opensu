---
id: 389
title: Gyro as mouse does nothing in a game streamed to the guest
status: open
created: 2026-12-20
---

# Gyro as mouse does nothing in a game streamed to the guest

Reported 2026-12-20 (the Ally, streaming Roboquest from the Fedora PC): holding M1, mapped to gyro
as mouse, did not move the mouse in the game.

Cause, from the code: `ShellApp::followPadMouse` (`src/app/shell_app.cpp`) unbound the gyro mouse
whenever no game ran here or remote play was streaming, so on a guest it never aimed.

Fix: while a host's game streams here, `PadMouse` moves `RemoteMouse`, which sends the motion, the
place and the clicks with the guest's other controls (`RemoteInput`). So the gyro mouse, a stick
that is the mouse and the buttons that click all work in a streamed game, and a change to the
mapping during the stream reaches the host (`RemotePlay::playWith`). `remote_input_test` covers
what is sent.

Left to show: on the Ally (openSU restarted into this build), with M1 mapped to Gyro as mouse,
`POST /game/launch lan:<fedora>:<Roboquest>`; once `/state` reads `remotePlay: playing`, hold M1 and
turn the Ally: the view turns, and the Ally's log says `the pads have the game's mouse`.
