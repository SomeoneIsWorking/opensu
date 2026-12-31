---
id: 623
title: A game with only LAN co-op is played together from one computer, each player on their own screen
status: planned
created: 2026-12-29
---

# A game with only LAN co-op is played together from one computer, each player on their own screen

Raised 2026-12-29: a game whose co-op works only over a LAN could be offered for co-op through streaming. The host runs it a
second time for the friend, with a screen and sound of its own streamed as remote play streams any game, and the two copies
meet as over a LAN. The open worry is games that need Steam for this. Nucleus Co-op puts Goldberg in Steam's place there;
openSU would rather not.

## What the player sees

- A game known to have LAN co-op offers **Play together, each on their own screen** beside Play together, to a paired openSU.
- Both get the whole picture and their own sound, controller, settings and saves. One hosts in the game's own menu, the other
  finds it there.
- The page says beforehand when the computer is likely too weak to run it twice, from what one copy uses.

## How

- **Two runs of one install.** The game's folder is shared and never copied. The second run has a prefix and saves of its own,
  the friend's profile. Two games at once is plan [concurrent-games](concurrent-games.md); a guest's launch while the host
  plays is what it leaves out today.
- **Screen, sound, controls:** a headless Gamescope, sound sink and pad for each run, as remote play has for one.
- **The LAN between them.** Two programs on one machine often want the same port, and many skip their own address. Each run
  gets a network space of its own with its own address on a small bridge, where broadcast works, and the internet as before.
  No root: user namespaces, tried first with a stand-in game that asks by broadcast.
- **Games that refuse a second copy** through a lock inside Wine are apart already, by their prefix. A lock in the game's own
  folder is a write into a layer of that run only.
- Which games have it: PCGamingWiki's and IGDB's LAN co-op marks, then a list of those shown working.

## Games that need Steam

- No stand-in that says "owned" to everybody or makes up an account. That stays ruled out
  ([Steam without the client](../issues/steam-without-the-client.md)).
- A game that has a LAN mode of its own and asks Steam only whether it is owned: one account and one copy bought is two runs
  at once. What Steam allows there is to be read before it is offered.
- A game whose co-op goes through Steam's lobbies needs two real accounts that both have it. The friend signs in with a QR code
  on their phone, for that run only; nothing of the sign-in stays on the host. It needs lobbies and Steam's networking in
  fumarole, which it answers as not available today.
- When the friend has the game and a computer that runs it, both play on their own: no stream is needed.
- Split screen (Play together today) is no replacement: it divides the picture, and a whole screen each is the point of this
  plan (2026-12-29). Resident Evil 5 got its split screen back in 2023, so it still counts as a game to do here.

## Order

1. A guest's run beside the host's own game, two screens, no network between them.
2. The network between them, with the stand-in game, then one game without DRM that has LAN co-op.
3. The offer on the page and the list.
4. Steam's lobbies in fumarole, a plan of its own.

## First real game: COGBox (Gears of War)

Asked 2026-12-31: Gears of War in COGBox is the first real game after the stand-in one. One copy is played at the PC, a second on
the same PC is streamed to the Ally. Only openSU changes; COGBox is shelved and stays as it is.

- It has co-op over System Link and no copy protection.
- It hosts on network port 1000, which Linux keeps from ordinary programs. In a network space of its own that is no obstacle: tried
  2026-12-31 on the PC without root, `unshare -Urn` lets the lowest free port be set to 0 there and a program bound port 1000. A bridge and
  a cable between two such spaces can be made there as well. The game itself has not been tried.
- Its settings, saves and logs lie in its own folder. The second run writes into a layer of its own over that folder, so the player's
  saves are never touched. Its launcher shows disc images as read-only folders (`Gears1/game/disc`, with a lock file beside it), which
  the second run has to manage inside that layer.
- openSU knows one entry for it, the launcher; the game starts from it, so the second run is the launcher as well.
- Memory: not measured, since no run of it is recorded. The PC has 16 GB. To be read from the game's scope (`MemoryPeak`) in its
  first run, then judged for two.

## What works today (2026-12-31)

- Step 1: several games run at once for the player at the computer ([concurrent-games](concurrent-games.md), done), and remote play
  gives one guest's game a headless Gamescope, sound and pad of its own. A guest's game beside the host's own is refused: openSU says a
  game is already running, and offers a guest a game only while it runs alone.
- Step 2: nothing of it.
