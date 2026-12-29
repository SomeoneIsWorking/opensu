---
id: 601
title: A fan port still shows as a game of its own beside the game it is a port of
status: investigating
symptom: a port added by hand has its own tile next to the ROM or store copy of the same game
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# A fan port still shows as a game of its own beside the game it is a port of

Reported again 2026-12-29, and asked for many times before. Wanted: one entry per game, the port one of the ways to play
it. It includes ports whose name differs from the game's.

Why it never landed: `game-versions.md` (79) was closed as done, but it joins versions by equal titles alone. A port with a
name of its own shares no title with its game, and one added by hand carries nothing that says which game it is. The rule for
those was written down on 2026-12-26 in `recomplauncher-plugin.md` (550), as something to build after the Epic plugin, and
was not built.

## What a port declares

Asked 2026-12-29: a port may give a short label that its Play entry shows, such as Revamped, kept simple and not waiting for
the port SDK (603). It lands with the merge. The port's `.desktop` entry, the one in its package and any its installer
writes, carries it beside the key it may already have:

| Key | Value |
| --- | --- |
| `X-OpenSU-BoxArt` | As before, `<system>/<title>`. It also says which game the port is, and joins the two |
| `X-OpenSU-Label` | At most 24 characters, no platform and no version: `Revamped`. Optional |
| `X-OpenSU-Games` | Only for a port that holds several games: `<slug>:<system>/<title>` for each, `;` between and after them. Stating it promises that the port takes `--title <slug>` |

An app on the Mac states the same keys as strings in its `Info.plist`.

What Play shows, shortest form that tells the versions apart:

- "Play (Revamped)" for a port with a label. "Play (Linux)" for one without, as now.
- "Play (Linux · Revamped)" only where two versions would otherwise read the same, with the dot the other names use.
