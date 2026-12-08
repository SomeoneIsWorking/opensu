---
id: 228
title: One root helper for what needs root on a handheld
status: done
created: 2026-12-06
---

# One root helper for what needs root on a handheld

The player, 2026-12-06 (Fedora desktop), after PowerStation cut the Ally to 5 W: a root helper
is preferred, then the RGB and power root helpers can be bundled.

## Design

- One root-owned helper, `/usr/local/libexec/paintedwall-root-helper`, run through one sudoers rule
  for the installing user; its installer replaces the stick lights' own helper and rule.
- `ring-lights RRGGBB` and `ring-lights rainbow LEVEL`: the ROG Ally controller's RGB command, as
  before.
- `power PROFILE WATTS`: the platform profile, then the ASUS armoury sustained limit at WATTS and the
  slow and fast limits in the firmware defaults' proportion, each within its own range.
- Painted Wall uses it for the power profile once it is installed where the armoury limits are, and
  PowerStation until then and elsewhere. Settings › Performance › Power limits › Allow installs it, as
  Devices › Stick light colours › Allow does.

## State

Built 2026-12-06. The player installed it on the Ally (18:09 UTC, through pkexec; sudo lists the
helper NOPASSWD). Shown there: Settings › Performance reads "Power limits · Installed", and Quick settings'
Power profile set through it: Balanced put `platform_profile` balanced with SPL/SPPT/FPPT 15/22/27 W,
Performance 30/43/53 W.
