---
id: 196
title: Bluetooth's scan button takes two presses
status: resolved
created: 2026-12-03
updated: 2026-12-08
---

# Bluetooth's scan button takes two presses

Reported 2026-12-03 (Fedora desktop): Bluetooth's scan button takes two presses to switch
to Scanning, press to stop, and the same when stopping

## Observed

On the Bluetooth page, the first press of the scan button does not change it; the second turns it to
"Scanning, press to stop". Stopping takes two presses as well.

## Expected

One press starts the scan and the button says so; one press stops it.

## Status

Fixed (2026-12-08). Shown on Fedora: opening Devices › Bluetooth shows "Scanning" at once with BlueZ discovering and devices arriving; leaving the tab ends the scan. Tested through `bluetooth_test`, `bluetooth_session_test`
and `devices_controller_test` with fake BlueZ; not yet seen on the real adapter.

## Cause

`src/app/bluetooth_session.cpp:BluetoothSession::toggleScan` labelled the button from BlueZ's
`Discovering`, read right after the change; `Bluez::startDiscovery` only spawns `bluetoothctl` and
`stopDiscovery` only ends it, so that read still had the old value until BlueZ caught up, and a second
press found the held scan already there (or already gone) and only read again. A held scan that ended
after its 60 s also stayed in `scan_`, so Start did nothing after that.

## Fix

The scan state is the backend's own: `BluetoothState::scanning` is whether `Bluez` holds a
`bluetoothctl` that still runs (`Holder::running`), true from the moment `startDiscovery` returns, and
a finished one is replaced on the next start. With the user's design in
[bluetooth-scan-while-open](../plans/bluetooth-scan-while-open.md) the button is gone: the page
scans while its tab shows and the adapter is on, and Restart scanning ends and starts it.
