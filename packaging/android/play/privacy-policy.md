# openSU privacy policy

Effective 22 December 2026. This policy covers the openSU app for Android and Android TV from Google Play.

openSU has no account, no advertising, no analytics and no crash reporting. Its developer runs no server that
the app talks to and receives no data from it.

## What stays on the device

Settings, player profiles, play times, the list of games, saves and the keys of paired devices are kept in the
app's own storage. Uninstalling openSU deletes them. openSU reads the game folders you pick and nothing else in
your files.

## What openSU sends, and to whom

- **Covers, names and details.** To find a game's cover, name and description, openSU asks public game
  databases: Steam's store, libretro's thumbnail and name lists on GitHub and libretro.com, and GOG. Such a request
  carries the game's name, and, as every internet request does, your IP address.
- **SteamGridDB**, only if you connect it: the game's name and the API key you gave.
- **Free game offers.** openSU reads Steam's, Epic Games' and GOG's public lists of free games from time
  to time, leaving adult-only games out. For an offer it may look up that offer's own name there.
- **Paired devices.** Devices you pair with a code exchange game lists, pictures, saves, player profiles,
  controller input, game picture and sound directly. This traffic is encrypted between the two devices and
  passes through no server.
- **Save sync**, only if you set it up: saves are copied to the WebDAV server you name.
- **Finding devices.** While LAN is on, openSU announces this device's name on the local network.

Each service named above handles requests under its own privacy policy.

## Other apps

openSU reads which apps are installed to find emulator apps it can start. The list does not leave the device.
A game you start in another app is handed to that app.

## Children

openSU is not directed at children.

## Changes and contact

Changes are published with a new date in openSU's repository, https://github.com/SomeoneIsWorking/opensu,
where questions can be asked under Issues.
