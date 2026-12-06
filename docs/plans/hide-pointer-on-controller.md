# Hide the pointer while a controller is used

The player, 2026-12-06 (Fedora desktop): the mouse pointer can hide while a controller is used.

## Design

- The mouse pointer is hidden over Painted Wall as soon as a controller is used, and shows again the
  moment the mouse moves or a touch lands; the device last used decides (`input::LastDevice`).

## State

- Not built.
