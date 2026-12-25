---
id: 569
title: Epic's free games are claimed inside openSU, by the Epic plugin
status: in-progress
created: 2026-12-26
---

# Epic's free games are claimed inside openSU

Asked 2026-12-26: the Epic plugin should be able to claim Epic's giveaways itself. Today openSU lists the
offers (`src/giveaways/`) and Claim opens an Epic offer's page in the browser (`OfferClaim`), where the player signs
in and orders it.

## Design

- Claim on an Epic offer opens its order inside openSU, signed in, while it is free and the account does not own it. After it the game is in
  the library with Install, and the offer says it is owned.
- It belongs to the Epic plugin (82's Epic downloads made a program plugin), which already has the player's
  Epic sign-in. The plugin contract gets a `claim` request beside `list`, `install`, `update`, `uninstall` and `launch`,
  offered only by a plugin that names it in its capabilities, so another store's plugin can have it later.
- One press opens the order of one game. Claiming every new offer by itself is not part of this.
- When Epic asks for something only the player can give (a check that a person is there, an agreement, an age),
  openSU shows Epic's own page for that offer in its browser, already signed in, and picks up once the game is
  owned. That check is never answered for the player or worked around.

## What Epic allows

Read 2026-12-26, nothing tried with an account yet:

- No order call for the launcher's sign-in is documented. Legendary has none, and the known claiming tools go
  through Epic's checkout page in a signed-in web session. So the plugin gives openSU the checkout address for the
  offer, the page opens in openSU's browser, and the player presses Place Order there.
- The launcher's token gives a single-use exchange code, good for five minutes. Whether Epic's web sign-in
  still takes such a code is unknown; if it does not, the player signs in once in that browser and it is remembered.
- Epic's check that a person is there appears inside the checkout, after Place Order, when it appears. Checkout may
  also ask for an agreement, an age or a parental PIN.
- Ownership is read from Epic's library and entitlements with the launcher's token.
- Sources by licence: epicgames-freegames-node is MIT; Legendary and Heroic are GPL and free-games-claimer is AGPL, so
  those are evidence only.

## Steps

1. With the player's own account and a game they want: whether the exchange code signs the browser in, and how
   often the check comes.
2. `claim` in the contract, the SDK, the example plugin and `tools/plugin_check`.
3. The Epic plugin, then its `claim`.
4. Claim on the offer's page through the plugin, with its states; without the plugin it opens the browser as now.
