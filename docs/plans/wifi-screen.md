---
id: 338
title: A Wi-Fi screen, and the Wi-Fi signal read from NetworkManager
status: in-progress
created: 2026-12-17
---

# A Wi-Fi screen, and the Wi-Fi signal read from NetworkManager

Asked 2026-12-17 (the ROG Ally): Quick settings showed "Wi-Fi 0%" while the Ally was connected at
56%, and there was no way to see networks, join one or type a password from openSU.

## Why 0%

`device::WifiReader` read the signal from `/proc/net/wireless`. That file comes from the kernel's
wireless extensions (`CONFIG_CFG80211_WEXT`), which the Ally's opensu-os kernel (and OGC and
Bazzite kernels) leave out. The interface was up, so openSU said connected, and with no table row
it said 0%.

## Design

- **NetworkManager owns Wi-Fi** on both the Ally (opensu-os, Fedora Kinoite based) and Fedora, so
  openSU asks it over D-Bus, the way it asks BlueZ for Bluetooth: `host::WifiNetworks`, with
  `makeNetworkManagerWifi` reading `GetManagedObjects` through `busctl` (one call gives the device,
  its link, the access points and the saved connections; each saved connection's network name comes
  from `GetSettings`, read again only when its version changes). The signal is the joined access
  point's `Strength`, the same figure `nmcli` shows.
- **Changes**: `WirelessEnabled` for the switch, `RequestScan`, `ActivateConnection` for a saved
  network, `AddAndActivateConnection` for a new one (NetworkManager fills in an open network's
  settings; a secured one gets `key-mgmt` wpa-psk, or sae for WPA3 only, and its `psk`; WEP gets
  `wep-key0`), `Disconnect`, and `Delete` to forget. Adding and deleting a connection go over
  sd-bus from openSU's own process (`systemNetworkManagerCalls`): the password is never on a
  command line where `ps` would show it, and when NetworkManager wants the administrator, polkit
  asks openSU's own agent, which answers only for openSU's process (a `busctl` child would get no
  prompt).
- **Who a new network is saved for.** On the Ally, NetworkManager's polkit rules let the active
  session switch Wi-Fi, scan and join outright, and save a connection for the user alone
  (`settings.modify.own`), but saving one for everyone (`settings.modify.system`) asks for the
  administrator. So, as nmcli does, a new network is saved for the player alone
  (`connection.permissions` `user:<login>`) unless `GetPermissions` says saving for everyone is
  allowed outright. Forgetting a network saved for everyone (the ones saved before openSU, by the
  installer or the desktop) asks for the administrator's password through openSU's prompt.
- **`app::WifiSession`** reads off the loop and runs one change at a time, like `BluetoothSession`.
  A join keeps going after NetworkManager takes it, so the session follows it at each read (every
  second while it runs): connected to it is success; joining it then dropping, or no sign of it
  after 8 s, or 60 s in all, is failure, told with NetworkManager's reason in plain words (wrong
  password, out of reach, no address), and the connection made for it is deleted so a wrong
  password is not tried again and again.
- **The screen** is a Wi-Fi tab on the Devices screen, first (Devices opens on it), built from the
  same rows: the switch, Connecting while a join runs, Look for networks again, then each network
  (the connected one first, then those in reach by signal, then saved ones out of reach). A joins
  (asking the password on `ui::EntryScreen` with `secret` and the on-screen keyboard, so the pad and
  touch both type), A on the connected one disconnects, X forgets a saved one after asking. The
  radio scans when the tab is reached and every 20 s while it shows.
- **Reached** from Quick settings (a Wi-Fi pin: the switch and Wi-Fi networks, in the default
  System tab and in Customize › Devices), from Settings › Wi-Fi (one row, Wi-Fi networks, with the
  connection as its value) and from the Guide menu's Devices.
- **The status line** takes Wi-Fi from NetworkManager while it has answered; `WifiReader` stays for
  machines without NetworkManager and now says "Wi-Fi" with no figure, instead of 0%, when the
  kernel gives none.
- A hidden run reads Wi-Fi and changes nothing (`makeReadOnlyWifiNetworks`).
- Networks needing an enterprise sign-in (802.1X) join only when already saved: openSU has no page
  for a user name and certificate.

## Progress

2026-12-17: built and tested with fakes (`wifi_networks_test` with canned busctl output shaped like
the Ally's, `wifi_session_test`, `devices_controller_test` for the tab, the password typed as text
and with the pad, forgetting and the Quick settings rows; `wifi_test` for a kernel without the
table).

Seen on the ROG Ally (2026-12-17, ace346671): Quick settings says Wi-Fi 54% where it said 0%,
matching nmcli. Devices › Wi-Fi lists the scanned networks with the joined one first, and Settings ›
Wi-Fi opens it.

Not yet seen on the real Ally: joining a network (the Ally's connection is not changed without the
player's go) and the administrator prompt when forgetting a network saved for everyone.
