# Emulators: "the release listing cannot be read"

Status: open.

The player, 2026-12-06 (ROG Ally, by its log): Emulators shows Cemu: the release listing cannot...

## Observed

The Ally's log, 2026-12-06 17:40: `Cemu: the release listing cannot be read: HTTP 403`, and the same
for Azahar, mGBA, xemu, Xenia Canary and the rest (23 lines since 17:00); Citron answers HTTP 451.

## Expected

Each emulator shows its newest release, or the one last read, and a refusal says what happened.
