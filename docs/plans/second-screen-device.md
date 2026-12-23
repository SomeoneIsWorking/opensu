---
id: 214
title: A phone or handheld as the second screen of a dual-screen game
status: in-progress
created: 2026-12-03
---

# A phone or handheld as the second screen of a dual-screen game

Asked 2026-12-03 (device not stated): a new idea: dual-screen games such as the 3DS and Wii U, using a phone, the Ally or the like as the second screen and controller

## To build

- A dual-screen game (3DS, DS, Wii U) shows its second screen on another device: a phone, the
  Ally or another openSU, paired over the LAN.
- That device is also a controller for the game: its buttons, and touch on the second screen as
  the game's touch screen.

## Design

**What the player does.** A dual-screen game runs here. In the Guide menu, **Second screen** lists the
paired devices that are on; picking one asks its player as an invitation to join does
(`RemotePlay::invite`), and once they accept the game's second screen moves there and the first
fills this screen. From the other side, a paired device that plays a running dual-screen game gets
**Be its second screen** beside Play. Closing it on either device brings both screens back here. The
game never stops for it: a device that drops out gives the screen back after the seat's hold
(`RemotePlay::seatHold`).

**What the device shows.** The second screen alone, as large as it fits, and under it on a phone the
touch controls of the console without a stick the screen's touch replaces. A finger or the pointer on
the screen is the console's stylus. Its buttons play the first player's pad beside the pad here (one
console, one player), not a seat of its own, unless the player chooses **As another player** where
the game takes several.

**Which games.** What a game's second screen is belongs to the emulator's catalog entry
(`secondScreen` in `assets/emulators.json`), not to code per console:

| Console | Runs in | Its second screen |
| --- | --- | --- |
| DS | melonDS DS, openSU's runner | the lower part of the core's frame, its layout set to both screens one above the other |
| 3DS | Azahar, openSU's runner | the lower part of the core's frame, the same way |
| 3DS | Azahar, its own window | its separate-windows layout, the window it names Secondary |
| Wii U | Cemu | its GamePad view window |

**How the picture gets there.** One picture per screen, coded and sent as a stream of its own:

- A second window in the stage. Azahar and Cemu open one already; the runner opens one for the lower
  part of the frame (`Presenter` places two rectangles of one frame), so there is one way for all.
- The Gamescope fork keeps that window off the screen here and publishes it on a second PipeWire node
  (`gamescope-second`), as it publishes the focused one now. `StageCapture` opens a link per node.
- `HostVideo` takes the capture it sends; a guest's `PlayChoice` says which screen it wants, and
  guests of different screens are in audiences of their own. Codec, rate, playout and frame
  generation are remote play's as they are. The guest needs only to know that its picture is a
  touch screen (`PlayAnswer`), so an older guest shows it as any game.

**How touch gets back.** The guest's pointer and fingers are remote play's (`RemoteMouse`, the picture's
own place). The host plays them into the window the guest sees: `ScreenInput` on that window for an
emulator, which reads a mouse, and for the runner the same mouse on its second window, which
`ScreenPointer` puts on the lower part of the frame.

**When it cannot.** No hosting where nothing captures a stage (Windows, an openSU outside Gamescope):
the entry is not offered there, as hosting is not. A game with one player's pad and an older openSU at
the other end works as joining does today.

## Order

1. The touch screen works by pointing: in the runner a finger, the mouse and a remote guest's pointer
   on the picture are the console's stylus, both screens in one picture. Playing a DS or 3DS game from
   a phone or the Ally over remote play is then playable by touch, with that device as the controller.
2. The runner's second window, by `secondScreen`, and its input.
3. The Gamescope fork's second node, `StageCapture` per node and a guest's choice of screen; the
   invitation, the Guide's row and the details page's.
4. Azahar's and Cemu's own windows, by their launch rules.
5. The device's buttons on the first player's pad.

## State

Step 1 is built for the runner. Shown 2026-12-23 in hidden runs with Castlevania: Dawn of Sorrow on melonDS DS: a
finger on the lower screen (posted to the runner's `/touch`) opens the menu under it; the mouse signs the player's
name stroke for stroke, draws nothing once the button is up, and presses the page's own buttons.

Not shown: a remote guest's pointer or finger, a 3DS game in the Azahar core, a finger on a device whose touch
controls lie over the picture. Under netplay the stylus does nothing, since only buttons travel. Steps 2 to 5 are not
started.
