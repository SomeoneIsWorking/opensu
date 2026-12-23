---
id: 353
title: No gyro mouse sensitivity setting to be found
status: resolved
symptom: the player finds no setting for how fast gyro-as-mouse moves the pointer
state_items: S003
tags: [input]
created: 2026-12-18
updated: 2026-12-23
---

# No gyro mouse sensitivity setting to be found

Reported 2026-12-18 (Ally): there is no sensitivity setting for gyro as mouse. Plan 220 records
one as built (Gyro mouse speed, 25% to 400%, on the mapping card beside the buttons while a button
aims), so either it is not shown where the player looks or it is not reachable.

## Fixed (2026-12-23)

Cause: the speed was one chip at the bottom of the mapping card, and its picker cut every value off
("2…", "5…", "7…"). A button's own panel now has a Gyro mouse speed row right under the gyro mouse
binding, saying the speed it has, and the picker shows the values whole.

Shown: `tests/app/mapping_editor_test.cpp`; frames of the panel and the picker from a hidden run.
