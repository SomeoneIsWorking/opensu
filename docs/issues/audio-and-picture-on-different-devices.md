---
id: 307
title: Docked, the picture goes to the TV but the sound to the handheld's speakers
status: open
symptom: the Ally docked to the TV, a remote game's picture went to the TV (off, so blank) while its sound came from the Ally's own speakers
state_items: []
tags: [audio, display, dock]
created: 2026-12-15
updated: 2026-12-15
---

# Docked, the picture goes to the TV but the sound to the handheld's speakers

Seen 2026-12-15 by the user on the ROG Ally (opensu-os), docked to the TV with the TV off, during
the agent's Baba Is You remote-play proof: the sound played on the Ally's speakers while the picture
was sent to the TV.

The user's view: sound and picture should at least go to the same place by default, but must not be
tied together, because a screen may have no speakers. A screen cannot be trusted to say whether it
has: a monitor reports an audio output (its headphone jack) whether or not speakers are plugged in.

Expected: by default the sound follows the screen openSU shows on (the output's HDMI/DP sink when it
has one); the player can pick another output (plan 92's Devices › Audio) and that choice is kept
per screen, so a monitor without speakers is set once and stays set.
