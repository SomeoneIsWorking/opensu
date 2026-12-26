---
id: 404
title: Keep awake: a switch that stops the machine sleeping by itself
status: in-progress
created: 2026-12-22
updated: 2026-12-25
---

# Keep awake: a switch that stops the machine sleeping by itself

Asked 2026-12-22 (Fedora): an option in openSU to block sleep; where it goes is openSU's choice.

## Design

- **Keep awake** is a switch in Quick settings (Performance) and Settings › Performance, kept until it
  is turned off. The screen still dims.
- It holds the logind sleep block openSU holds while hosting (`host::LogindBlock`), which a desktop's
  power management heeds, and openSU's own session (`host::IdleSleep`) stays awake.
- Sleep chosen from a menu still sleeps: openSU lets its own block go first, for hosting too.
- Not offered where openSU cannot block sleep.

## Check

On Fedora: turning it on lists openSU's block in `systemd-inhibit --list`, turning it off removes it.
On the Ally: with `/idle` shortened the machine stays awake while it is on, and Sleep in the Guide
sleeps.

## Progress

- 2026-12-22, Fedora (0.7.2-465): the switch shows in Quick settings and Settings › Performance and is kept in
  `settings.json`. The block itself is not shown there: Fedora hosts, so openSU holds one either way.

## The description (2026-12-23)

A row's description takes a second line where one does not hold it (gpu2d's `Item`), and Keep
awake's is shorter.

Seen 2026-12-25 on the Ally (0.7.2-880), with the switch the player had left on: `systemd-inhibit --list` names openSU's own
sleep block, "Keep awake is on in Settings", with nothing hosted there.

Left, by hand on the Ally: Sleep in the Guide's Power menu while the switch is on puts it to sleep.
