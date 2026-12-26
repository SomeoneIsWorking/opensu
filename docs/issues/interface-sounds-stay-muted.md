---
id: 577
title: openSU's interface sounds are silent on the Ally while games are heard
status: open
symptom: no interface sound plays, though the volume is up, the sounds are on in Settings and games have sound
state_items: []
tags: [audio, ally]
created: 2026-12-26
updated: 2026-12-26
---

# The interface sounds are silent while games are heard

Reported 2026-12-26 on the ROG Ally (0.7.2-974-g027c7b17): openSU's interface sounds do not play; games have sound.

Read there while it was silent: the sounds are on in Settings, openSU's audio stream runs and is linked to the
speakers at 100 %, the speakers are at 50 % and not muted, and the stream itself is muted (`pactl list sink-inputs`).
WirePlumber's saved state has `Output/Audio:application.name:opensu` with `"mute":true`.
