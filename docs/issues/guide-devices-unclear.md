---
id: 575
title: The Guide menu's Devices does not say it holds the controller and Wi-Fi settings
status: resolved
created: 2026-12-26
updated: 2026-12-26
---

# The Guide menu's Devices does not say it holds the controller and Wi-Fi settings

Status: fixed (2026-12-26).

Reported by the player (2026-12-26): Devices in the Guide menu is confusing. It holds controller
settings and Wi-Fi settings, but with Settings beside it, it is not clear where controller settings
would be.

## Where things were

| Setting | Home | Also reached from |
| --- | --- | --- |
| Networks, the Wi-Fi switch | Devices › Wi-Fi | Settings › Wi-Fi, Quick settings |
| Pairing, the Bluetooth switch | Devices › Bluetooth | Quick settings (the switch) |
| Connected pads: battery, player, calibration, gyro, lights | Devices › Controllers | Quick settings (which are connected) |
| Button mapping, chords, the on-screen keyboard | Settings › Controls | Devices › Controllers (its last row) |
| The output and microphone | Devices › Audio | |
| Volume | Devices › Audio, Settings › Audio, Quick settings: the same control | |
| Screen, interface size | Devices › Display, Settings › Appearance: the same controls | |

The Guide menu said only "Devices", so its five pages were found by opening it, and Settings ›
Controls, headed Controllers, never pointed to the page of the controllers themselves.

## Fix

- The Guide's Devices row lists the page's tabs by name under it (`DevicesController::contents`), so
  it follows the machine: no Wi-Fi, no word of it.
- Settings › Controls starts with Connected controllers, which opens Devices › Controllers, as
  Settings › Wi-Fi opens its tab. Nothing moved and nothing is set in a second place.

## Shown

2026-12-26, a hidden run: the Guide menu's Devices row reads "Wi-Fi, Bluetooth, Controllers, Audio,
Display", and Settings › Controls starts with Connected controllers.

## Left to the player

One place instead of two: Devices' tabs as categories of Settings, and no Devices in the Guide
menu. It changes a menu laid out on request (`guide-menu-devices-quick-menu.md`), so it waits for a yes.
