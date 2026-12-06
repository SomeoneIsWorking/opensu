# Power profile details

The player, 2026-12-06 (ROG Ally): the power profile should show details such as CPU and GPU TDP
somewhere.

## Design

- Beside the Power profile (Quick settings and Settings › Performance), what the profile in force sets:
  the power limits in watts as the firmware holds them now (on the Ally, asus-armoury's sustained,
  slow and fast limits: `ppt_pl1_spl`, `ppt_pl2_sppt`, `ppt_pl3_fppt`), and the platform profile.
- A limit the machine does not have is left out, never shown as 0; on a handheld whose APU shares
  one limit there is no separate GPU figure to show.
- Read from the same place the profile is set through (`host::PowerProfiles`), so what it shows is
  what is in force, whoever set it.

## State

- Not built.
