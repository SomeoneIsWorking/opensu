---
id: 445
title: A second openSU starting closes the game another one runs
status: resolved
symptom: a libretro game ends on its own while a second openSU starts on the same account
tags: [shell, libretro]
created: 2026-12-23
updated: 2026-12-23
---

# A second openSU starting closes the game another one runs

Found 2026-12-23 (Fedora): a hidden openSU playing Kirby lost its game the moment another agent's
hidden openSU started.

## Cause

`app/retro_session.cpp` `closeLeftovers` ends every libretro scope it finds as openSU starts, as
left over from an openSU that is gone, without looking whether the openSU that started it still
runs.

## Fixed

A game's scope names the openSU that started it, and one whose openSU still runs is left alone.

Shown: `tests/app/retro_session_test.cpp` `aRunningShellsGameIsLeftAlone`.
