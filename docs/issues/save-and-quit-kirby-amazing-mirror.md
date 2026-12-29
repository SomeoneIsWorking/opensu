---
id: 604
title: Save and Quit did not work for Kirby & The Amazing Mirror
status: resolved
symptom: Save and Quit in the game menu does not bring the game back where it was left
state_items: []
tags: []
created: 2026-12-29
updated: 2026-12-29
---

# Save and Quit did not work for Kirby & The Amazing Mirror

Reported 2026-12-29 (Game Boy Advance, built-in core). Not reproduced yet.

Seen in the Ally's log for the night of 2026-12-28: Save and close, then two more starts that did not go on from there.
Reproduced on Fedora with the European game: the state was written, and the next start refused it with "The save changed
since" and removed it.

Cause: `src/retro/resume_state.cpp:ResumeState::resume` compared the state's save checksum with all of the core's save
RAM. mGBA gives 128 KiB until a game shows its save type and 32 KiB afterwards, so a state taken in play never matched at
the next start. It hit the games on mGBA whose save type it has to find out, not Kirby alone; other cores' save RAM keeps
its size.

Resolved 2026-12-29: the state is compared with the save as it was loaded (`SaveMemory::loaded`). `retro_runner` runs
Save and close three times over on a core that learns its save size late. The place lost that night cannot be brought
back: the refused state was removed; the game's own save is there.

Looked at on the Ally with the American game and the player's library kept apart: Save and close at the title, Play again,
and the title was there at once instead of the game's boot.
