---
id: 652
title: Pairing an Xbox pad over Bluetooth fails with "Authentication Failed"
status: investigating
symptom: Settings › Devices › Bluetooth on the Ally shows an Xbox controller, and Pair ends in authentication failed
state_items: S003
tags: bluetooth, pairing, ally
created: 2026-12-30
updated: 2026-12-30
---

# Pairing an Xbox pad over Bluetooth fails with "Authentication Failed"

Reported 2026-12-30 (Ally).

## Cause

`Bluez::pair` called `Device1.Pair` through `busctl` with no agent. BlueZ asks the asker's agent to
confirm such a pad and refuses the pairing when there is none (`new_auth() No agent available for
request type 2`). A desktop's own agent answers there; openSU's session has none.

## Fix

`host::pairOnSystemBus` asks for the pairing and answers BlueZ on one connection: yes for the device
the player picked, no for any other.

Left: a pad paired from openSU on the Ally.
