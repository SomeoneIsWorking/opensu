# On-screen keyboard

One keyboard types into every openSU text field (gpu2d `TextField`): Global Search, a folder
path (the folder chooser's Path field) and the SteamGridDB key. It is an input method: the text
lives in the field, the keyboard holds none. Inside openSU's Gamescope it also types into the game
in front (any program launched from the library, a browser among them), which keeps the text
(see Over a game).

## Owners

| Part | Owner |
| --- | --- |
| The style, capitals, the grid's keys and walk, the wheel's petals and sets, layout and hit tests | `ui/on_screen_keyboard` (`OnScreenKeyboard`, `layoutKeyboard`) |
| Opening, closing and the pad buttons, both styles | `app/keyboard_pad` (`KeyboardPad`) |
| Drawing | `ui/on_screen_keyboard_painter` |
| The letters of each language, for every form | `ui/keyboard_letters`; the system's language, or Turkish for English in Turkey, `ui/keyboard_language` |
| The form for fingers over a game: keys, fingers, Shift, repeat, its place, layout | `ui/touch_keyboard` (`TouchKeyboard`), drawn by `ui/touch_keyboard_painter` |
| What is chosen | `input/keyboard_style` (`KeyboardChoice`), saved as `keyboard` (`daisy`, `regular`), `keyboardSize` and `keyboardSeeThrough` (percent) and `keyboardLanguage` (`en`, `tr`, absent for the system's) in `settings.json` by `settings/keyboard_setting`; Settings › Devices › Controllers › Keyboard and the rows under it, and the keyboard's own settings |
| Docking it under the screens, pointer on its keys | `ui/shell` (`keyboard`, `aboveKeyboard`) |
| Typing into the game in front | `app/game_typing` (`GameTyping`; Gamescope's input emulation through `session/ei_input` on the stage's key map (`session/stage_keymap`) on Linux, `key` messages through `app/embed_socket` to a Wine game shown inside openSU's window on macOS, key events to the Windows game in it on Android, none elsewhere) |
| What the overlay is while it types into a game | `app/game_screen` (`display::OverlayMode::Typing`) |
| Opening it over a game | `app/guide_menu_controller` (Keyboard), `input/shortcuts` (`Action::Keyboard`, Guide + X), `ShellApp::openGameKeyboard` |

A on a focused field asks the navigator for a keyboard (`Navigator::setKeyboard`, which
`ShellApp` points at `KeyboardPad::open`); search, the path and the key open it
with their card; opening it starts editing the focused field (`Navigator::edit`), closing it
stops. `KeyboardPad::follow` closes it each frame once the field is not being edited (the focus
left it, or Submit; `Navigator::editing`). While it is open the shell draws neither its bottom nav dock nor the HUD's
corner hints, toasts stand above it, it shows its own hints, and overlay cards lay out above it
(`Navigator::layout`'s covered strip) so the field typed into stays in view.

While touch controls show (a finger leads), a field types on the system's on-screen
keyboard where the system has one (Android's IME, as iiSU does): `KeyboardPad::open` starts
editing without opening openSU's keyboard (`systemTyping`), `ShellApp` shows the system's
(`ShellWindow::takeText`), whose text and Backspace and Enter arrive as a physical
keyboard's do without hiding the touch controls, and putting it away ends the editing. Where the
system has none (the desktop), the touch controls open the regular grid, which a finger or the
mouse taps. The grid and the wheel are the pad's. The window takes typed text only while a focused
field is typed on a keyboard or the system's keyboard is asked for: on a Wayland desktop text input
calls up the desktop's own on-screen keyboard (KDE's on the Ally).

## Inputs and outputs

- Pad buttons from `ShellApp::actOn` to `KeyboardPad::act` while it is open; it types through
  `Navigator::text`, deletes with `Action::Erase`, clears with Select (the field's Clear,
  `Action::Tertiary`, which is Y with the keyboard closed) and finishes with `Action::Submit`, so
  each field's own rules (length, no leading space) apply once. While it is open with a pad the
  screen's hint bar shows nothing (`InterfacePrompts::bound`); the keyboard's own row names the
  buttons. A one-line entry card (`ui::EntryScreen`) leaves its hint row out while its field is
  edited, so the card ends under the field.
- Left stick directions: pad sources mark them (`gamepad::Event::stick`, set by `PadTranslator` and
  `SdlPadState`). While the wheel is open (`KeyboardPad::takesStick`) `ShellApp::handleEvents`
  sends their presses and releases to `KeyboardPad::stick` instead of the direction repeat;
  otherwise the stick moves focus as the d-pad does.
- Physical keyboard: while a field is focused, text goes to it, Backspace is Erase, Enter is
  Submit, Escape is Back, Up and Down move, Left and Right move the caret once the field is being
  edited (typed into, or opened with the keyboard) and the focus otherwise (`ui::typingKeys`),
  either style and with the keyboard open or not; the hint bar then names only those (no "Type",
  no "Clear").
- Pointer: `KeyboardLayout::keys` is one rectangle per grid key, or on the wheel the eight petals
  then the diamond's four faces (`daisyPetals + face`), each a part of `ui::KeyboardChrome`, the
  keyboard's chrome screen; hovering focuses it, a click presses A on it, and the strip it covers
  takes every other click. Resting on a petal picks it until the stick picks one or the keyboard
  closes, so the pointer can move to the diamond and click a character; a click on a petal types
  nothing.

## Docking

Either layout docks along the bottom edge, centred, on a translucent card, at its default size no
taller than a fifth of the frame: 92 dp plus a 4 dp margin is a fifth of the 480 dp reference height. The keyboard
draws in its own unit, `KeyboardLayout::unit`, the frame's dp shrunk when the dock would be taller
than a fifth or wider than the frame, times the player's size, which stops at half the frame's height
or its width. Full screens under it do not move and nothing under it is dimmed;
the field it types into is always on a card above it.

## Its settings

R3, or a tap on the Settings button over the strip, opens the keyboard's settings on either style: a
card on top of the dock, over what is typed into, with Size, Layout (daisy wheel or regular) and Language. They
take every button and the left stick's directions until B, Start, R3 or a tap on Back closes them; the
field stays edited and its text is untouched. A change shows on the keyboard at once and is saved as it
is made. A step that would not show, the frame having no more room, is not taken, and a size kept from
a larger screen reads as the largest that shows here.

The size is kept per machine: `settings.json` is this machine's. `opensu-input-method` opens the same
card in its own window, which grows to hold it, and writes only the keyboard's keys (`writeKeyboardChoice`).
Two programs share the file, so the shell takes over a choice it finds there when the keyboard or
Settings opens and before it saves (`Preferences::adoptKeyboard`), and the input method reads the file
again when a field is focused.

## Daisy wheel (default)

Eight petals clockwise from the top, four characters each at the face positions X left, Y top,
B right, A bottom. Sets: letters, capitals, numbers, symbols (`daisyCharacter`). Turkish has its 32 letters on
the wheel, so its signs are in the symbol set alone.

Drawn left to right: the ring of petals (each a dot with its four characters in miniature, the
picked one filled in ink, L3 in the middle), the set strip (LT, abc ABC 123 #+=, RT, LB Delete,
RB Space) over the hints, and the picked petal's four characters large in the A/B/X/Y diamond.
With no petal picked the diamond shows the face buttons themselves. The ring sits under the left
thumb's stick and the diamond under the right thumb's buttons.

| Button | With a petal picked | Stick centred, focus on the field | Stick centred, focus on the screen |
| --- | --- | --- | --- |
| Left stick | picks the petal it points at (diagonals are the petals between) | | brings the focus back to the field |
| A, B, X, Y | types that face's character | A: paste, B: closes the keyboard, X: delete, Y: space | the screen's own (A picks, B is its Back) |
| LB / RB | delete / space | delete / space | delete / space, in the field |
| LT / RT | previous / next set | previous / next set | previous / next set |
| D-pad Up / Down | | moves the focus onto the screen | moves the screen's focus (Up from the top is the field again) |
| D-pad Left / Right | moves the field's caret a character | moves the field's caret a character | moves the screen's focus |
| Start | done | done | done, on the field |
| R3 | its settings | its settings | its settings, the focus back on the field |

The wheel shares its screen (plan `keyboard-and-screen-together`): with the focus on the screen it
stays up, its hints read Select, Back, Clear and Done, and it closes once its field is no longer on
the screen on top.

The right stick is not read for the cursor; the shell has no right stick events.

## Regular grid

Docked as a phone-style bottom keyboard, its hints in two lines beside the keys. Ten columns (twelve
in Turkish, a Q keyboard), five rows (digits, three of letters with `' - . &`, then `/`, Space, Delete, Done). D-pad walks, A types, B deletes and closes the
keyboard when the field is empty, X turns capitals on and off, Y types a space, Start is done, R3 opens its settings.
The D-pad is the keys', so the caret moves only with a physical keyboard's arrows.

## Drawing

Discs, rings, keys and cards are gpu2d's anti-aliased SDF shapes (`fillCircle`, `fillRoundRect`,
`strokeRoundRect`, `ring`), not `ui/round_shape`'s tessellated meshes, which have no anti-aliasing.
A single character is centred on its ink (`InterfaceText::drawInkCentred`, from gpu2d's
`Text::ink` glyph bounds), not its advance box and baseline; words are centred on their advance.

Its colours are an interface theme's palette: the card is `surface` (slightly translucent), keys,
petals and pills `control`, the wheel and empty faces `selected`, the chosen key, petal or set and
the hints `accent` with `onAccent` on it, characters `ink`, the stick glyph and placeholder
`inkMuted`. The shell draws it in the theme in force; opensu-input-method in the theme its
`--theme` names, on the side `--side` says (opensu-os passes `glass-dark`, which stands for Glass on its
dark side, where its desktop colours come from), Backlit without one.

## Over a game

Keyboard in the Guide menu's places (the quick menu, Guide + A, is the same menu), offered over a
game running here when openSU runs inside Gamescope (`typesIntoGames`), or the Keyboard chord
(Guide + X, Steam's, changed in Settings › Devices › Controllers › Global chords) opens the keyboard over the game:
`ShellApp::openGameKeyboard` opens `GameTyping` on openSU's own `DISPLAY`, Gamescope's Xwayland,
the first time, and `KeyboardPad::openOverGame` opens the keyboard in the chosen style. A remote
game and openSU outside Gamescope are refused with a toast.

- Gamescope gives keyboard focus to the overlay only while it carries `STEAM_INPUT_FOCUS`, so the
  overlay is `Typing` (drawn, no input focus) and Gamescope delivers the emulated keys to the
  game's window. The game's pads are rested as for a menu (`display::takesPads`), so A types and
  does not also jump.
- Each character goes out as key presses of Gamescope's input emulation (libei, the
  `opensu-typing` client) on the key map Gamescope gives its clients, read from its seat
  keyboard (`session/stage_keymap`), with Shift where the map puts it on its second level; Delete is BackSpace, the caret is Left and Right, Start is
  Return and closes the keyboard. A character with no key on the map is not typed and logs a
  warning. Paste and Clear do nothing; the game owns its text.
- The keyboard keeps a one-line echo of what it typed since it opened, on a preview line over the
  strip ("Typing into the game" while empty), its end in view; the grid's B closes the keyboard
  when the echo is empty.
- It closes with Start or B, when any screen opens over it (Guide opens the menu) and when the game
  ends (`KeyboardPad::follow`).
- A Wayland-native client inside Gamescope gets the keys but not Shift: the fork's `wlserver_key`
  sends a key without updating the keyboard's modifiers, which Xwayland tracks from the keys
  itself.

## Fingers over a game

With a finger leading, the keyboard over a game is `TouchKeyboard`: outlined see-through keys along
the bottom of the screen, the game neither moved nor resized. `KeyboardPad::fingers` hands it the window's
fingers each frame and does what its keys say.

- A letter types as its finger lifts, or as the next finger lands, so a slip is put right by sliding.
  Backspace and the arrows act at once and repeat. A pressed key fills in and shows its letter above the
  finger.
- Touches that go down on it are the shell's until they lift, all others the game's
  (`GameOverlay::shellTouches`, `EdgeTouch`), and so are the pads: the overlay is only `Passive`.
- The handle moves it to the top half and back, where it opens the next time. A text field that asked for it
  (`GameOverlay::textIsLow`) opens it in the other half.
- The line on it echoes what it typed; Enter empties it, Hide typing covers it. The sliders key puts size and
  see-through keys there.
- Its colours are fixed, light on a dark tint with a dark edge round every letter, so they read on any picture.
- The language key takes the next language. Other hands over to the system's keyboard (`systemTyping`),
  whose text goes to the game. Back or Guide closes it before it opens the menu.

## Invariants

- The keyboard holds no text; the field keeps its caret (gpu2d `TextField`) and the keyboard is up
  exactly while the field is being edited (`Navigator::edit`, `Navigator::editing`). Over a game
  the game keeps the text and the keyboard only an echo of what it sent.
- Done closes the keyboard and submits the field; B closes only the keyboard, a second B is the
  card's Back.
- The field owns its rules: a search line never starts with a space or doubles one; lengths are
  search 64 bytes, path 4096, key 256; a masked field draws dots and wipes its copy.

## Checking it in the product

Run `opensu --hidden` and drive its control channel: `POST /input` with `search` opens search
with the keyboard up,
`up stick 3000ms` holds the stick up, `a` types, `r2` steps the set, `GET /frame.png` captures.
`up+a stick` presses the stick and A together in one batch. `OPENSU_WIDTH` and `OPENSU_HEIGHT`
set the window size; the dock's top should sit at or below four fifths of the frame's height.

Over a game: run the hidden shell as the only client of a headless Gamescope
(`gamescope --backend headless -W 1280 -H 720 -- opensu --hidden`), with a program whose window
takes text (`GDK_BACKEND=x11 zenity --entry`) added as an own game in `own-games.json`. Launch it
from Library › Linux, press `guide+a`, walk to `guide.keyboard` and press `a`, type with
`up+right+a stick` and the like, then `start`. `gamescopectl screenshot` (with the Gamescope
socket from a child's environment) shows the text in the program's field, the program prints it
on Return, and `GET /frame.png` shows the keyboard with its preview line. The hidden window is
never mapped, so Gamescope's own frame does not show the keyboard over the program.
