# Ideas

Maybes the player has raised but not decided. Nothing here is planned; a decided idea moves to
`docs/plans/`.

- A touch layout for shooters that is all keyboard and mouse, with no pad, so a game's prompts
  never flip between the two: a swipe moves the mouse, since a right stick turns worse (Risk of
  Rain 2), and each on-screen control is a key or mouse button. Needs a virtual keyboard and mouse
  on the host, and a key for each control per game.
- A QR code beside the Play online invite and reply codes, so a friend can take a code off a photo
  or another screen without reading it (`docs/issues/invite-code-legibility.md`).

## Friends on the LAN without pairing

Asked 2026-11-18 and put off for a better friend system later: anyone on the LAN with another
profile finds a game playing and asks to join it without pairing first. With it, a checkbox at
launch to play a game without sharing it, so nobody finds it or asks to join. A first sketch, kept
for then:

What an unpaired openSU learns today is `GET /lan/hello` (id, name) and nothing else; every other
route needs a pairing, whose keys sign the requests and seal the stream. The design keeps that and
folds pairing into the join:

- The announcement's TXT record carries the title of the game playing there, if any, and whether
  it takes guests (`playing`, `joinable`): no ids, no profile, nothing an unpaired one can act on.
  An openSU that does not want to be seen playing turns it off in Settings › Network › LAN.
- An unpaired openSU lists it on Home as "<name> is playing <game>", with **Ask to join**.
- Ask to join runs the pairing handshake (`/lan/pair`, the commitment and reveal) with a join
  flag and the game. The host does not show the pairing question: it shows "Let <name> join
  <game>?" to the player, wherever they play it (step 2's passing). Let in pairs the two as
  pairing would and admits the guest; Decline leaves them unpaired.
- A pairing made this way is a guest pairing: it lists nothing, shares no saves, ROMs or profiles,
  and ends with the session unless the player keeps it from the Players list in the Guide.

Its risk is the TXT record: anyone on the LAN can read what a computer plays, so it is on by
default only while a game takes guests.

## Libretro ports of standalone emulators

A libretro core of Eden (Switch) or Cemu (Wii U) would let the built-in runner own input, pacing,
shaders, presets and the Guide for those consoles, as it does for the cores it hosts. Neither exists;
each is a port of a large C++ emulator onto the libretro API (its renderer onto the runner's Vulkan
context, its threads onto `retro_run`), kept in a fork pinned by revision. Until then
`docs/plans/emulator-launch-config.md` sets the standalone builds up per launch.

## Native ports of console games

Fan-made native PC ports built from decompilations exist for some titles; openSU could offer one as
another way to run a game it lists, beside the emulator, on the player's own game data. What exists
for Super Mario Galaxy is in `docs/prior-art.md` ("Native ports of console games").

## Game identity from IDs across stores and ROMs

Asked 2026-11-19 and put off: the title rule (`library::gameTitles`) still links a GOG or Epic copy to
its Steam copy, and a ROM to its game. What would replace it where IDs exist:

- Stores: Wikidata, which needs no key and is CC0, links one game's Steam (P1733), GOG (P2725) and
  Epic (P6278) ids; asked per unmatched GOG or Epic game and kept, so a GOG or Epic copy becomes the
  Steam app it is (`steamAppOf`) and groups by it. IGDB was the other choice and was not taken: it
  needs a Twitch developer key on every machine.
- ROMs: the CRC or serial against the libretro database openSU already downloads, for the canonical
  name, in place of the file name's.

Why it waits: title grouping's real mistakes are fixed (an added game takes art only from its own
Steam app; two Steam apps never group), and a store copy whose title differs from its Steam copy's is
rare.

## A game manifest for copies and saves

Raised 2026-11-20: a file in a game's folder saying which files make the game, where its saves
are (for save sync) and what else it needs, such as the player's ROM a revamped port runs on, so
Copy to this device brings those too. Shape: optional include/exclude over the install folder;
save locations only where Ludusavi's community manifest does not know the game (check its
licence before using it); required files by SHA-1 and size, matched against this device's ROMs
first and fetched from the host's shelf otherwise, placed where the port's setup expects them.
The host's install listing (`docs/plans/lan-game-copy.md`) would carry the manifest beside each
install.

The same manifest could declare the game's controls and multiplayer: its actions grouped into
action sets and layers ("on foot", "menu", "bow equipped"), each with default pad and touch
layouts, and its local seats, split screen and online play. Touch controls that change with the
game's state follow Steam Input's model: the manifest holds every set, and the game names the
active one at run time (one line on openSU's control channel, as Steam's `ActivateActionSet`),
so the overlay swaps layouts; a game that says nothing keeps its one default set.

The player (2026-12-08) asked for tags in the game manifest plan: the manifest also carries the
game's tags (local co-op and the like), which the library's automatic folders read
(`docs/plans/library-folders.md`).

## An openSU distro

The player (2026-11-24) would rather leave Bazzite: install Fedora KDE with openSU on the Ally, or
make an openSU distro of their own (Fedora KDE based, immutable); then (2026-11-26) asked whether
GNOME is the more touch-friendly desktop. Answered: GNOME is the better touch desktop; KDE has the handheld gaming
ecosystem (Bazzite and SteamOS desktop mode, XWayland scaling). Undecided.
The player again (2026-12-06, Fedora desktop), fed up with Bazzite: an openSU distro of our own on
Fedora or CachyOS, with KDE (their preference) or GNOME (better for the Ally's touch screen).
Asked Fedora or CachyOS, the player chose an immutable base (2026-12-06).
The desktop is still open: KDE the player's preference, GNOME for touch.
Installing it: the Ally rebases from Bazzite's image with `bootc switch`, Bazzite left as a boot
entry; an installer ISO for fresh machines. Parked (the player, 2026-12-06): both machines were too
busy for it and the disk too full.
What it holds (the player, 2026-12-06, Fedora desktop): the player's xone driver with soft pairing in the image; openSU
starting the dongle's pairing and disconnecting its controllers; a small desktop-mode app for power,
lights, system updates and the xone driver; openSU's own updater as an app, and the distro's
updater for the image.
Without the rest (the player, 2026-12-06, Fedora desktop): no Lutris, Steam or anything else is
needed; openSU the one place games are added, launched and
played, Steam games through fumarole ([plan](plans/games-see-only-virtual-pads.md)). Not shut
out: people can still install Steam if they want to (the player, the same day); a Steam
installed by the player sees the virtual pads like any other program.
Updating apps apart from the image (the player, 2026-12-06, Fedora desktop): openSU's updates
should not need the whole distro updated each time. So the image holds only what needs root or the kernel (drivers such as xone,
udev rules, the root helper, the session entry); openSU lives outside it, in a versioned
directory its own updater switches between with the previous one kept for a rollback, and updates on
its own schedule; the image updates (bootc) only for the system's parts.
Started (the player, 2026-12-08, Fedora desktop): start the work on the distro and try it on the
Ally.

## Passive stick calibration

The player (2026-11-27) asked for passive calibration, if it can work. A sketch:
calibration that keeps learning from play instead of only from the Calibrate card. Each stick's
ends grow when play pushes it past them, so a stick that never reaches the edge after a card
calibration still does; its rest is re-measured when the stick sits still with no input for a
while (a held, slightly tilted stick must not become the new centre, so the drift it may take is
bounded and it only moves toward readings that hold steady). Triggers learn their end the same way.
It would layer over the card's calibration in `PadCalibration`, per pad, saved as it changes.

## Play online with one code

Raised by the agent 2026-12-22, from Lucent 0919c92: with `ConnectorConfig::relays` set, public Nostr
relays carry the friend's reply, so two players pass one code instead of two when a reply is needed
(`src/online/meeting.cpp`, `Meeting::configOf`). A relay cannot read the reply, but sees both players' IP
addresses and that they belong together, so Play online would say so or offer it as a choice.
LF2 v0.5.1 ships with it on: a friend joins past a firewall that drops unasked UDP through a lab relay; no
meeting between two homes has been shown. It needs Lucent f57c7d2 or later.

## The PS1 BIOS from Sony's PS3 system software

Moved here 2026-12-23 from issue 20 (`docs/issues/bios-provisioning.md`, which has the file's place, sizes and
checksums): a separate tool that takes `ps1_rom.bin` out of Sony's own update on the player's press. Every PS1 game
tried runs under HLE, so it waits for one that does not.
