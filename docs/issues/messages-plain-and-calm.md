---
id: 330
title: Player messages shown as errors when nothing failed, lowercase and with semicolons
status: resolved
symptom: disconnecting a controller from the menu shows a red "controller disconnected" toast
state_items: []
tags: [ui, text]
created: 2026-12-16
updated: 2026-12-16
---

# Player messages shown as errors when nothing failed, lowercase and with semicolons

The player, 2026-12-16, on Fedora: turning a controller off from the menu shows "controller
disconnected" as a red error toast. Three things are wrong with it, and with messages like it:

- It is not an error. The player chose to disconnect it, so it must not be shown in red.
- Messages start in lowercase. Every player-facing message starts with a capital letter.
- Some messages join clauses with semicolons. Player-facing text uses simple sentences with full
  stops and commas, and no semicolons.

The player, 2026-12-16: "openSU closes; a running game ends." is one such message; it reads
better as two clauses joined by a comma and "and". The name openSU is the one exception to the
capital rule: it keeps its lowercase "o" even when it starts a sentence.

The player, 2026-12-16, later: that message also sounds stiff. Messages should speak to the player
plainly and warmly, in everyday words, the way a person would say it, not clipped, telegraphic or
formal ("ends", "refused", "not permitted"). For the quit message something like "This closes
openSU and any game that's running." Every message is checked for tone as well as punctuation.

## Where

- `src/app/shell_app.cpp` sends the `gamepad::Event::Kind::Disconnected` toast with `isError=true`
  for every disconnect. A disconnect the player asked for (from the Guide or the devices screen)
  needs no error toast; a pad that drops on its own may get a plain one.
- About 15 `setToast("…")` calls start in lowercase, and some messages contain `;`. Sweep every
  player-facing string (toasts, notices, dialogs, settings help) and its tests.

## Next

Fix at the owners: the toast's error flag comes from whether something failed. The wording rule
goes in the UI text guide (`docs/design`), and the strings are swept against it.

## Resolved (2026-12-16)

Cause: `src/app/shell_app.cpp` sent every `Disconnected` pad event as an error toast, with no way
to know the player chose it, and messages were written ad hoc with lowercase starts, semicolons and
"cannot X: Y" chains.

Fix: the Devices page is the one owner of a disconnect (`DevicesController::disconnectPad`, its
Bluetooth and Xbox rows); it notes each one the player chose, and the shell skips the toast for
those (`DevicesController::chosen`). A pad that drops on its own gets a plain "<name>
disconnected." toast. The wording rule, with openSU's lowercase "o" and the tone rule, is in
`docs/design/ui-text.md`; failures read "Couldn't X. <reason>." with the reason made a sentence
by `ui::sentence` (`src/ui/message_text.*`). The toasts and say calls in `src/app`, the Guide
menu's and Now playing's questions (the quit one now "This closes openSU and any game that's
running."), settings help lines with semicolons and the job lines were rewritten; refusals that
only reported a state (no game running, a game already running) are no longer red. Strings deeper
in `src/library` and `src/launch` refusals and the control channel's HTTP answers were not swept.
