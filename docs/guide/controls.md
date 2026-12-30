# Controls and shortcuts

Controllers are read from evdev on Linux: any pad whose driver follows the kernel's gamepad codes
(xpad, xone, hid-playstation, hid-nintendo, ...) works, keyboards are never taken for one, and a
pad switched on while openSU runs is picked up. Elsewhere pads come through SDL. The mouse works
everywhere, and on Android touch: a click or tap focuses and presses.

On a touch screen, a swipe in from the left edge shows a menu button at that edge for 3 seconds,
in the shell and over a game; tapping it opens the Guide menu. Over a game, a touch that starts at
the very left edge goes to openSU rather than the game (inside openSU's Gamescope, a
mouse there too; on Android that strip is kept from the Back gesture).

## In the shell

Settings › Appearance › Interface style, under Interface theme, chooses how Home and Library look, among the styles the
theme works in. Each theme starts in its own, Showcase for the default theme, and keeps the one picked in it. In **Showcase**, A on a game
opens its details, and Up from the first row reaches Home, Library and Settings along the top. In **Wall**, Left from the first column
opens the Guide menu, which has the places, and Up from the first row reaches Search and the sort. The
icons at the left, each named under the mouse, go straight to a place with a mouse or a finger, the console and the shop to
their lists, and Settings is in the menu; on a narrow window a menu button on
that line stands for them. Library is every game there, named All games, since its folders are in the
menu, so X does nothing there.

In **Split**, Up and Down go through the names and A plays the one with the focus. L2 and R2 jump a
letter while the list is by name, a screenful otherwise. Right goes to the game's page: Play, its
settings, the star for Favourites, and its other versions under them, where A plays or installs that
version. Left, or A on the place's name over the list,
opens the Guide menu. A click or tap on a name shows its game and the next one plays it. The list is
ordered by its own Sort by, by name at first, and Home keeps the shared one.

In Showcase and Wall, a cover of another shape than its tile is cut to fill it, or stands
whole on a plain card when too much would be lost. Settings › Appearance › Behind covers that do
not fit puts a blurred copy of the cover there instead.

The table is for the iiSU style; what it does not say otherwise holds in all four.

| Pad | Keyboard | Action |
| --- | --- | --- |
| D-pad or left stick | arrows | Move focus; Up or Down past a list's end goes round to its other end; A opens a choice's list |
| A | Enter, Space, click | Open a game's details page; Play, Install, change a ROM's emulator or Hide from there |
| B | Escape | Back; on Home with nothing to go back to, the Guide menu |
| X | F | On a page with folders, shows it flat: every game in its folders, at any depth, listed once with the page's own (the Flat prompt in the bottom-left corner too); again brings the folders back. Each page keeps its choice |
| Select | Tab | Filter and layout: the page's filters, layout and sort in a panel at the right edge (the Filter prompt too); its last row refreshes the library |
| Start | E, Menu key, Shift+F10, right click | The focused tile's menu |
| LB / RB | Q / R, or `[` / `]` | Previous / next tab: Home, Library, the folders shown as tabs, and in Showcase Settings after them. The buttons stand at the ends of the tabs. Opened from Showcase's tabs, Settings takes them for its categories; LB on the first and RB on the last go back out to the tabs |
| Y | S, `/`, Ctrl+F, Y | Search across every store and Settings (a category or row it names opens Settings there), from Home and Library; the bottom-left corner shows it (Y with a pad, S or a magnifier to tap otherwise). The Guide menu has it too |
| Guide | Shift+Tab | The Guide menu: Home, Library, the folders shown as tabs, Folders, Consoles and Stores, Search (off a game, over any page), Downloads, Settings, Power; places and actions only |
| Guide + A | Ctrl+Tab | Quick settings: a panel at the right edge, over a game too, with icon tabs of categories of settings you arrange (see below) |
| Guide + Y | | A Guide press for the game in front, whose own menu opens on Guide (a psxport port's RmlUi menu) |
| Guide + Up / Down / Left | Ctrl+Up / Ctrl+Down / Ctrl+M, or the device's own volume and mute keys | Volume up / down / mute |
| Guide + Right | | Swap screens: the picture and the game to the other connected screen, such as from the TV to the handheld, and back; a dark screen lights. On a ROG Ally: quick settings + Right |
| Guide twice | | Swap screens, from a dark screen too, or what you set |
| Hold Guide; hold quick settings or press it twice, on a ROG Ally | | Nothing, or what you set |
| Hold Guide (or any chord's held button) | | After half a second, a list of that button's chords, also over a game in session mode; it goes when you let go or play a chord |

On Android TV the remote's arrows are the D-pad, its Select button is A and Back is B: on Home it
opens the Guide menu, Back there leaves openSU for the TV's home screen, and in a game it opens the
Guide menu.

Guide › Power › Minimise openSU puts openSU's window away so the desktop shows, a running game
kept running; Quit openSU closes openSU, asking first. As the login session Power has Switch to
desktop instead of both. openSU also closes the way your system closes an app (Alt+F4, ⌘Q on a Mac, the
window's close button). Either way a game that is running closes first, as Close game closes it,
and openSU closes once it is gone; closing again while it goes closes openSU at once. Inside
openSU's Gamescope, Alt+F4 closes whichever window is in front, so over a game it closes the game
and openSU stays.

## Typing and pasting

Every text field (a search, a path, a key, a password, a share's address, a profile's name) takes
a physical keyboard, the on-screen keyboard and the clipboard. Paste with Ctrl+V (Command+V on a
Mac), Shift+Insert, a right click or a long press on the field, or from a pad with the regular
grid's Paste key, or A on the daisy wheel with no petal picked. Space and line ends around the
pasted text go; a field that hides its text hides what you paste too.

In a path field a paste replaces the path and shows its folder, quotes (Windows' Copy as path)
and either slash style accepted. Ctrl+V works anywhere on the chooser card, not only on the field.

## Home and Library

Home holds every console you have ROMs for and every store game and game of your own installed on
this computer, plus whatever you add to it; Library holds everything: the stores, Giveaways, Friends, the
add tiles (Add a game, Add a ROM folder, Set up <integration>), All games and one tile per console.

- After your Home comes each paired openSU's: its tile (Online or Offline), then the games on its
  Home in its order. A game already on your Home is not shown twice.
- While Home has nothing on it, as on a fresh start, it shows the add tiles too. Once a game or
  console is on Home they leave it and stay in Library.

- **Add to Home** puts any game on Home (a ROM, a game not installed yet, a game on another openSU
  on the LAN) or a console you took off. **Remove from Home** takes it off again, an installed game
  or a console too; its place in Library stays. A console opens its ROMs from Home as it does in
  Library. Both are in the tile's menu (Start or a right click) and on a game's details page.
- Consoles come first, in Library's order, then the games in the sort Quick settings picks
  (Recently played by default: the latest played, then by name). Installed games come before the
  others in every sort, and a game that is not installed is greyed; Installed games first, in
  Filter and layout and Settings › Library, turns the order off.
- A hidden game stays off Home whatever you chose; the sort and the filters apply to Home too.
- An installed game or a console you never took off stays on Home, and a game you install later or
  a console whose first ROM you add joins it unless you took it off before.
- Settings › Library says what Home shows. The choices are kept in `settings.json` (`home`).

### Filters

**Filter and layout** (Select, or Tab on a keyboard) starts with the filters. Every one that is set has to hold.

- **Where**: Installed on this device, On another device (a paired one has it installed and this one has not), or Not installed
  (on no device).
- **Store or console**: one store, console or paired device. Together with Where it means the same copy: a game installed from
  Steam and only owned on GOG is not GOG, installed on this device. A store's games on a paired device count as that store's.
- **Tag**: one of Steam's store tags, the most carried first, with how many games have it.
- **Favourites only** and **Hidden games only**. Hidden games go back to hidden when openSU closes; the other filters stay.
- While a filter is set, the page names it ("Installed on this device · Steam"). **Make a folder of these** makes a folder that
  goes on filling itself with them, and **Clear filters** shows everything again.
- Settings › Library has the same filters. They are kept in `settings.json` (`filter`).

### Folders

Folders are yours: make one from Library's Add tile (**New folder**), or from a game's menu with
**Add to folder…** › **New folder…**, which puts the game in it.

- A game can be in as many folders as you like. **Add to folder…** lists every folder by its path
  (`Co-op / Couch`); tick the ones it belongs in.
- **Favourites** is there from the start, with a star: a game's menu has **Add to Favourites** or
  **Remove from Favourites**, and the games Steam marks favourite are in it unless you take them
  out. It cannot be renamed, moved or deleted.
- Any folder can be a tab on the dock after Home and Library: its menu has **Show as a tab** or
  **Remove the tab**. LB and RB (Q and R) step through every tab; Favourites is one from the start.
- Folders sit first in Library, tabs too. A folder holds the folders inside it first, then its games, and the
  breadcrumb trail names the path. B goes up one folder.
- In a folder, a game's menu has **Remove from <folder>**. Anywhere, **Go to folder…** opens the
  folder a game is in, or lists them when it is in several.
- **New automatic folder** on Library's Add tile picks filters, says how many games they hold now, and makes a folder that fills
  itself with them. Its menu has **Change what fills it**. Games you put in or take out yourself stay so.
- A folder's menu has **Rename**, **Change icon** (openSU's own drawings), **New folder
  inside**, **Move to…** (Library's top or another folder), **Add to Home** and **Delete folder**.
  Deleting a folder keeps its games in your library and moves its folders up a level.
- Folders are kept in `settings.json` (`folders`, and the tabs in `folderTabs`).

### One game, many versions

Every copy of one game is one tile, wherever it comes from: ROMs on any console, a native port or a
`.desktop` shortcut, a Lutris or Wine install, and the Steam, GOG and Epic copies. Titles match when
they read the same leaving out case, punctuation and ™ (a ROM's region and disc tags never reach its
title), and "X-Men Legends II" joins "X-Men Legends II: Rise of Apocalypse" when only one game has
that subtitle. A store holds one version of a game, so two same-titled Steam games stay two.

- A game's tile carries one mark, for what runs its default version: its store (Steam, GOG,
  Epic), Linux, AppImage or Wine for a game of your own, or openSU's runner for a ROM it plays
  itself. A ROM on another emulator shows that emulator's own icon, found through its desktop
  entry or icon theme, or a Mac app's own icon, or its initials ("DS") when it has none, as an AppImage nothing names.
- A game whose default version is on another openSU carries what runs it there, ringed, and its
  title reads "· On Desk". A game here that another openSU holds too reads "· Also on Desk".
- The tile plays the game's default version: the one you made default, else an installed one before
  one that is not, the one you last played, then Steam, GOG, Epic, your own, ROMs. A fan port with a
  title of its own leads only as the default you made it, so the tile keeps the game's name and cover.
- A fan port is a version of the game it is a port of, whatever it is called: "Play (Revamped)" or
  "Play (Dusklight)" on the game's page and in its tile's menu, beside the Play of what else runs the game. How it is known is in [stores.md](stores.md#your-own-games);
  **Port of** in Game settings, under Versions, says it for any other. Ports that are not installed stand behind one row under
  More, **Fan ports**, with their count.
- A console's shelf still lists its own ROMs, and All games lists each game once if any version is
  not a ROM.
- A game's details page has the Play of every installed version, and so has its tile's menu, each named by what it
  runs as ("Play (PlayStation 2 · LRPS2)"), and of every one another openSU streams. A version's Update stands after
  its Play. With no version here, a stream leads and Install is right below it. **More** has only the Install of the
  other versions that are not here ("Install (Steam)"), Fan ports, and
  each version's Uninstall or Remove from library; with none of them there is no More.
- The page's **Game settings** also has **Name and artwork** (Match a different game, Choose artwork, Rename),
  **Versions** (**Make default** for each version but the default, and Port of for a game you added) and **Files and
  saves** (Change file for a game you added, Verify files, Add to Applications on the Mac, Copy saves and Sync saves).
  Opened over the running game it leaves these out. Rename changes only the name the library shows
  (kept with the game's settings); its source's name, which emulators and saves know it by, stays,
  and naming it that again undoes the rename. The default is kept in `settings.json` (`versions`) by version, so a rescan does not undo it.

Settings › Devices › Buttons and shortcuts › Shortcuts lists every action with its keys; an action's page lists each key
(A removes one, after asking), Add a key takes the next key pressed (with Ctrl or Shift for a
combination), and Restore its keys puts back the shipped ones. Restore default shortcuts puts every
key back. These are the menus' keys; over a game only Guide's and Back's are heard, to open and
close the Guide menu, and those of the actions marked "Over a game too" (Quick settings, the volume,
Close game and the rest), whose pad chords are on Controllers › Global chords. The Controllers page's
Keyboard row picks the on-screen keyboard the text fields open, the daisy wheel or the regular grid,
and Keyboard size how large it is, from 70% to 300%; it stops growing where the screen has no more
room. Keyboard language is English, Turkish or the system's.

A keyboard for fingers lies over a Windows game on Android, see-through, with the game at its whole
size behind it: swipe in from the left edge and tap the keyboard button. Touch beside it to play on. Drag
it by its handle to the top half when it covers the text. Its line shows what you typed, Hide typing covers it;
the sliders key has its size and how see-through it is (also in Settings › Devices › Buttons and shortcuts › See-through
touch keyboard), EN or TR changes the language and Other opens the system's own keyboard.

The controller's keyboard has size, layout and language on itself: press the right stick (R3) or tap Settings on it.
Up and Down pick the row, Left and Right change it, and the keyboard changes as you do; B, Start or
R3 goes back to typing with the text kept. This works over a game and on openSU OS's desktop too, and
the choice is this machine's.

## The Guide menu on Home and Library

Guide opens the menu, and so does B on Home with nothing to go back to, for pads with no usable
Guide button; Guide, B, Start, Right or a press beside it closes it. It opens on the place shown.
Folders, Consoles and Stores each open a list of theirs, and Search follows the places. What you change in place is in Quick settings.

## Quick settings

Guide + A (Ctrl+Tab) opens a panel at the right edge, over Home or a game, which is not paused, so
a change is heard and seen as it is made. Beside its title stand the Wi-Fi signal, the battery and
the clock; **Settings › Appearance › Wi-Fi signal in percent** adds the signal's number. Down its left
side are tabs shown as icons; LB and RB step them, and so does moving onto one. Each tab holds categories, each a heading over its settings, and each setting is a Settings
row that works as it does in Settings. Until you change it there are four tabs:

- **System** (sliders): Sound (Volume, Mute), Screen (Brightness, Night light, Interface size,
  Screen), Performance (Power profile, Keep awake: the machine does not sleep by itself), Agents (Agent access), Wi-Fi (its switch and Wi-Fi networks, where NetworkManager
  runs the Wi-Fi), Bluetooth (its switch, where the machine has Bluetooth), Player (Playing as).
- **Game** (play): the running game's settings, a row per category (Emulator, Video, Controls,
  ...), each opening that category's page beside the panel as Game settings does on its details
  page; changes reach the game at once. Game settings in the Guide menu opens the same categories
  as a panel of its own.
- **View** (screen): the shelf's Sort by, Store or console, Where, Hidden games only and Icon
  size, the last with every interface style but Split.
- **Device** (pad): each connected controller with its player and battery, the mouse mode of the
  game being played, then the stick lights.

A setting this machine does not have (no backlight, no power profiles) is not shown, and is kept
for another machine. **Customize** (its row, or View) arranges it:

- A grabs a tab, category or setting and A drops it; while it is held, Up and Down move a setting
  (into the next category at a category's edge) or a category, and Up, Down, LB and RB move a tab. B puts it
  back where it was. A tap on another place drops it there.
- X removes the focused setting, category (with its settings) or tab (with its categories); the
  Game tab moves and changes its icon but stays, and holds nothing of its own.
- Y renames a category, or changes a tab's icon.
- **Add a setting** at the end of each category browses Settings and adds the row you pick; **Add
  a category** ends the tab; **+** under the tabs adds a tab; **Done** or B leaves.

In Settings, View on a setting adds it to Quick settings (to the first tab's last category) or
takes it out; the hint at the bottom says which.

## Over a game

Downloads and Settings open from the Guide menu over it: Back on their top level returns to
the menu on the same row, over the game if one is running.

Guide over a running game opens the menu over it: Resume, Suspend game (it stands still, takes no controls and gives its
memory up, until Resume on its page or in Now playing; a restart of openSU or the machine ends it) or Close game (B or Guide resumes), Game
settings, for a libretro core's game Save state, Load state and Reset game
([libretro.md](libretro.md)), for a fan port with the port SDK Save state, Load state and Undo load (its
own quick saves; its options are in Game settings), then Downloads, Settings and Power. The game gets no
controller input while it is open.

On Linux, a game or program with more than one window has **Windows** there too: its windows by
title, the one in front marked. A on one puts it in front, where it stays until it closes. A window
the program opens meanwhile, such as a dialog, still comes to the front, and the one you picked is
back once that closes. A native Wayland window is listed by its place ("Window 2"), as its title
cannot be read.

## Wi-Fi

Settings › Network › Wi-Fi lists the networks in reach, the one you are on first, each with its
signal and whether it is secured or open. Saved networks out of reach are listed last, so you can
forget them. It looks for networks again every 20 seconds while it shows, and Look for networks
again looks at once.

- A on a network joins it. A secured network you have not joined before asks its password on a card
  with the on-screen keyboard: type with the pad or by touch. The row under the switch says
  Connecting while it joins, then a message says whether it worked and, when it did not, what is
  likely wrong. A password that did not work is not kept. A network joined here is saved for your
  account.
- A on the network you are on disconnects from it. X on a saved network forgets it, asking first.
  A network saved for everyone on the machine (by the installer or the desktop) asks for the
  administrator's password before it is forgotten.
- The Wi-Fi switch at the top turns Wi-Fi on and off.

Quick settings' Wi-Fi networks row and Settings › Network › Wi-Fi open this tab. Networks that need a work or
school sign-in (802.1X) can be joined here only once they are saved. NetworkManager runs the Wi-Fi,
on the ROG Ally and on Fedora alike.

## Where controllers, Wi-Fi and sound are set

Settings has a page each for Wi-Fi, Bluetooth, Controllers, Display and Audio, those the machine has.
Settings › Devices › Controllers has the connected controllers; Buttons and shortcuts beside it has what the buttons of
every controller do, the shortcuts, Wii Remotes and the on-screen keyboard. Interface size, brightness and the night light are
on Settings › Display. The interface size is kept for the screen it is set on, so a TV and a handheld's own screen
each have theirs. In openSU's own session the page has the screen's Resolution too, with the rate each size runs at, kept
for each screen as well; a new one goes back by itself after 15 seconds unless Keep is pressed.

On Linux the page also connects an Android TV or Google TV on the same network (Avahi finds it): Connect has the TV show a
code, typed once. Then Show this device on the TV turns the TV on and to this machine's HDMI input, which the TV's cable
tells or TV input picks; Switch the TV by itself does that when openSU starts on the TV or moves to it; and the volume
buttons change the TV's volume while openSU shows there. The action TV to this device can go on a chord. The key made for the TV is
kept with openSU's other secrets.

## Calibrating a controller

Settings › Devices › Controllers has a card for each controller: a drawing of its make, player number, battery and how it
is connected. The card lights up and names the button while one is held on that controller, and X (Identify) vibrates
it. A opens its page: player number (a running game takes a change at once), a colour for its drawing and player badge,
Identify, vibration strength (on top of a game's own; it vibrates while it is set), a Joy-Con's Split or Join,
calibration, and Disconnect for a wireless one. The colour stays with that very controller, by its device ID, so two
Xbox controllers can be told apart for good.

A controller's page has its Calibrate row. It opens a screen that shows
both sticks as circles with a dot each and both triggers as bars, live, as games get them, with a
faint mark where the controller reads by itself. Its Calibrate button measures in three steps, the
same on every controller, on that screen. Next moves on from each step; nothing is timed.

1. Sticks: leave the triggers and turn both sticks round their edges. The triggers' resting points
   are measured meanwhile.
2. Triggers: let go of the sticks and pull both triggers all the way. The sticks' resting points
   are measured meanwhile.
3. Sticks and triggers: hold both triggers all the way down and turn both sticks round again. How
   far the left stick's circle moves with the left trigger held is the trigger's pull on the stick
   (the hall-effect correction), which is then taken off, with a small deadzone round each stick's
   centre.

What is measured shows on the preview as it is measured: a dot settles in the middle and reaches the
circle, a bar fills. openSU reads each stick's resting point as the centre and the farthest it
reached each way, and each trigger's full travel a fifth short of where its pulls end, so a light pull
is a full one and a worn trigger still gets there, for that controller by its name
(and unique id) from then on: in the shell, in games here and in games streamed from another
openSU. The first step also records how far each stick reached in every direction, since a
stick's edge is rarely the shape its two axes alone suggest; a stick is then scaled by its own
reach in the direction it points, so it meets the circle all round and never goes past it. A stick
turned round less than three quarters of its edge keeps its axes' ends only. An axis not swept at
least halfway to each end is left as the controller reports it, and the screen names it once Done
saves the rest. B while measuring cancels and changes nothing.
After Done, Keep (or B) keeps it, Calibrate again measures again, and Undo puts back the
calibration before it, or none. X on a calibrated controller's row (Reset) forgets its
calibration. Every reading while the screen is open, raw and as games get it, and the calibration saved, go to a file under `~/.local/state/opensu/calibration/` (the newest ten kept). Calibration is the only stick correction; there is no setting for it.

## Global chords

Global chords are openSU's own: always on, in its menus and over every game, whatever button mapping
a game or level has (a button mapping's chords are separate and follow the levels). Settings › Devices ›
Controllers › Global chords opens the same card as a button mapping. Chords, on the strip under the
controller, is the button they start from: Guide, Select, Start, L3, R3, a back button, or None (no
global chords). Picking another moves the shipped chords and the player's own on the old one to it;
None drops them. The pick is kept in `settings.json` (`shortcuts.chordButton`). Guide is the chord
button by default, except on a ROG Ally, whose Guide reports no release: there it is the quick settings
button, which has to be held about half a second before the Ally reports it, and its list shows at once;
a button pressed sooner goes to the game. A controller connected to the Ally has no such button, so the
shipped chords start from its Guide as well. Each chip on the controller is the held button and
that one, with what the chord does beside it ("Nothing" when unbound);
A on it puts up the picker on System functions: Quick settings, the volume, the brightness, Screen
off, Close game, Save state, Load state, Reset game, Game settings, Now playing, Screenshot (saved
in Pictures/openSU), Swap screens, Wi-Fi and Bluetooth, Home, Downloads, Keyboard and Guide to the game, with Remove when the
chord is set. Save state and Load state also do the quick saves of a fan port with the port SDK. A single button of a game's mapping can do any of these too; the game then does not
get that button. Hold, on the strip under the controller, picks another button to
hold, and the chips then show the chords on that one; chords held on other buttons are on the
strip, and + Add chord takes one by pressing it (hold any button and press another). An action can
have several chords; Restore defaults puts the shipped chords back. A chord's buttons never
reach the game. The held button still works on its own: tapped (released
within 500 ms with no chord) it reaches the game as that button, pressed for as long as it was held;
held longer it shows its chords
and, released alone, does its hold's action, if you set one (below), and pressed with a button that is no chord it reaches the game
before that button. Over a game the list leaves the controller and the keyboard with the game.

## Holding and double pressing Guide and quick settings

Settings › Devices › Buttons and shortcuts has a group for these buttons, "Guide button", or on a ROG Ally "Guide and quick
settings buttons": Hold Guide, Double press Guide, Hold quick settings and Double press quick settings. Each takes any
action a chord takes, or Nothing, and is kept in `settings.json` (`shortcuts.gestures`). As shipped, a double press of
Guide swaps the screens and the other three do nothing. Now playing is in the Guide menu.

A hold plays when the button is let go with no other button pressed; chords on it work as before and its list of chords
shows meanwhile. The Ally tells a held Guide at once. The first press of two acts at once; a second within 300 ms closes
what the first opened and does the double press's action. Set to Nothing, the two are plain presses. All of them work in
openSU and over a game and never reach the game. A press that lights a dark screen does nothing else, except for Swap
screens, which works from the dark by its chord, a hold or a double press.

## Button mappings

Button mappings change what a game gets from the controller, never how openSU itself is driven. A
game's details page has Controls for the game's own mapping; Settings › Devices › Buttons and shortcuts has the mapping
for every game and one per emulator, shared by every game it runs. A game's own mapping replaces
its emulator's, which replaces the one for every game. Each button can send another, two together
(Select + Start) or nothing, and a mapping can add chords that send buttons or do a chord action;
they behave like the Guide chords and are listed when their button is held. The board shows what
each button does in the end, with the level that sets it on the note line. A focused button's
bindings show in the panel at the card's right, under the board on a screen taller than wide. They
read as a setting's sheet does: what the button does in all games, its chords included, then each
level that overrides something (its console, its emulator, the game) with only what it overrides;
where another level decides, the row says which. A row's × (X) removes what its level sets, so the
level under it applies again, and a chord of all games goes for good; Off (Y) leaves the button or
an inherited chord doing nothing at that level. Under Add override is a row for each level that has
none of its own for the button or a chord; one just removed is offered back there. Add chord has a
row for each level: it asks for the other button (the next one pressed; B cancels) and makes the
chord. The d-pad and the face buttons move as diamonds: from Left, Up goes to Up. A on the button
moves into the panel (B back to the board); Up and Down walk its rows, and A on one changes it at its
level. The strip under the board has Steam Input, the
gyro mouse's speed and a Clear for each level that sets anything. The card draws the controller's
glyphs, whatever was used last. A panel row puts up a picker in tabs, as Steam Input's: Controller buttons, Keyboard keys (every key a
mapping can press), Frequent shortcuts (Esc, Enter, Tab, Space, Alt+Tab, Alt+F4, Alt+Enter and
Ctrl+C, V, X, Z, Y, A and S) and System functions (the Guide chords' actions, on a button
alone while the game has the controls). LB
and RB step the tabs. A tab longer than the popover shows a scroll bar beside its tiles and cuts its
last line in half, and scrolls as the focus moves down. A single button cannot do a system
function; give it to a chord. A controller's back
buttons are L4, R4, L5 and R5 on the board (an Xbox Elite pad's paddles P3, P1, P4 and P2); a ROG
Ally's card shows its two by their names, M2 on the left and M1 on the right. They send nothing until mapped. With Steam Input on
(for every game, or per game), Steam has the game's controls and openSU applies no mapping to it.

A button or chord can also press a keyboard key: the picker's last rows are the keys (Esc, Enter,
the arrows, letters, digits, F1 to F12). Map M1 to Esc and it opens a standalone emulator's menu.
Keys reach the game through a "openSU keyboard" device that exists only while a mapping in
force presses a key, so on Linux only; a remote host's stream carries neither keys nor back buttons.

A button can also make the controller's gyro the game's mouse while it is held: the picker's Mouse
tab has Gyro as mouse while held. Map M1 to it on a ROG Ally and, holding M1, turning the Ally
left or right moves the mouse across and tilting it moves it up and down, for gyro aim in a game
that takes a mouse. The card then shows Gyro mouse speed beside the buttons (25% to 400%, 100% at
first), kept with the mapping per game, per emulator or for every game. The mouse moves only
while the game has the controls (no menu over it), inside openSU's Gamescope on Linux or in
a game streamed from another openSU. A
controller without a gyro moves nothing, and the card says so when none connected has one.

A stick can be the game's mouse, for a game made for one. On the card, the panel of L3 (the left
stick's press) has the left stick under each level, and R3's the right one: A on it picks the stick
itself or the mouse, from 25% to 400%. The game then gets no stick from it. A small tilt moves the
mouse slowly and a full one fast. Where the game shows a cursor openSU draws an arrow at it; a game
that hides its cursor, as one that looks around with the mouse does, gets the motion alone. A
button or a chord can be the mouse's left, right or middle button, or turn its wheel a notch up or
down at each press, on the picker's Mouse tab. The stick and the clicks are kept per game, per emulator or for every game like any output, and work inside
openSU's Gamescope on Linux; elsewhere, and in a game played from another device, the stick and
the buttons stay themselves.

**Mouse game preset**, on the strip under the board, sets a mouse game up at once: the left stick
moves the mouse, R1 clicks and L1 right-clicks, for the game the card is on (or the emulator, or
every game). Clear or Remove override takes it back. **Mouse mode**, in Quick settings and in
Settings › Devices › Buttons and shortcuts, does the same for the game being played without keeping it: on, the preset
goes over the game's mapping, unless that has a stick mouse of its own; off, nothing but the gyro
moves the mouse. It lasts until the game ends. A game's setup window that openSU knows (Flashback's,
so far) is in mouse mode by itself while it is in front; turning it off by hand wins.

On Linux a mapping reaches any game through openSU's virtual pads. On Windows, macOS and Android
mappings apply to the libretro cores' games only, inside the runner.
