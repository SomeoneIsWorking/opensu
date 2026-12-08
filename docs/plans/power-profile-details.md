---
id: 235
title: Power profile details
status: done
created: 2026-12-06
---

# Power profile details

The player, 2026-12-06 (ROG Ally): the power profile should show details such as CPU and GPU TDP
somewhere.
- "I meant that we can list performance stats on the performance page" (2026-12-06, Fedora desktop),
  on seeing the limits put in the Power profile row's note.

## Design

- Settings › Performance lists what the machine runs at now under Now, read again each second
  while the page is shown: Power draw (an APU's package power, amdgpu's PPT), Battery draw while it
  discharges, CPU (clock averaged over the cores, Tctl), GPU (clock, load, temperature, and a
  discrete card's own draw), Fans; then under Limits the limits in force (the ROG Ally's sustained,
  slow and fast boost; PowerStation's one), whoever set them (`host::PowerProfiles`).
- A reading the machine does not have is left out, never shown as 0. The Z1 Extreme's own split of
  CPU and GPU power (`gpu_metrics`) is not shown: its CPU figure is unset and its GPU and core
  figures add up to more than the package's, so they would mislead.
- All of it is readable without root; the root helper only writes the limits.

## State

- Built (`host::PerformanceSensors`, `SystemControls` Readings rows, `SettingsController::service`
  reading again each second): seen on the ROG Ally (Power draw 12 W, CPU 2.0 GHz · 74 °C, GPU
  800 MHz · 12% · 57 °C, fans 4100 / 2800 rpm, limits 30 / 43 / 53 W, changing between frames 3 s
  apart) and on the Fedora desktop (a discrete RX 6700: its draw in the GPU row, no package power).
