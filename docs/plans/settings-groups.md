---
id: 584
title: Ten entries in the Settings list
status: done
created: 2026-12-26
---

# Network, Devices and Runners group the Settings list

Follows `devices-in-settings.md`. Reported on 2026-12-26 of the list on the Ally and the desktop: too many
entries for things that belong together. Asked for: one entry for the network, with Wi-Fi, LAN and Play
online; one named Devices for Bluetooth, Controllers and Paired devices; one named Runners for Wine and
Emulators.

Added the same day by the player:

- Streaming goes into Network too.
- Install folders, Artwork, Achievements, Agent access, Profiles, Saves and About are not entries of the
  list. About and Agent access go under System; where the others go was left open.
- The icon of Devices says what is inside: a controller, or a controller and a headset in one.

Chosen for what was left open:

- Install folders and Artwork in Library, Achievements in Game settings.
- Profiles and saves as one page in System, since each profile keeps its own saves; Plugins and Browser
  in System too.

## The design

- A page in an entry is a row with its name and icon there (`settings_groups`). A opens it, B goes back to
  that row, then to the list. The trail reads Settings › Network › Wi-Fi.
- Library and Game settings keep their own rows first; the pages stand after the first section, so they
  show as Library opens and its folders and sources follow.
- Search, pins, chords, links and `/settings/open` name the page itself, whichever entry it is in. Saves is
  a section: a search for it opens Profiles and saves on Share saves, and old pins of its rows move there.
- An update shows on the downloads badge of the home, whichever page About is on.

## The icon of Devices

A controller and a headset in one icon were drawn six ways and seen at the size the list has (14 to 17
pixels on the Ally and a phone): the two run together there, and read as a robot, a padlock or a car. They
are apart only from about 28 pixels. Devices has the plain controller, and Controllers inside it a
directional pad.

## The list

1. Appearance
2. Library: its own settings first, then Install folders and Artwork
3. Network: Wi-Fi, LAN, Play online, Streaming
4. Devices: Bluetooth, Controllers, Paired devices
5. Display
6. Audio
7. Performance
8. Game settings: its own settings first, then Achievements
9. Runners: Wine, Emulators
10. System: Profiles and saves, Plugins, Browser, Agent access, About

Presses from the home to the page, on a pad, the shortest way: Wi-Fi 6 before and 8 now, Controllers 8 and
10, Wine 14 and 8. The list went from 23 entries to 10, so the far ones came closer and the near ones cost
opening the entry and the page.

On a phone's height Library's own settings fill the first view, and its pages come after a scroll.
