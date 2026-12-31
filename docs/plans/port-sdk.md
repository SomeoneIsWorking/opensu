---
id: 603
title: A fan ports plugin, and an SDK ports use to show their options and quick saves in openSU
status: in-progress
created: 2026-12-29
---

# A fan ports plugin, and an SDK ports use to show their options and quick saves in openSU

Asked 2026-12-29: a plugin for fan ports, and an SDK a port builds in so that openSU shows the port's own options and does its
quick saves. A short design first, then one port as the pilot (psxport or fantastic-quest).

The plugin side starts from the recomps program (`recomplauncher-plugin.md`, 550) and the plugin contract (211).

Added 2026-12-29: a port can hold several games (Tomba! 1 and 2, Spyro 1 to 3, Zelda, Sparks of Hope and Kingdom Battle).
Each of them merges with its own game in openSU, and picking one starts it at once, without the port's own selector.

- The port says which games it holds and how each is started.
- One start argument for every port, settled with psxport on 2026-12-29: `<program> --title <name>`, two arguments, the
  name a short lower-case slug of the port's own (`tomba2`, `spyro1`); an unknown name ends with exit code 2. sparks is
  asked to take the same.
- psxport's collections and one-game ports take it from each one's next release: `tomba1`, `tomba2`; `spyro1` to `spyro3`;
  `crash1` to `crash3`; `spiderman1`, `spiderman2`; `toystory2`, `ctr`, `crashbash`, `c12`, `tekken3`, `megamanx4`, `vagrant`.
  Releases out now stop with exit code 2 on it, but start a game from its disc image as the only argument. So openSU has
  to know whether a port takes `--title` before it passes one, from what the port declares.
- That declaration is `X-OpenSU-Games` in the port's `.desktop` entry
  ([601](../issues/ports-stay-apart-from-their-game.md#what-a-port-declares)); the label and the merge do not wait for the SDK.

The design is in [docs/design/port-sdk.md](../design/port-sdk.md), agreed on 2026-12-29, with psxport as the pilot.
Built: the SDK and openSU's side of it. Left: the pilot, online play, the plugin, a Flatpak port's socket, a streamed port's rows.

Added 2026-12-29: online play can be part of the SDK, so that openSU offers it for ports: host or join a friend from openSU,
and the port starts straight into that game. A port stays playable online without openSU. Designed in
[port-sdk.md](../design/port-sdk.md#playing-online), with X-Men Legends II as the first port; built after 601, 602 and 612.

Step 1 was built 2026-12-29: `sdk/port` with the example port, and `tools/port_check`, which passes on the example with its
options set and its quick saves made. Left: openSU's side, the pilot, the plugin.

2026-12-30: online play's messages, on both sides and in the checker (`--online`): a port is started to host or join, or asked while
it runs, and says where its game stands and which code to give. Shown with the example port, whose online game is pretended.

Later that day: `X-OpenSU-Online` and the rows. Play online on the port's page hosts or joins; the Guide's Play online shows the code
with Copy, takes the friend's reply and leaves. A paired openSU is invited from the
same card and joins with one press.

`share` came the same day for mods, levels and settings: the port names the files, the friend's question says how much comes, and they
are there before the game starts. A friend without the port gets the port first where its makers give it away. Left of online play: a
real port.

2026-12-31, as its agent reports: X-Men Legends II 0.5.40 is public with the port's side of online play (`X-OpenSU-Online=2`, Linux). Host,
join and leave work over the socket between two copies on the Ally, and `port_check --online` passes; `share` answers with nothing.

The same day in a hidden run, version 0.5.43 between two openSUs on one PC: Play online hosts from a save, the invited friend says yes, and
50 seconds later both stand in the host's level with a hero each; the Guide says "2 players", and the friend's leaving does not end the
host's game. Most of the 50 seconds is the port going through the game's own menus. Left: two people playing it.
