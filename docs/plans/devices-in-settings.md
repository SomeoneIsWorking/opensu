---
id: 579
title: The Devices pages in Settings, and no Devices in the Guide menu
status: done
created: 2026-12-26
updated: 2026-12-26
---

# The Devices pages in Settings, and no Devices in the Guide menu

Follows `../issues/guide-devices-unclear.md`: two places hold settings, and a player has to know which.
Asked on 2026-12-26 whether to make them one, the player leaned to yes and then left it to the
developer's judgement. Decided the same day: one place, Settings, tidied up first.

## Design

- Wi-Fi, Bluetooth, Controllers, Display, Audio and Paired devices are pages of Settings, each there
  only where the machine or its network has it. The Guide menu has no Devices.
- One Controllers page: the connected controllers, their lights, the buttons (mappings, prompts,
  shortcuts, global chords), Wii Remotes, the on-screen keyboard. There is no Controls page; a search
  for it, a pin saved on it and `/settings/open` with it lead to Controllers.
- The list, most used first: Appearance, Library; this machine (Wi-Fi, Bluetooth, Controllers,
  Display, Audio, Performance, Paired devices); the games (Game settings, Emulators, Wine, Install
  folders, Artwork, Achievements); playing with others (Play online, LAN, Streaming); then the rest.
  gpu2d's tabs have no headings, so the order alone groups them.
- Display has brightness, the night light, interface size and the screen, which left Appearance.
- Quick settings' Customize has the pins that gather rows (Wi-Fi, Bluetooth, controllers) at the top
  of their pages, and no Devices. Pins saved before are read as the page their row is on now.
- The shortcut that opened Devices is Wi-Fi and Bluetooth; a chord given to it stays.
- A change to a device builds its own page again and no other (`SettingsController::follow` with a
  page). A row pushed out of view by one added above it is scrolled back (gpu2d).

## Shown

2026-12-26, hidden runs and focused tests. Presses from Home with a pad, on a machine with Wi-Fi and
Bluetooth (counted without Wi-Fi, its one more step added):

| | Devices page | Settings |
| --- | --- | --- |
| Wi-Fi, going up from Home in the Guide menu | 6 | 6 |
| Wi-Fi, going down | 9 | 12 |
| Controllers, going up | 8 | 8 |
| Controllers, going down | 11 | 14 |

On the Ally the same day, looked at and nothing changed: its Wi-Fi networks, Bluetooth devices, pad and
stick lights, screens, sound and Paired devices each on their page, and Quick settings' Wi-Fi networks
opens Settings › Wi-Fi. A pad plugged in while Controllers is open is shown by a test only.
