---
id: 602
title: A game that can be streamed and is not installed here offers Install first
status: resolved
symptom: the details page of a game installed on a paired openSU leads with Install
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# A game that can be streamed and is not installed here offers Install first

Reported 2026-12-29. When a paired openSU can stream a game that is not installed here, Stream is the first action on its
page, and Install comes after it.

`detailsOf` built the first button from this device's copies alone and put every other openSU's below it. With nothing
installed here, the first copy a paired openSU can stream now is the first button and Install the row after it; one that
is offline or cannot stream leaves Install first. Test: `game_details`.
