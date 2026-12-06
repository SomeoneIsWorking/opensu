# Power profile details

The player, 2026-12-06 (ROG Ally): the power profile should show details such as CPU and GPU TDP
somewhere.
- "I meant that we can list performance stats on the performance page" (2026-12-06, Fedora desktop),
  on seeing the limits put in the Power profile row's note.

## Design

- Beside the Power profile (Quick settings and Settings › Performance), what the profile in force sets:
  the power limits in watts as the firmware holds them now (on the Ally, asus-armoury's sustained,
  slow and fast limits: `ppt_pl1_spl`, `ppt_pl2_sppt`, `ppt_pl3_fppt`), and the platform profile.
- A limit the machine does not have is left out, never shown as 0; on a handheld whose APU shares
  one limit there is no separate GPU figure to show.
- Read from the same place the profile is set through (`host::PowerProfiles`), so what it shows is
  what is in force, whoever set it.

## State

- Built: `host::PowerProfileState::limits` (the armoury's sustained, slow and fast, or PowerStation's
  one TDP) as the Power profile row's note, "30 W · boost 43 / 53 W", in Settings › Performance and
  Quick settings; seen on the ROG Ally. No platform profile figure beside it, since the row's value
  already names it.
