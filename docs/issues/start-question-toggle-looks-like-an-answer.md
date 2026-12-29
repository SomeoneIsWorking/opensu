---
id: 644
title: The start question shows "Always use this option" as one more answer
status: investigating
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

## Cause

`SteamLaunchQuestion` could only hold answers, so `RouteAsk` sent the setting as one, and `PanelFlow` put every question on the toolkit's
`Dialog`, a row of buttons.

## Fix

The question says that its answer may be kept (`keeps`) and the reply says whether it is (`keep`), over the LAN too. A question with several
answers goes on `StartWaysScreen`: a row per way, the switch under them, Cancel among the prompts. A paired openSU from before this shows
the ways without the switch.

Looked at in a hidden run over Home and over the game's page. Waits for the user's look.

2026-12-29: the switch's line and the messages for an answer that did not arrive no longer address the player ("Can be changed in Game
settings", "The answer did not arrive"), the user's rule for all text in the product.
