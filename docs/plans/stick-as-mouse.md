---
id: 400
title: The left stick as the mouse, for mouse games and setup windows
status: planned
created: 2026-12-22
---

# The left stick as the mouse, for mouse games and setup windows

Asked for 2026-12-22 (Fedora): a game made for the mouse, such as Bloons TD 6, cannot be played with a pad, since no
stick can be mapped to the mouse. The same is wanted in setup windows like Flashback's "Flashback Configuration": the
left stick moves the pointer and R1 clicks.

## Today

A game's mapping sends pad buttons, a key, or the gyro as the mouse while a button is held (`input::GyroMouse`,
`GyroPointer`). No stick moves the mouse.

## Design

- A stick's output in the mapping can be the mouse, with a speed, moved through the path the gyro mouse uses.
- A button's output can be a mouse button: left, right or middle.
- A preset for mouse games: the left stick moves the mouse, R1 clicks, L1 right-clicks.
- In a setup window the preset applies by itself and ends when the game's own window takes its place. How a setup window
  is told from a game (a small fixed-size window that is not a game's) is to be settled against several real ones.
