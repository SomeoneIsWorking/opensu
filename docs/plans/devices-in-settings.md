---
id: 579
title: The Devices pages in Settings, and no Devices in the Guide menu
status: planned
created: 2026-12-26
---

# The Devices pages in Settings, and no Devices in the Guide menu

Follows `../issues/guide-devices-unclear.md`: two places hold settings, and a player has to know which.
Asked on 2026-12-26 whether to make them one, the player leaned to yes without deciding, so this is
built on a branch to look at and is not landed.

## Design

- Wi-Fi, Bluetooth, Controllers, Audio, Display and Paired devices are categories of Settings, their
  rows as they are on the Devices page.
- The two Audio pages are one.
- Whatever opened a Devices page (Quick settings, a shortcut, the control channel) opens the same page there.
- The Guide menu has no Devices.

## Built to look at

On the branch `devices-in-settings`, 2026-12-26, not merged and not installed. Focused tests and lint pass; a hidden
run pressed through from Settings › Controllers to Controls and back. Pictures, out of git, in
`scratch/devices-in-settings/`: `guide.png`, `devices.png` (the Settings list), `settings-audio.png`, `display.png`.

Presses from Home with a pad, with Wi-Fi and Bluetooth on the machine (counted in a hidden run without
Wi-Fi, its one more step added):

| | Devices page | Settings |
| --- | --- | --- |
| Wi-Fi, going up from Home in the Guide menu | 6 | 5 |
| Wi-Fi, going down | 9 | 11 |
| Controllers, going up | 8 | 7 |
| Controllers, going down | 11 | 13 |

Worse than now:

- Settings has up to five more entries in a list that already scrolls: Library moves from second to seventh.
- Controllers (what is connected) and Controls (what the buttons do) stand in one list, with the same icon.
- Interface size is in both Display and Appearance, since the pages moved as they are.
- Bluetooth has no icon of its own and shows the chip Emulators has.
- Quick settings' Customize still calls that group Devices.
- A change of a device builds every Settings page again; its cost is not measured.

Before a merge: delete `DevicesScreen` and its opening and closing in `DevicesController`, which only
`devices_controller_test` still uses, and drive that test through Settings. Look at Wi-Fi, Bluetooth and
Paired devices with real ones, and at a pin of theirs in Quick settings.
