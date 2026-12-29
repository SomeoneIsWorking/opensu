---
id: 644
title: The start question shows "Always use this option" as one more answer
status: open
symptom: The dialog asking how a game starts is a row of four like buttons, one of them a setting with its value in its label
state_items: []
tags: [ui, dialog, launch]
created: 2026-12-29
updated: 2026-12-29
---

Reported 2026-12-29 from a capture of Slay the Spire's question on Fedora: the design of this dialog is poor.

"Always use this option: Yes" sits between the ways to start and Cancel, drawn as a button like them, so it reads as a third way to start
and its state is only a word in its label.

## Wanted

The ways to start are the answers, one under the other. "Always use this option" is a checkbox set apart from them, with its state drawn.
Cancel is not one of the ways.
