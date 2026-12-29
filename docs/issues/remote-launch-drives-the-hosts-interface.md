---
id: 615
title: A game launched from another device drives the host's interface, its sounds included
status: investigating
symptom: launching Binary Domain on another openSU plays an openSU interface sound that is heard in the stream
state_items: []
tags: [lan, remote-play, sound]
created: 2026-12-29
updated: 2026-12-29
---

# A game launched from another device drives the host's interface, its sounds included

Reported 2026-12-29 with Binary Domain launched remotely: an openSU sound from the host is heard on the device playing.

Wanted: a remote launch has a channel of its own to the host's launcher. It does not go through the host's interface, so it moves no
focus, opens no page and plays no interface sound there, and the stream carries the game's sound alone.

Cause: `src/app/shell_app.cpp:ShellApp::startLaunch` played the launch sound and opened the launch card for every game, a guest's too, and
the card came back between a game's windows. The sound goes to the host's own output, not into the stream.

Changed: a launch for a guest (`LaunchAudience::RemoteGuest`) plays nothing and opens no card on the host; its stages go to the guest
(`RemotePlay::hostStage`) as before, and its questions are asked there (606). While the game runs the host's openSU is still in a game,
which closes the page open there.
