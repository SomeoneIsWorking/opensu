---
id: 356
title: Docked, the Ally does not see the TV at all
status: investigating
symptom: the Ally on its dock with the TV on keeps the picture on its own screen; no DisplayPort output reports a screen
state_items: []
tags: [display, dock]
created: 2026-12-18
---

# Docked, the Ally does not see the TV at all

Reported 2026-12-18 (Ally, openSU OS with kernel 7.3.8-ogc4.1.opensu3): the picture stays on the
Ally's screen with the TV on and the dock replugged. On 2026-12-15 the same dock carried the
picture to the TV ([issue 307](audio-and-picture-on-different-devices.md)).

Observed: every `card1-DP-*` connector stays `disconnected`; a replug of the dock brings back its
USB side (VIA Labs hub 2109:0817, Realtek RTL8153) but nothing from amdgpu, and
`/sys/class/typec` has no port (`ucsi_acpi` loaded, no port registered). The boot's one display
warning is amdgpu's `dm_dp_aux_transfer` (amdgpu_dm_mst_types.c:111) on the resume at 15:57, so
a resume leaving the dock's DisplayPort stuck until the next boot is the first suspect; not yet
checked with a reboot.
