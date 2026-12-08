---
id: 198
title: Bluetooth scans while its page is open
status: done
created: 2026-12-03
---

# Bluetooth scans while its page is open

Asked 2026-12-03 (Fedora desktop): scanning can stay active whenever this menu
is open (with Bluetooth on), plus a restart-scanning action, since scanning sometimes gets
stuck

## Status

Built (2026-12-08), shown on Fedora: the scan row reads Scanning as the tab opens, Restart scanning is under it, and the Controllers tab ends the scan. `BluetoothSession::poll` with `BluetoothInterest::Scan` (the Devices
screen on its Bluetooth tab) starts a scan when the adapter is on and none runs, again after
`bluetoothctl`'s 60 s, and ends it when the tab or page leaves or the adapter goes off. The
Bluetooth tab shows "Scanning for devices" (Scanning, Starting, or Not scanning with the reason) and
a Restart scanning row. Tested with fake BlueZ (`bluetooth_session_test`,
`devices_controller_test`); not yet seen on the real adapter. Fixes
[bluetooth-scan-two-presses](../issues/bluetooth-scan-two-presses.md).

## Asked for

- While the Bluetooth page is open and Bluetooth is on, it scans; no start or stop button.
- A Restart scanning row, for when the scan gets stuck.
