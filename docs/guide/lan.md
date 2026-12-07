# LAN

With LAN on, Painted Wall finds the other Painted Walls on your network, pairs with the ones you accept,
lists their installed games in your Library under their names, can keep your saves the same on
both, plays their games here: the game runs over there and streams to this screen (remote
play), and copies their ROMs into this Painted Wall, so a phone can play the games on your PC.

LAN is an integration, off until you add it from Library's Add page
([stores.md](stores.md#integrations)). Finding other Painted Walls works on Linux with Avahi running
(`avahi-daemon`, on by default on most desktops), on Android over Wi-Fi, on macOS through Bonjour
and on Windows 10 version 1809 or newer through Windows' own DNS client.

- macOS asks once whether Painted Wall may find devices on your local network. Allow it, or turn it on
  later in System Settings › Privacy & Security › Local Network.
- Windows asks once whether Painted Wall may be reached on your network. Allow it for private networks;
  otherwise the other Painted Walls find this one but cannot reach it.

## Pairing

1. Turn LAN on on both Painted Walls.
2. On one of them, open Settings › LAN. The other one is listed under *Found here*; press Pair.
3. Both screens show the same six-digit code. On the other Painted Wall, a question asks whether to
   pair. Accept only if it shows the code you see here; Decline is the default.

Once paired, each Painted Wall lists the games installed on the other one. In Library they are a
launcher named after that Painted Wall, with its covers. They are not on Home unless you add one
([Home and Library](controls.md#home-and-library)). The tile says
whether that Painted Wall is Online or Offline. While it is off the network its games stay only under
its tile, where Play says so; Home, All games, search and other games' versions leave them out
until it is back. They are checked again every minute.

Settings › LAN › **Share games here** decides whether the paired Painted Walls list and play this
one's games. Turned off, it only plays theirs: they drop its games from their Library and it refuses
to start one for them. A handheld that only ever plays games from your PC keeps it off.

## Settings › LAN

- **Name**: how other Painted Walls list this one. It is the computer's name until you change it.
- **Found on the LAN**: whether others can find this Painted Wall, and the port it listens on (7312
  unless `PAINTEDWALL_LAN_PORT` says otherwise; [environment.md](environment.md)). Allow that port in
  your firewall for other machines to reach it.
- **Found here**: other Painted Walls on the network you have not paired with.
- **Paired**: the ones you have. Remove forgets the pairing here and tells the other Painted Wall to
  forget it too. Its games leave Library on both sides. Pairing again shows a new code.
  Under each, two switches, both on when you pair: **Lets <name> control games here** (start games
  here, continue or close the one running; off, it can only ask to join) and **Lets <name> copy
  from here** (games, ROMs and BIOS files).
- **Profiles on <name>**: under each paired Painted Wall, its profiles. **Copy** asks it for a copy
  of one; the other Painted Wall asks its player, as pairing does. Allowed, the copy is a profile here
  linked with it ([Shared saves](#shared-saves)).
- **ROMs on <name>**: under each paired Painted Wall, its ROMs to copy here
  ([Importing ROMs](#importing-roms)).

## Copying the Steam sign-in

A device that plays Steam games through fumarole can take the Steam sign-in of a paired Painted Wall
instead of signing in again:

1. On the device without it, open Library › Add › Steam (choose fumarole if asked). The sign-in
   page lists **Copy from <name>** for each paired Painted Wall on the network.
2. Pick it. The other Painted Wall asks its player "<name> asks for your Steam sign-in"; Decline is the
   default. This device waits until it is answered; Back stops waiting.
3. Allowed, fumarole here signs in with it, and Steam is added. Declined, unanswered for two
   minutes, or refused (that Painted Wall has no fumarole, or no Steam sign-in: neither its fumarole's
   nor its Steam client's), the page says why and stays on the sign-in choices.

The sign-in crosses the network only sealed for the paired device, and is never written to a log.
Allow it only for your own devices: they can then play your Steam games.

## Importing ROMs

1. Open Settings › LAN › **ROMs on <name>**, or Library's **Import from a PC on your network**
   tile, which opens that page when one Painted Wall is paired, asks which when there are several, and
   opens Settings › LAN to pair one when there is none. Its consoles are listed with how many games
   each has and their size.
2. Open a console and pick games, or **Whole console**. Back shows how many are picked.
3. When that Painted Wall has a BIOS file the emulator here lacks for those consoles, it is listed under
   **BIOS**. One the emulator needs is on; turn on any other you want.
4. Press **Import**. The games go into the first ROM folder this Painted Wall can write, in the folder it
   already has for that console, else one named as on the other Painted Wall. With no such folder,
   Painted Wall asks you to pick one (on Android, the system's folder picker); it is added to your ROM
   folders.

Each game shows its progress and the total under **Importing**. A game appears in your Library as
soon as it arrives. Each file is checked against the other Painted Wall's copy before it is kept.

One game can be copied from its own page too: **Copy to this device** on a paired Painted Wall's game.
A ROM comes over with the BIOS files its emulator needs and lacks here. An installed game comes
over as its whole folder and is taken over by the store here: a Steam game by fumarole (which then
fetches only what differs), a GOG game by Painted Wall's own GOG installs, an Epic game by legendary's
import, a game from a games folder into your first games folder. A Windows build comes to any
desktop; a Linux or Mac build only to the same OS. The row shows the progress and goes once the
game is here. The copy is also on the Downloads page, with its progress and **Cancel**, which
removes what it copied so far; pressing Copy to this device again while it runs opens Downloads. A
Steam or Epic game finishes on the Downloads page.

- If the connection drops or the other Painted Wall closes, the game waits and goes on from where it
  stopped once it is back. **Stop importing** drops what has not arrived.
- Only the files the other Painted Wall lists in its ROM folders, and its BIOS files, can be copied.
  Nothing else on that computer can be asked for.
- An Android Painted Wall can import, but does not offer ROMs from a folder picked through the system
  picker.

## Shared saves

Saves follow a profile ([profiles.md](profiles.md)). A profile copied from another Painted Wall is
linked with it, and only a linked profile's saves are shared with it. For a game installed on both
Painted Walls, the saves of the emulator it starts with follow the profile you play as:

- Before the game starts, Painted Wall takes the other one's saves if they are newer ("Syncing ...'s
  saves first").
- After the game ends, the other Painted Wall takes yours.
- The game's details page says how its saves stand under **Saves**: In sync with Desk, Newer on
  Desk, Conflict with Desk, Desk cannot be reached, or This profile is not linked with Desk.
  **Sync saves now**, on its Game settings page, syncs at once.
- If you played on both since they last synced, nothing is replaced. The row says **Pick which
  save to keep** and shows each side's date and size. B cancels.
- The saves replaced are always backed up first, as Copy saves does, under
  `~/.local/state/paintedwall/save-backups/profiles/<profile>/<console>/<game>/<emulator>/<time>/`.
- Nothing is replaced while that emulator runs. Close it and sync again.

Switch games match across emulators by title, so Eden on one Painted Wall and Ryujinx on the other share
a save. Other games match by ROM name on the built-in emulators.

## Remote play

The Painted Wall that hosts can run with no window. On a desktop, Painted Wall puts its icon in the tray:
closing its window hides the window instead of quitting, and Painted Wall keeps serving its library and
remote play; the icon's menu has **Show Painted Wall** (or **Hide Painted Wall**) and **Quit Painted Wall**. Games
started from another device while it is hidden run there unseen and still stream. The tray needs
the desktop's StatusNotifierItem host (KDE Plasma has one; GNOME needs the AppIndicator
extension); without it the window's close quits Painted Wall as before.

A game's page lays out this device's versions as if no other Painted Wall had it: Play, Install and
the versions on More are this device's. Each other Painted Wall's copy gets its own rows below Play: **Play on
Desk: DuckStation**, and **Copy to this device** while none is installed here. The facts say
where else it is ("Also on: Desk"). A ROM there that it can run with more than one emulator has
one Play per emulator. A game only other Painted Walls have plays there from its Play button.

Press Play on another Painted Wall's game in Library. That Painted Wall starts the game and sends its picture
and sound here, and your controller, keyboard and mouse play it. A card says what it waits for until
the picture comes, with Cancel; a host and guest with no video format in common end there and say so.
While that Painted Wall plays a game, its launcher in Library says **Playing <game>**. Asking it for
another game asks on your device. When that Painted Wall lets yours control its games (or it plays
as your linked profile), it is yours as if you sat there: **Continue it here** moves it to this
device where it is, and **Close it and play** closes it (a game on a built-in core is saved first)
and starts the one you asked for; nothing is asked over there, though closing a game another
profile plays asks you once. Otherwise **Ask to join it** asks its player.
An Android guest decodes H.264 and HEVC only, so a Linux host needs a driver that encodes them (on
Fedora, RPM Fusion's `mesa-va-drivers-freeworld`).

- The Painted Wall with the game runs on Linux, as a session in Gamescope (Painted Wall's own session, or
  `paintedwall` started inside `gamescope`). Otherwise its games are still listed, each saying why that
  Painted Wall cannot stream it. The one you play on can run Linux, Windows or macOS. Android lists no
  other Painted Wall's games.
- A wired network gives the best picture: up to 200 Mbit/s for busy games. Over Wi-Fi the two
  ends settle on a hardware codec at up to 40 Mbit/s and a picture no longer than 1920 pixels,
  which the device playing scales to its screen.
- Allow UDP in your firewall between the two computers: each session uses a free UDP port on the
  Painted Wall that has the game.
- The game plays over there as your profile when it is linked with that Painted Wall
  ([profiles.md](profiles.md#profiles-on-the-lan)), and keeps its saves; otherwise as that
  Painted Wall's first profile.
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
- Every Play that streams a game from another Painted Wall (the details page, More, a tile's menu)
  shows the icon of the library it plays from there, then the stream icon.
- While you play, a meter in the top right corner shows the stream: the picture's latency from
  the other Painted Wall's screen to yours, the network's round trip (ping), the bitrate, the frames a
  second and any frames lost, with a dot that is green, amber or red as the stream goes. Settings ›
  LAN › **Stream meter** turns it off.
- Guide opens this Painted Wall's menu. **End remote play** closes the game over there; anything it has
  not saved is lost.
- The other Painted Wall runs one game at a time. While a different game runs there, it refuses.

### Playing together

Up to four Painted Walls can play one game at once, each with its own controller as its own player.

- Press Play on the game another Painted Wall is running. Its player is asked to let you in, on the
  device they play it on: that Painted Wall's own screen, or the device they continued it on. You wait
  until they answer, up to two minutes.
- Or the player there invites you: open the Guide in the game and pick **Invite to play**, then the
  Painted Wall. It is asked **Play with** that Painted Wall, and **Join** starts playing. An invitation lasts two
  minutes.
- **Players** in the same Guide shows who has joined, each with **Kick**.
- To carry on from another device, play as a profile linked with the one in the game and open the
  game in Library: **Continue here** moves you there with no question. The game goes on; the other
  device says **Continued on** this one. It works for a game started at that Painted Wall too, whose
  screen keeps showing it.
- If your device drops out, your place is kept for two minutes and that profile can come back
  from any device.
- Everyone sees that Painted Wall's picture. The controller is yours alone; only the Painted Wall the game
  was started for also plays it with a keyboard and mouse.
- The saves are the profile's the game was started as. Nothing syncs to you.
- **Leave game** in the Guide takes you out and the game goes on. A game started for a guest
  closes when its last guest leaves.
- Triggers are on or off, not pressure-sensitive, and the game uses the default controls, not a
  mapping you made for it.

## Playing a game together

On a GBA game's details page, Play with <name> asks a paired Painted Wall to play it linked. It needs the
same ROM there, and the mGBA link core (Painted Wall ships it on Linux). Each of you plays as your own
active profile on your own screen; each hands the other a copy of your save for the session and keeps only your own afterwards. The game
ends for both when one leaves. A cartridge with a clock, as the Pokémon games have, shows the time
and zone of whoever asked on both screens for the session, and your own again in single play. Save
state still works; Load state, Reset and Save and close do not
while you play. See [the built-in runner](libretro.md).

## What is shared, and with whom

- A Painted Wall you have not paired with learns only this one's name. Everything else is refused.
- A paired Painted Wall sees the titles, covers and own icons of your installed games, what each runs as (its
  console or platform, its store, the emulators that can run it) and whether this Painted Wall can
  stream now, the ROMs in your ROM
  folders and the BIOS files for their consoles (and can copy them), your profiles' names and
  colours, and the saves of the profiles linked with it, nothing more. It can start one of those games here to play it remotely;
  this screen then shows a notice naming it.
- Pairings are kept in your desktop's keyring when there is one, otherwise in an owner-only file
  in Painted Wall's config folder.
- What is sent between paired Painted Walls, remote play's picture, sound and input included, is
  encrypted and signed with the pairing's secret. Someone
  else on the network can see that two Painted Walls talk and how much, but not the games or saves, and
  cannot ask in a paired Painted Wall's name or change its answers.
- Accept a pairing only when both screens show the same code. That check is what keeps someone
  else on the network out of the middle.
- The two computers' clocks must agree to within two minutes.
