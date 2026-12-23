---
id: 402
title: A settings button on the on-screen keyboard, with its size
status: done
created: 2026-12-22
updated: 2026-12-23
---

# A settings button on the on-screen keyboard, with its size

Asked 2026-12-22: the daisy wheel keyboard is too small, above all on the openSU OS desktop, where it is the default
keyboard by the user's own choice, which stays. Its size is to be the player's choice, reached from the keyboard,
rather than larger for everyone.

## Design

- It covers the keyboard everywhere it shows: in openSU, over a game, and as the openSU OS desktop's input method
  ([keyboard-input-method](keyboard-input-method.md)), where the settings open without openSU's shell in front.
- A button on the keyboard, daisy wheel and regular alike, with its pad button shown, opens the keyboard's settings
  over what is being typed into; closing them returns to the typing with the text kept.
- Those settings hold the keyboard's size and a switch between the daisy wheel and the grid (asked the same day), so
  the style changes without leaving the typing. The size changes the keyboard as it is
  moved, so its effect is seen.
- The same settings are on the Settings page. The size kept now stays the default.
- The size is kept per machine: a desktop's monitor and a handheld's screen want different ones.

## Progress

- 2026-12-22: seen on Fedora (0.7.2-465) with the daisy wheel over Search: the card opens, and Size
  steps to 110% and back, the keyboard growing with it. R3, or a tap on the Settings button on
  the keyboard, opens a card on top of it with Size (70% to 300%, as far as the screen has room) and
  Layout; Settings › Controls has Keyboard size beside Keyboard. `opensu-input-method` opens the same
  card and keeps the choice in `settings.json`, which the shell takes over. To show: both styles in
  openSU and over a game, and the input method in a nested KWin with its window growing for the card.

## Shown over a game (2026-12-23)

Hidden run on a stage, Kirby & the Amazing Mirror behind: Guide › Keyboard opens the wheel over the
running game, Settings opens the card above it, 110% and Regular change the keyboard at once, and
"hi" typed shows on its line. The regular keys said Delete for B with nothing typed, where B closes;
over a game the prompt says Close then.

The input method's window in KWin belongs to [keyboard-input-method](keyboard-input-method.md).
