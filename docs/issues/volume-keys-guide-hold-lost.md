---
id: 335
title: Volume keys and holding Guide stopped working on the Ally after the session restart
status: open
symptom: on the Ally in openSU's session, the volume keys change nothing and a Guide hold opens nothing
state_items: []
tags: [input, ally, session, pads]
created: 2026-12-16
updated: 2026-12-16
---

# Volume keys and Guide hold do nothing on the Ally

Reported 2026-12-16 on the Ally, relayed by the coordinator. Since plasmalogin's restart at 21:47
signed in to openSU's session (openSU 0.7.2-233), with a game started from it
(`opensu-94078-game-0.scope`, `~/Games/vagrant_port/play.sh`), the volume keys do nothing and
holding Guide opens nothing. Not yet known whether it happens only with the game in front or
everywhere. opensu-pads (the image's build) logged at 21:46:57 that the seat's openSU borrows the
controllers.

To find: where the volume keys and the Guide hold are lost (opensu-pads, openSU's shortcut router,
or the game's port grabbing the evdev devices), with and without the game in front.
