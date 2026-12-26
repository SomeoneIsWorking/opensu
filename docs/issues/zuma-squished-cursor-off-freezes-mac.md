---
id: 583
title: Zuma's Revenge is squished in openSU's window, its cursor is off and stops short, and it freezes on the Mac
status: open
symptom: the picture is squished, the cursor is misaligned and can't go further right and is clipped, and the game often freezes
state_items: []
tags: [macos, wine]
created: 2026-12-26
updated: 2026-12-26
---

# Zuma's Revenge is squished in openSU's window, its cursor is off and stops short, and it freezes on the Mac

Reported 2026-12-26 on the Mac (M2 MacBook Air) with two pictures, on the runner with 580's two fixes put in:

- The game's picture looks squished in openSU's window, with black bars at its sides.
- It freezes often. An openSU build ran on every core at the time (load average 50), so that has to be told apart.
- The cursor isn't where the game takes it to be.
- The cursor can't go further right than about two thirds of the picture, and is drawn cut off there.

openSU's window is 1280x769, and the game's first window was 1470x956, the size of the display.
