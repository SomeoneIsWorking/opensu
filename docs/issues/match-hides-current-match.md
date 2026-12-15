---
id: 286
title: Match a different game does not say which game is matched now
status: resolved
created: 2026-12-15
updated: 2026-12-15
---

# Match a different game does not say which game is matched now

Reported 2026-12-15 (Fedora): Match a different game offers other games to match, but nowhere shows
which game the entry is matched to now, so the player cannot tell whether the match is wrong.
Expected: the current match (its title, and its Steam app where it has one) shown with the choice,
on the details page and in Match a different game.


## Reproduced

Hidden run of the installed build (HEAD e3db1788), Tomba! Classic Collection (`own:folder-…`), an
added game: its details page has a "Steam app" fact with the bare id ("None matched" here), and
the Match a different game row under More says nothing. A Steam, Epic or GOG game's page has no
word of its match at all. Match a different game ticks the current match only when the title
search happens to list it, and never names it.

## Cause

`src/library/match_pick.cpp:applyMatchPicks` kept only the picked key, never its title, and
neither `src/ui/game_details.cpp:libraryRows` nor `src/app/game_match_screen.cpp` had a text for
the match in force.

## Fix

- `ShellApp::keepMatch` keeps the pick's title beside it (`matchTitle`), `applyMatchPicks` gives
  it to the game, and `library::matchedText` is the one wording of the match in force: "Hades ·
  Steam app 1145360", "Dino Crisis 2 (USA) · psx box art", a Steam game's own app with its title,
  the bare "Steam app 620" for an app found without a pick, or None.
- The details page's Match a different game row says "Matched now: …" under its label.
- Match a different game says "Matched now: …" under its title, and its first card is the match in
  force, marked and labelled Matched now: moved to the front when the search lists it; a Steam app
  it does not list is added, its name asked of the store (`appdetails`, basic) when not known.

## Proof

Hidden run of this build, Tomba! Classic Collection by the `/details/open` and `/screen/pick`
probes: More's Match a different game row reads "Matched now: Tomba! (USA) · psx box art", and so
does the line under the Match screen's title. Picking Tomba! Special Edition there turns the row to
"Matched now: Tomba! Special Edition · Steam app 2851150", and reopening Match puts that card first,
ticked and captioned Matched now.
