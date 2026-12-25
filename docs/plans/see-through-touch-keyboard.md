---
id: 555
title: A see-through touch keyboard over the game
status: in-progress
created: 2026-12-25
---

# A see-through touch keyboard over the game

Raised by the player on 2026-12-25, after a day of trying the phone's keyboard over Windows games (device not
stated). The system's keyboard is a problem either way: laid over the game it can hide the text box, and shrinking the
game to fit above it, as now (545), is not good either. Proposed: openSU's own touch keyboard, partly transparent, so
the game keeps its whole size and the text stays visible behind the keys.

## To build

- The game is neither moved nor resized while the keyboard is up.
- Keys are drawn as thin outlines with clear letters over a light tint, readable on bright and dark pictures alike. A
  pressed key fills in for a moment and shows its letter above the finger.
- What was typed shows in a small line on top of the keyboard, so typing works even where a key covers the text box.
  It is only what this keyboard typed: openSU cannot read the game's own text. "Hide typing" on the line blanks it for
  passwords, which openSU cannot recognise by itself.
- It can be dragged to the top half by its handle, and opens there by itself when the game says that its text cursor is in
  the lower half (Wine does; other games do not).
- A touch beside the keyboard goes to the game. A touch on it never does.
- Letters, digits and signs, with Shift, Backspace, Enter, Escape, Tab and the arrows. openSU's keyboard has only English
  letters now (`src/ui/on_screen_keyboard.cpp`): a Turkish layout is added to it, for touch and pad alike, chosen by the
  system's language and changed by a key. Another key hands over to the system's keyboard, for languages this one
  cannot write.
- How see-through it is, is a setting beside the keyboard's style and size, with a default that needs no change.
- It opens from the keyboard button of the left swipe (546), and where a text box is recognised (545).

The keyboard with a pad keeps its styles; this is the touch form of the same keyboard, with the same layouts and way
of typing, not a second one. Android's Windows games come first, then the Ally's touch screen.

## Checked before it is called done

Zuma's Revenge's name box on the phone and on the Ally: the box readable through the keys, a name with Turkish letters
typed without a wrong key, and the game's own picture unchanged in size. The interface is judged on pictures over a bright and a
dark game.

On Android it waits for 556 (`windows-games-inside-opensu-android.md`), which lets openSU draw over a Windows game while the
game keeps its touches.

Built (`docs/design/on-screen-keyboard.md`): `ui::TouchKeyboard`, English and Turkish letters for every form of the
keyboard, the settings, and the keys Escape, Tab and the arrows for games. A phone in English whose region is Turkey gets
Turkish letters.

Seen on the phone on 2026-12-26 over Zuma's Revenge's name box: the box is readable above and through the keys, the game keeps
its size, a pressed key's letter shows above the finger, Shift, Backspace, the keyboard's own settings and dragging it to
the top work, and "Çağrı şöü" stands in its line as typed. The game's box showed "Agri s". That is the
game's: it reads one-byte letters, and Windows gives such a program the nearest letter its code page 1252 has. A small program
of that kind under Wine got g, i and s for ğ, ı and ş, and Ç, Ö, Ü, ö and ü as they are (2026-12-26); those, which Zuma was
given too, its box leaves out.

On Linux, letters no key of the stage's map types go through Gamescope's input method (`session::StageText`). On 2026-12-26 a GTK
window and a Windows program under Wine in a hidden Gamescope each got "Çağrı ışığı ÖŞÜİ öşüiğ az" letter for letter.

Left: a dark game on the phone, and the Ally's touch screen.
