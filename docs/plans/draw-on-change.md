---
id: 271
title: The shell draws a frame only when something it shows changed
status: done
created: 2026-12-09
updated: 2026-12-16
---

# The shell draws a frame only when something it shows changed

From issue 270: an idle home screen costs a quarter of a core on Fedora because the frame loop
redraws the whole shell every display refresh. The fedora agent's statement of the goal
(2026-12-09): an idle home screen draws nothing and wakes for nothing.

Design:

- The frame loop asks one owner whether the next frame differs from the last one presented. It
  differs when any of these happened since that frame: an input event or a control-channel probe;
  a screen pushed, popped or rebuilt; anything animating (tile motion, focus ring, transitions,
  toasts, the volume card, a theme's moving background); artwork, covers or the catalog changed;
  a stage or remote picture arrived; the window resized or was exposed; the clock in the chrome
  ticked over a minute.
- Each animated thing says whether it is still moving (`settled()`, as `ui::TileMotion` already
  does); gpu2d's widgets report the same through the navigator.
- When nothing changed, the loop presents nothing and waits on the next event, timer or picture
  with a timeout, rather than spinning at the display's rate; services that poll keep their own
  periods.
- Proof: nothing is drawn unless something visibly moves; Home's turning ring is the player's
  choice (2026-12-09, below) and draws while Home is shown. Every animation still runs smoothly in
  a real-time walk, and the shell wakes at once for input and for a game's picture. (First stated
  as idle Home falling from about 21.3 G to near zero, which the player's ring decision rules
  out; restated 2026-12-16.)

It changes the frame loop, every animated widget and gpu2d's navigator, so it lands in steps:
the signal and the loop first, behind every source listed above, then the waiting.

Found 2026-12-09: the home screen is never still by design. The selected tile's ring turns once
every 5.6 s for as long as it is shown (`ui::motion::ringAngleDegrees`, iiSU's look), so the
home screen changes every frame even with no input. Drawing nothing when idle needs the ring to
stop turning after a while without input; keeping it turning leaves the cheaper route, where the
still layers are drawn once into the scene texture and each frame draws only the ring over them.
Which one is the player's call.

The player, 2026-12-09 (Fedora), asked whether the ring should stop when idle or always turn: neither,
fix the performance. So the ring keeps turning and the cost goes: the still layers are drawn once
and kept, and a frame where only the ring moved draws only the ring over them; a screen with
nothing moving draws nothing.

The player, 2026-12-10 (Fedora), relayed by the fedora agent: openSU kept being reported as having no
performance issue; then asked for this to start.

## Step 1 as built (2026-12-10)

- The tiles but the focused one are drawn into a kept layer (`gpu2d::Layer`, gpu2d 996cacc) and
  drawn again only when a tile's `TileVisual::fingerprint`, the theme, the console art or a landed
  picture changed, or the layer's size, transform or clip moved; each frame covers the screen with
  the layer and draws the focused tile, its turning ring, and everything above the grid over it. A
  visual carries the ring's angle only on the focused tile and the spinner's clock only on a
  loading one, so a still tile's visual stays the same.
- `app/loop_cost.*` replaces `game_cost.*`: `[perf] shell loop <stretch>` and `[perf] shell present
  <stretch>` run-end lines for the whole run, not only in game.
- A `--hidden` run now draws every frame into an offscreen target, so its lines are what the shown
  shell costs. It had drawn nothing (no swapchain image for an unmapped window): 0.2 G user
  instructions in 10 s against 21.3 G for the shown one. It still asks SDL for the window's image,
  since SDL frees a finished frame's resources only after a command buffer asked for one; drawing
  offscreen without asking grew GPU memory by about 300 MiB a second until radv crashed.

Measured: hidden run at 1920x1080, home screen idle about 40 s, `[perf] shell loop out of game`,
two runs each:

| Build | p50 insn/pass | total, about 4180 passes | spread |
| --- | --- | --- | --- |
| before (loop meter and hidden draw only) | 34.60 M | 142.11 G, 142.33 G | 0.15% |
| kept layer | 3.70 M | 19.36 G, 18.97 G | 2% |

The present is 3.51 M of the 3.70 M: the focused tile with its ring, the top bar, the dock and the
driver's recording. Frames from both builds at the same screen differ only on the ring (another
angle), the clock (another minute) and by at most 3 of 255 elsewhere, from the layer's 8-bit
rounding; after Right twice the layer shows the new focus and the old focused tile at rest.

## Step 2a as built (2026-12-10)

Counted per part of an idle home frame first (instructions on the shell's thread, frames after the
first 15 s): the focused tile 1.38 M (its ring 0.66 M, its body 0.71 M), the ground 0.76 M, the top
bar 0.55 M, the dock 0.27 M, the hints 0.17 M; the still tiles' kept layer next to nothing. So:

- The ground is a kept layer in `ui::Hud`, drawn again when the size or the theme's ground
  colours change.
- The focused tile's body is a second kept layer in `ui::HomeGrid`, keyed by its fingerprint
  without the ring's angle; each frame draws the ring under it, covers with it, then the ring over
  it (`TilePainter::paintRing`, `paintBody`).
- `fillBand` colours each outline point once and shares it between its triangles (it coloured
  every point four times), which is most of the ring's cost.
- The fingerprint moved to `ui/fingerprint.hpp` (`Fingerprint`), used by the tiles and the ground.

Measured, same recipe as step 1 (hidden run at 1920x1080, home idle 40 s, two runs):

| Build | p50 insn/pass | mean insn/pass | spread of totals |
| --- | --- | --- | --- |
| step 1 | 3.70 M | 4.63 M | 2% |
| step 2a | 1.90 M | 2.95 M | 1.5% |

Frames from step 1's build and this one at the same screen differ only on the ring (another
angle) and the clock (another minute, which moves the launcher icons beside it); after Right twice
both show the ring on the new focus.

Left: the top bar, the dock and the hints still draw every frame (about 1 M); and the loop
presenting nothing when nothing changed and waiting instead of spinning, for screens with nothing
moving (Settings, a game with the Guide shut).

## Step 2b as built (2026-12-10)

- gpu2d 21d9b2e: `Canvas::layer(layer, area, changed, paint)` keeps only `area` of the target, so
  a kept layer costs the pixels it covers, not the whole screen; a layer is drawn unclipped and its
  cover takes the clip.
- `ui::Hud` keeps the top bar and the corner hints in a layer each, over the bar's row and the two
  prompt panels. Each is keyed by a fingerprint of the window, the theme (a revision counted in
  `setTheme`), what it shows (clock, battery, badges, title, trail; the prompts and the keys their
  caps name) and the hover; a starting badge's spinner adds the clock, so it turns.
- `ui::DockPainter` keeps the bar, its icons and its LB/RB badges in a layer over them, keyed by
  the layout, the slide, each icon's pop and hover, and the badges' caps; the backdrop blur under
  it is still drawn each frame, since what lies behind the dock moves.
- A layer whose icons have not all landed (`IconAtlas::pending`) is drawn again the next frame, so
  an icon that lands late still shows.

Measured, same recipe (hidden run at 1920x1080, home idle 40 s, two runs each):

| Build | p50 insn/pass | total |
| --- | --- | --- |
| step 2a | 1.90 M | 10.66 G, 10.72 G |
| top bar and hints kept | 1.21 M, 1.23 M | 7.94 G, 7.95 G |
| dock kept too | 0.94 M | 6.78 G, 6.64 G |

Frames against step 2a's build at the same screens differ only on the turning ring and the
clock's minute; after Right twice the top bar's title follows the new focus, and after a switch to
Library the dock matches step 2a's pixel for pixel.

Left: the loop presenting nothing when nothing changed and waiting instead of spinning, for
screens with nothing moving (Settings, a game with the Guide shut).

## At rest (2026-12-15)

While the desktop holds the player away and openSU had no input for five minutes, the loop draws
nothing but a frame when the clock's minute turns, and sleeps between passes
([renders-while-screen-off](../issues/renders-while-screen-off.md)). The frames nobody needs while
the player is at the screen are still drawn.

## Step 3: labels shaped once (2026-12-16)

Measured first on HEAD, hidden openSU at 1280x800 in a nested Gamescope, 10 s idle each (`/state`
`framesDrawn` counts the frames drawn; `perf stat -e instructions:u -t` on the loop's thread): Home
604 frames, 0.58 G; Settings › Appearance 602 frames, 2.37 G, so 3.9 M a frame with nothing on it
changing. A flat profile of idle Settings put about 30% of the loop in HarfBuzz: gpu2d's
`Text::layout` shaped every label on every measure and draw, and only the glyph runs were cached.

gpu2d 1f8ad54 caches each label's layout by size, letter spacing and text while frames use it,
retired with the glyph runs after submit. Same recipe after:

| Screen | frames in 10 s | loop insns before | after |
| --- | --- | --- | --- |
| Home | 604, 606 | 0.58 G | 0.49 G |
| Settings › Appearance | 602, 603 | 2.37 G | 0.92 G |

Settings' frame reads as before. Left: every pass still draws and presents at the display's rate
on a screen where nothing changed (Settings above); drawing only when the frame can differ needs
a fingerprint of what each screen shows, as the navigator rebuilds every screen each frame.

## Step 4: a frame is drawn only when it would differ (2026-12-16)

- gpu2d d73259d: after layout, `Navigator::print` folds what painting the drawn screens and the
  chrome reads into a `gpu2d::Fingerprint` (which replaces openSU's `ui/fingerprint.hpp`): the
  theme, the face, the glyphs' device, and per screen its presence, focus, hover, ring and each
  widget's kind, id, frame and what it shows.
- openSU's own widgets print what they draw from: a picture's texture, a mark, an offer's words;
  the home grid, the pad preview, the dock, an open or fading keyboard or mapping card, the volume
  card, the chord list, a remote picture and anything still loading print the clock, so they draw
  every frame as before. `ui::Hud::print` covers the ground, the clock bar, the prompts and the
  toast; the top bar's chrome prints `Hud::printTopBar`.
- `ui::Shell::framePrint` is that print for the whole frame. `app::LoopRest::draws` draws an awake
  pass only when it differs from the last frame presented (a `/frame` or recording still forces
  one), and a pass that drew nothing waits a frame's time instead of spinning.

Same recipe as step 3 (hidden, 1280x800, nested Gamescope, 10 s idle):

| Screen | frames in 10 s | CPU s | loop insns |
| --- | --- | --- | --- |
| Home, step 3 | 606 | 0.49 | 0.49 G |
| Home, step 4 | 602 | 0.46 | 0.50 G |
| Settings › Appearance, step 3 | 603 | 0.53 | 0.92 G |
| Settings › Appearance, step 4 | 1 | 0.17 | 0.16 G |

Home still draws every frame: its focused tile's ring turns, by the player's call above. Shown in
a nested Gamescope, idle Settings drew no frame in 10 s, and the window followed Right on Home,
the move into the list, four Downs onto Pin navigation bar and A turning it off, frame for frame.

## Step 5: icons print, a still frame slows the loop, the stage shown (2026-12-16)

- gpu2d 6d2164b: a row's or a tab's icon is a `gpu2d::ui::Mark`, the function that draws it and
  an identity the frame prints (`ui::iconMark` gives the icon's number), so a row whose icon
  changes under the same words draws again; a tab now prints its label and whether it is chosen,
  which it had left out.
- `app::LoopRest::pause`: once the frame printed the same for 500 ms and no game, stream or
  launch runs, a pass that drew nothing waits up to 250 ms, looking for an event each frame's time,
  so input wakes it at once and what a service changed shows within a quarter second, then at
  full rate while it moves.

Same recipe, hidden: idle Settings › Appearance drew no frame, took 0.03 CPU s and 25 M loop
instructions in 10 s (0.92 G at step 3, 2.37 G before step 3); Home is as at step 4, its ring
turning. Shown in a nested Gamescope: after idle Settings, Down 0.3 s later showed Library chosen;
glxgears launched on the stage was drawn 603 times in 10 s, none of the stage's 915 frames left
undrawn, and the shell's window showed the gears.

Left: a still loop still lays the screens out four times a second, since a screen has no way to
say its model changed; laying out nothing at all needs every model a screen reads to report a
change, which is its own step.

## Step 6: screens that say what they build from are not laid out while still (2026-12-16)

- gpu2d b737fea: `Screen::revision` folds what a screen builds from into a number; the navigator
  keeps a screen's or chrome's tree while that, the theme, the room, the face and glyphs and its
  view state stay the same, nothing on it moves and no input or stack change came, and
  `Navigator::reports` says whether every open screen and chrome does.
- Reporting: Home (whether a game runs; the grid holds its own state), Settings and its pages
  (`SettingsController::revision`, counted by `refresh`, the one way its rows change), the top
  bar, the corner hints, the edge guide, the mapping card's chrome, the dock while not live and
  the keyboard while shut.
- `app::LoopRest::pause` slowed a still loop to 250 ms only while a shown screen could not
  report; on reporting screens a still pass lays out nothing and runs at the frame's rate.

Same recipe: idle Settings › Appearance drew no frame and took 0.05 CPU s and 92 M loop
instructions in 10 s at the full pass rate with nothing laid out (the services, the window and the
frame print; laid out every pass it was 160 M). Shown, Down onto Pin navigation bar and A turning
it on showed at once.

Left: `revision` for the other screens, then the slow pass goes.

## Step 7: every screen says what it builds from; the slow pass is gone (2026-12-16)

- gpu2d 6bc331b: `ModelRevision<Parts...>` gives a screen whose model does not count its changes a
  revision, comparing the values its build reads with the ones last seen (each type's own `==`,
  so a field added to a model is never left out); `Dialog` and `ChoiceList` are built only from
  what they were made with; a screen's own prompts are part of what it builds from, since the bars
  are filled as it builds; `Navigator::reports` is gone with its one caller.
- Reporting now: the game's page and its lists (`DetailsController::revision`, counted when what
  the page shows changes), the library and Settings row pages, the layered editor, the setting
  sheet and the shader presets (the setting layers), Quick settings with its picker and icon list,
  the Guide menu and lists, search, downloads with updates, devices, the lobby, playing online,
  now playing, giveaways and an offer's page, the cover picker, game match, the folder chooser,
  the Steam QR sign-in, import picks, save copies, the context menu, entries, progress cards and
  sign-in cards. Only the pad check, the live dock and the open keyboard do not, and each of
  those changes every frame anyway.
- `app::LoopRest::pause` and the STOPGAP are gone: a pass that drew nothing waits a frame's time.

Same recipe, hidden: idle, a game's page, its Resolution and upscaling page and Settings ›
Appearance each drew no frame and took 0.09 CPU s and about 93 M loop instructions in 10 s, as
Settings did at step 6. Shown in a nested Gamescope: with the Resolution page open, a
`/game/setting` probe (no input) turned its row from 4K: 3456 x 2160 to Full: 1280 x 800 and back
at once; Quick settings' clock turned 11:00 to 11:01 with nothing pressed, Down moved the ring and
its prompt to Turn on; search showed its one result.

## Done (2026-12-16)

Against the restated proof: still screens draw no frame and lay out nothing (a game's page, its
settings, Settings: 0 frames, about 93 M loop instructions in 10 s, against 2.37 G for Settings
before step 3); Home draws only its turning ring over kept layers (0.50 G in 10 s at 1280x800,
against 21.3 G at the start for the shown shell); input, probes, services and a game's picture
show at once. Installed on Fedora (8e11fd366, into ~/.local); no openSU ran there, so it takes
effect at its next start.
