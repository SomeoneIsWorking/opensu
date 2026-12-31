# LAN

With LAN on, openSU finds the other openSUs on your network, pairs with the ones you accept,
lists their installed games in your Library under their names, can keep your saves the same on
both, plays their games here: the game runs over there and streams to this screen (remote
play), and copies their ROMs into this openSU, so a phone can play the games on your PC.

LAN is an integration, off until you add it from Library's Add page
([stores.md](stores.md#integrations)). Finding other openSUs works on Linux with Avahi running
(`avahi-daemon`, on by default on most desktops), on Android over Wi-Fi, on macOS through Bonjour
and on Windows 10 version 1809 or newer through Windows' own DNS client.

- macOS asks once whether openSU may find devices on your local network. Allow it, or turn it on
  later in System Settings › Privacy & Security › Local Network.
- Windows asks once whether openSU may be reached on your network. Allow it for private networks;
  otherwise the other openSUs find this one but cannot reach it.

## Pairing

1. Turn LAN on on both openSUs.
2. On one of them, open Settings › Network › LAN. The other one is listed under *Found here*; press Pair.
3. Both screens show the same six-digit code. On the other openSU, a question asks whether to
   pair. Accept only if it shows the code you see here; Decline is the default.

Once paired, each openSU lists the games installed on the other one. In Library they are a
launcher named after that openSU, with its covers. They are not on Home unless you add one
([Home and Library](controls.md#home-and-library)). The tile says
whether that openSU is Online or Offline. While it is off the network its games stay only under
its tile, where Play says so; Home, All games, search and other games' versions leave them out
until it is back. They are checked again every minute.

Settings › Network › Streaming › **Host games for other devices** decides whether the paired openSUs list
and play this one's games. Turned off, it only plays theirs: they drop its games from their Library
and it refuses to start one for them. A handheld that only ever plays games from your PC keeps it
off. While it is on, this device does not go to sleep, so the others can reach it; its screen
still dims and turns off as the system says.

## Settings › Network › LAN

- **Name**: how other openSUs list this one. It is the computer's name until you change it.
- **Found on the LAN**: whether others can find this openSU, and the port it listens on (7312
  unless `OPENSU_LAN_PORT` says otherwise; [environment.md](environment.md)). Allow that port in
  your firewall for other machines to reach it.
- **Found here**: other openSUs on the network you have not paired with.
- **Paired**: the ones you have. Remove forgets the pairing here and tells the other openSU to
  forget it too. Its games leave Library on both sides. Pairing again shows a new code.
  Under each, **Lets <name> copy from here** (games, ROMs and BIOS files), on when you pair. While
  this openSU hosts games for other devices, a paired one also starts, continues, closes and
  installs games here, and closing this openSU's window leaves it running.
- **Profiles on <name>**: under each paired openSU, its profiles. **Copy** asks it for a copy
  of one; the other openSU asks its player, as pairing does. Allowed, the copy is a profile here
  linked with it ([Shared saves](#shared-saves)).
- **ROMs on <name>**: under each paired openSU, its ROMs to copy here
  ([Importing ROMs](#importing-roms)).

## Copying a store's sign-in

A device that plays Steam games through fumarole can take the Steam sign-in of a paired openSU
instead of signing in again:

1. On the device without it, open Library › Add › Steam (choose fumarole if asked). The sign-in
   page lists **Copy from <name>** for each paired openSU on the network.
2. Pick it. The other openSU asks its player "<name> asks for your Steam sign-in"; Decline is the
   default. This device waits until it is answered; Back stops waiting.
3. Allowed, fumarole here signs in with it, and Steam is added. Declined, unanswered for two
   minutes, or refused (that openSU has no fumarole, or no Steam sign-in: neither its fumarole's
   nor its Steam client's), the page says why and stays on the sign-in choices.

The sign-in crosses the network only sealed for the paired device, and is never written to a log.
Allow it only for your own devices: they can then play your Steam games.

Epic and GOG sign-ins copy the same way: Library › Add › Epic or GOG lists **Copy from <name>**
beside the store's own page. That openSU must be signed in to the store itself. Both devices need an
openSU version that has this.

## Importing ROMs

1. Open Settings › Network › LAN › **ROMs on <name>**, or Library's **Import from a PC on your network**
   tile, which opens that page when one openSU is paired, asks which when there are several, and
   opens Settings › Network › LAN to pair one when there is none. Its consoles are listed with how many games
   each has and their size.
2. Open a console and pick games, or **Whole console**. Back shows how many are picked.
3. When that openSU has a BIOS file the emulator here lacks for those consoles, it is listed under
   **BIOS**. One the emulator needs is on; turn on any other you want.
4. Press **Import**. The games go into the first ROM folder this openSU can write, in the folder it
   already has for that console, else one named as on the other openSU. With no such folder,
   openSU asks you to pick one (on Android, the system's folder picker); it is added to your ROM
   folders.

Each game shows its progress and the total under **Importing**. A game appears in your Library as
soon as it arrives. Each file is checked against the other openSU's copy before it is kept.

One game can be copied from its own page too: **Copy to this device** on a paired openSU's game.
A ROM comes over with the BIOS files its emulator needs and lacks here. An installed game comes
over as its whole folder and is taken over by the store here: a GOG game by openSU's own GOG
installs, an Epic game by legendary's import, a game from a games folder into your first games
folder. A Windows build comes to any
desktop; a Linux or Mac build only to the same OS. The row shows the progress and goes once the
game is here. The copy is also on the Downloads page, with its progress and **Cancel**, which
removes what it copied so far; pressing Copy to this device again while it runs opens Downloads, and so
does pressing it while a store here installs the game; Install is refused while a copy runs. An
Epic game finishes on the Downloads page.

A Steam game has no copy of its own: press **Install**. An install or update through fumarole takes
the game's files from a paired openSU that has the same build installed, is on the network and lets
this one copy from it, and only the rest from Steam. The download then says **from <name>**. Every
piece is checked against Steam's list, so an older or modded copy there does no harm.

- If the connection drops or the other openSU closes, the game waits and goes on from where it
  stopped once it is back. **Stop importing** drops what has not arrived.
- Only the files the other openSU lists in its ROM folders, and its BIOS files, can be copied.
  Nothing else on that computer can be asked for.
- An Android openSU can import, but does not offer ROMs from a folder picked through the system
  picker.

## Shared saves

Saves follow a profile ([profiles.md](profiles.md)). A profile copied from another openSU is
linked with it, and only a linked profile's saves are shared with it. For a game installed on both
openSUs, the saves of the emulator it starts with follow the profile you play as:

- Before the game starts, openSU takes the other one's saves if they are newer ("Syncing ...'s
  saves first").
- After the game ends, the other openSU takes yours.
- The game's details page says how its saves stand under **Saves**: In sync with Desk, Newer on
  Desk, Conflict with Desk, Desk cannot be reached, or This profile is not linked with Desk.
  **Sync saves now**, on its Game settings page, syncs at once.
- If you played on both since they last synced, nothing is replaced. The row says **Pick which
  save to keep** and shows each side's date and size. B cancels.
- The saves replaced are always backed up first, as Copy saves does, under
  `~/.local/state/opensu/save-backups/profiles/<profile>/<console>/<game>/<emulator>/<time>/`.
- Nothing is replaced while that emulator runs. Close it and sync again.

Switch games match across emulators by title, so Eden on one openSU and Ryujinx on the other share
a save. Other games match by ROM name on the built-in emulators.

## Remote play

The openSU that hosts can run with no window. While **Host games for other devices** is on, closing
its window hides the window instead of quitting, and openSU keeps serving its library and remote
play. On Linux and Windows its icon is in the tray for as long, with **Show openSU** (or
**Hide openSU**) and **Quit openSU** in its menu; on a Mac a click on its Dock icon shows it again. Games
started from another device while it is hidden run there unseen and still stream. On Linux the tray needs
the desktop's StatusNotifierItem host (KDE Plasma has one; GNOME needs the AppIndicator
extension); without it the window's close quits openSU as before.

A game's page lays out this device's versions as if no other openSU had it: Play, Install and
the versions are this device's. Each other openSU's copy gets its own rows below Play: **Play on
Desk: DuckStation**, and **Copy to this device** while none is installed here. The facts say
where else it is ("Also on: Desk"). A ROM there that it can run with more than one emulator has
one Play per emulator. A game only other openSUs have plays there from its Play button. So does one
that is not installed here while another openSU that has it can stream it: Play on Desk comes first and
Install after it.

Press Play on another openSU's game in Library. That openSU starts the game and sends its picture
and sound here, and your controller, keyboard and mouse play it. A card says what it waits for until
the picture comes, with Cancel; a host and guest with no video format in common end there and say so.
While that openSU plays a game, its launcher in Library says **Playing <game>**. The game's page says where it runs and
on which device it is played ("Running on Fedora, played on Ally"), and starts with **Join**: a seat of your own beside
the others, once the one playing lets you in. **Continue here** under it moves the game to this device where it is.
A full game has no Join, and one this device plays has **Resume**. In a tile's menu and in Now playing one button,
**Join or continue**, asks which of the two you want. Asking that openSU for another of its games asks the same, and **Close it and
play** closes the one running (a game on a libretro core is saved first) and starts the one you asked
for; closing a game another profile plays asks you once.
An Android guest decodes H.264 and HEVC only, so a Linux host needs a driver that encodes them (on
Fedora, RPM Fusion's `mesa-va-drivers-freeworld`).

- The openSU with the game runs on Linux, as a session in Gamescope (openSU's own session, or
  `opensu` started inside `gamescope`). Otherwise its games are still listed, each saying why that
  openSU cannot stream it. The one you play on can run Linux, Windows or macOS. Android lists no
  other openSU's games.
- A wired network gives the best picture: up to 200 Mbit/s for busy games. Over Wi-Fi the two
  ends settle on a hardware codec at up to 40 Mbit/s and a picture no longer than 1920 pixels,
  which the device playing scales to its screen.
- Allow UDP in your firewall between the two computers: each session uses a free UDP port on the
  openSU that has the game.
- The game plays over there as your profile when it is linked with that openSU
  ([profiles.md](profiles.md#profiles-on-the-lan)), and keeps its saves; otherwise as that
  openSU's first profile.
- On a touchscreen, the touch controls show over the game as the game's Touch controls setting
  says, here in Game settings: Dynamic hides them at your controller's first press and brings them
  back at a touch, Always keeps them, Never never shows them; Touch controls size sizes them. A
  laptop's or a Mac's trackpad is no touchscreen. Touch layout picks them: Auto shows a full
  gamepad (two analog sticks, d-pad, A B X Y, bumpers, triggers, Back and Start), or for a Steam
  game whose store tags say so the Shooter (a first or third person shooter), Racing or
  Platformer, whichever of those tags players voted most; pick another layout for the game in
  Game settings. **Shooter** plays a PC game with keys
  and a mouse instead of a pad, so its prompts stay on the keyboard: a stick for WASD, Jump, Crouch,
  Reload, Use, Fire, Aim, Sprint, Q, G, Tab and Esc, and a swipe on the right half of the screen
  moves the mouse to aim. Keys and the mouse reach a game whose host has an X display.
- Every Play that streams a game from another openSU (the details page, More, a tile's menu)
  shows the icon of the library it plays from there, then the stream icon.
- While you play, a meter in the top right corner shows the stream: the picture's latency from
  the other openSU's screen to yours, the network's round trip (ping), the bitrate, the frames a
  second and any frames lost, with a dot that is green, amber or red as the stream goes. Settings › Network ›
  LAN › **Stream meter** turns it off.
- Guide opens this openSU's menu. **End remote play** closes the game over there; anything it has
  not saved is lost.
- The other openSU runs one game at a time. While a different game runs there, it refuses.

### Playing together

Up to four openSUs can play one game at once, each with its own controller as its own player.

- Press **Join** on the page of the game another openSU is running. Its player is
  asked to let you in, on the device they play it on: that openSU's own screen, or the device they
  continued it on. You wait until they answer, up to two minutes. Join never takes anyone's place,
  also when you both play as the same profile.
- Or the player there invites you: open the Guide in the game and pick **Invite to play**, then the
  openSU. It is asked **Play with** that openSU, and **Join** starts playing. An invitation lasts two
  minutes.
- **Players** in the same Guide shows who has joined, each with **Kick**.
- To carry on from another device, play as a profile linked with the one in the game and open the
  game in Library: **Continue here** moves you there without asking the
  other device. The game goes on; the other
  device says **Continued on** this one. It works for a game started at that openSU too, whose
  screen keeps showing it.
- If your device drops out, your place is kept for two minutes and that profile can come back
  from any device.
- Everyone sees that openSU's picture. The controller is yours alone; only the openSU the game
  was started for also plays it with a keyboard and mouse.
- The saves are the profile's the game was started as. Nothing syncs to you.
- **Leave game** in the Guide takes you out and the game goes on. A game started for a guest
  is suspended when its last guest leaves or drops out, and goes on where it was with **Resume** on
  its page, on that device or on the openSU it runs on. **Close game** there closes it. It does not
  outlast a restart of that openSU, and a game started through the Steam client closes instead.
- Settings › Network › Streaming › **Suspend idle streamed games**, on the openSU the game runs on,
  suspends a game nobody has touched for 15 minutes, or another time, or never. The device it is
  played on says so a minute before, and any button keeps the game going. A game played on the device
  itself has a time of its own, off at first: Settings › Performance › **Suspend idle games**.
- Triggers are on or off, not pressure-sensitive, and the game uses the default controls, not a
  mapping you made for it.

## Playing a game together

On a GBA game's details page, Play with <name> asks a paired openSU to play it linked. It needs the
same ROM there, and the mGBA link core (openSU ships it on Linux). Each of you plays as your own
active profile on your own screen; each hands the other a copy of your save for the session and keeps only your own afterwards. The game
ends for both when one leaves. A cartridge with a clock, as the Pokémon games have, shows the time
and zone of whoever asked on both screens for the session, and your own again in single play. Save
state still works; Load state, Reset and Save and close do not
while you play. See [the built-in runner](libretro.md).

## What is shared, and with whom

- An openSU you have not paired with learns only this one's name. Everything else is refused.
- A paired openSU sees the titles, covers and own icons of your installed games, what each runs as (its
  console or platform, its store, the emulators that can run it) and whether this openSU can
  stream now, the ROMs in your ROM
  folders and the BIOS files for their consoles (and can copy them), your profiles' names and
  colours, and the saves of the profiles linked with it, nothing more. It can start one of those games here to play it remotely;
  this screen then shows a notice naming it.
- Pairings are kept in your desktop's keyring when there is one, otherwise in an owner-only file
  in openSU's config folder.
- What is sent between paired openSUs, remote play's picture, sound and input included, is
  encrypted and signed with the pairing's secret. Someone
  else on the network can see that two openSUs talk and how much, but not the games or saves, and
  cannot ask in a paired openSU's name or change its answers.
- Accept a pairing only when both screens show the same code. That check is what keeps someone
  else on the network out of the middle.
- The two computers' clocks must agree to within two minutes.
