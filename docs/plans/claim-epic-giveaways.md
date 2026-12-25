---
id: 569
title: Epic's free games are claimed inside openSU, by the Epic plugin
status: planned
created: 2026-12-26
---

# Epic's free games are claimed inside openSU

Asked 2026-12-26: the Epic plugin should be able to claim Epic's giveaways itself. Today openSU lists the
offers (`src/giveaways/`) and Claim opens an Epic offer's page in the browser (`OfferClaim`), where the player signs
in and orders it.

## Design

- Claim on an Epic offer orders it with the plugin's sign-in, while it is free and the account does not own it. After it the game is in
  the library with Install, and the offer says it is owned.
- It belongs to the Epic plugin (82's Epic downloads made a program plugin), which already has the player's
  Epic sign-in. The plugin contract gets a `claim` request beside `list`, `install`, `update`, `uninstall` and `launch`,
  offered only by a plugin that names it in its capabilities, so another store's plugin can have it later.
- One press claims one game. Claiming every new offer by itself is not part of this.
- When Epic asks for something only the player can give (a check that a person is there, an agreement, an age),
  openSU shows Epic's own page for that offer in its browser, already signed in, and picks up once the game is
  owned. That check is never answered for the player or worked around.

## Steps

1. Find out what Epic's order takes with the launcher's sign-in: whether a free order goes through without its web
   page, and how often it asks for the check.
2. `claim` in the contract, the SDK, the example plugin and `tools/plugin_check`.
3. The Epic plugin, then its `claim`.
4. Claim on the offer's page through the plugin, with its states; without the plugin it opens the browser as now.
