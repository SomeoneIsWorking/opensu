---
id: 356
title: Docked, the Ally does not see the TV at all
status: resolved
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

After a reboot (2026-12-18 19:24) nothing changed: only eDP-1 connected, so the resume was not the
cause. The dock charges the Ally (AC0 online) and its USB side works; `ucsi_acpi` refuses the
Ally's USB-C controller (`USBC000:00`, binding by hand answers ENODEV), which may be normal for the
Ally, whose port firmware can enter DisplayPort mode on its own. The Ally's other boot entries are
the previous image (kernel 7.3.8-ogc4.1.opensu2) and Bazzite (7.3.6-ogc4.1); booting one would
tell whether the kernel change since 2026-12-15 is the cause.

Booted once into each older entry (2026-12-18): kernel 7.3.8-ogc4.1.opensu2 and Bazzite's stock
7.3.6-ogc4.1 both see no screen on any DisplayPort output either, so no kernel or openSU change
caused it; the link to the TV fails below the OS (dock, cable, plug orientation or the TV's input).

The Bazzite boot left Bazzite as the default deployment; the Ally was put back on openSU OS
(opensu3) and, at the player's word, the Bazzite deployment was deleted (2026-12-18). The Ally now
has only openSU OS's two images. The TV is still not seen.

Seen again since 2026-12-21 13:11 UTC and on every docked day after it (openSU's log: `the screen DP-2 (58UHD_LCD_TV)`; on
2026-12-25 the connector reads connected and the session's Gamescope selects it). No kernel or openSU change brought it
back, as none had caused it. What did (cable, plug or the TV) is not known.
