---
id: 577
title: openSU's interface sounds are silent on the Ally while games are heard
status: resolved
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

Cause: WirePlumber keeps each program's volume and mute under its name and puts them on every new stream of it
(`node/state-stream.lua`). Once something muted `opensu`, as a desktop's mixer does, every later start of openSU was
muted, and openSU's own session has no mixer to undo it; Settings still said the sounds were on. What muted it, and when,
is not known: neither log says. Games play under their own names.

Fix: the SDL fork (7299c1aa6) has a hint, `SDL_AUDIO_PIPEWIRE_RESTORE_STREAM`, which has a stream carry
`state.restore-props = false`; `audio::SdlSoundPlayer` sets it, so openSU's stream always starts unmuted at full volume,
and Settings is the one switch. A mute set in a desktop's mixer lasts until openSU next opens its device.

`saved_mute_test` runs the player on a PipeWire and WirePlumber of its own whose saved state has the mute: with the
saved state taken, as before, the stream is muted; as openSU opens it, it is not.

Shown on the Ally 2026-12-26 with 0.7.2-991-g328835c1b: the saved state still says muted, openSU's stream is not
(`state.restore-props = false`), and the output's monitor has the navigation sound when the selection moves, silence
otherwise.
