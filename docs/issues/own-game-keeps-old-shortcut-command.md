# An added game keeps its shortcut's old command

Reported 2026-12-04 (Fedora desktop) by `fitgirl-extract`, for the user's Astro Bot (own:10):
"own:10 still launches the OLD command: Painted Wall keeps it in own-games.json ... and
`paintedwall games add <desktop> --title "Astro Bot"` on an existing entry doesn't refresh it, nor
did the library load at 11:05:58Z."

## Observed

`astro-bot.desktop`'s Exec was changed to `env -C ... uv run --frozen python -m astrobot_probe
play`; own:10 in `own-games.json` still held the first Exec, and `/game/launch own:10` at 11:06:58Z
started `python3 .../astrohybrid.py` again, beside the probe's own copy of the game.

## Cause

`src/library/own_games.cpp:Provider::list` builds an entry's game from what `Records` saved when it
was added; a shortcut's command is read once, at `add`, and `add` of a file already added only
renames it.

## Expected

A game added from a shortcut starts the way the shortcut says now: each library load reads it again.
