---
id: 308
title: See what is running where, and resume, take over or close it
status: done
created: 2026-12-15
---

# See what is running where, and resume, take over or close it

Asked 2026-12-15 (Fedora PC): the user starts a game on the PC, turns the TV off and picks up
another device to carry on remotely, but nowhere shows the game running on the paired PC. The same
place should show a game running on this device itself (after going back to the library during
play), so every running game and where it runs is visible, with taking it over or closing it.

## Design

- One "Now playing" place, reachable from Home and from the Guide, listing every running game this
  openSU can see: its own (local) and each paired device's, with the device's name, the game's
  cover, how long it has run and who is playing (a guest's seat or nobody).
- Per entry: Resume (local) or Play here (stream it from the paired device), Take over (plan 283,
  d5b4a7da's seat take-back), and Close, each offered only when the pairing's permissions
  (plan 164) allow it.
- A game running on a paired device also shows on its library tile, so it is found from the library
  too.
- Feeds from what already exists: the host's listing (`Listing::control`, `Game::hostControl`)
  and the local Handoff state; no second source of running state.

## Later: any device acts on any other (2026-12-19, Fedora)

Ideas the user raised after the busy-host refusal (issue 357), not yet designed:

- What a remote player sees and can do while the host downloads something for the game it asked
  for (an emulator, a core, the game itself): progress, cancel, wait.
- A third device moves a save between two others: syncing the Ally's save to Fedora from the Mac.
- A third device chooses where a game shows: start a game on Fedora from the Ally, played on an
  Android TV's openSU (openSU is not on the TV yet).
- The same through a Chromecast: the Ally picks the game and holds the pad, Fedora runs and
  encodes it, the Chromecast only shows the picture. Frog Cast (`wails-cast`) already finds and
  drives Chromecasts and downloads remotely. Its receiver is Shaka Player on the user's Vercel host;
  Shaka's buffered DASH/HLS (1–3 s even in its low-latency modes) is too slow to play, so a game
  needs a second receiver page there that plays a WebRTC stream.

## Progress

- 2026-12-16: a paired device's running game is the one its listing names players for
  (`library::runsOnItsHost`); `ShellApp::runningGames` puts those in `RunningGames::paired`, so the
  game leads every list (plan 309's running band). Shown 2026-12-16: Kirby & the Amazing Mirror
  started on Fedora put the Ally's Kirby tile first on its Home, and closing it there put Home back
  as it was.
- 2026-12-16: built the Now playing page (`NowPlayingController`, `NowPlayingScreen`), reached from
  Guide › Now playing and from the top bar's Now playing badge, which shows while a game runs here
  or on a paired openSU. Each entry: cover, title, "Here" or "On <device>", how long it has run
  (a paired openSU's listing now says since when, `ListedGame::since`, set by
  `SharedLibrary::playing`; here from `GameLaunch::started`), and who plays it (profile names, or
  "a profile not here"). Resume (here), Play here (paired, through the normal launch path, so
  `BusyHost` asks when another profile plays it), Close after a question (here
  `closeRunningGame`; paired through `BusyHost::closeThere`, offered only to the profile playing it
  or where that openSU gives control). A paired running game's tile carries a play mark in its
  top-left corner. Take over still waits for plan 283.
  Shown 2026-12-16 on Fedora (hidden run, Kirby & the Amazing Mirror): the top bar showed the Now
  playing badge while it ran; Guide › Now playing showed its cover, "Here · Just started" and
  "Played by Player 1" with Resume and Close; Resume brought the game back; Close asked first, and
  confirmed it closed the game and the badge went away. A paired openSU's entry, its close and the
  tile's mark are covered by `now_playing_controller_test`.

- Shown 2026-12-23 between two paired hidden openSUs: the guest's Now playing lists the host's game
  with Play here and Close, and Close ended it on both sides.
