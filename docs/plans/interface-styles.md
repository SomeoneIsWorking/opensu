---
id: 408
title: Entirely different interfaces to choose from, with more room for games
status: in-progress
created: 2026-12-22
---

# Entirely different interfaces to choose from

Asked 2026-12-22, correcting 294: the layouts wanted, Playnite's being the example, are whole
interfaces that look and work differently from each other, some giving much more of the screen to
games. 294's Dense, List and Covers only changed the tiles' shape and number inside the same screen:
the top bar, the dock, the corner prompts and the margins stayed.

## Design

A style decides the whole screen: where navigation is, what the bars show or whether there are any,
how games are laid out, how a game's details appear and how the pad moves through it. The interface
theme (66) stays its own choice: colours, type and sounds apply to every style. Playnite and the
like are a direction, no art or exact layout is copied.

- **iiSU**: today's interface, still the default, with 294's layouts as its options.
- **Wall**: covers from edge to edge, scrolling down, with no dock and no floating bars. A narrow
  sidebar of icons on the left (Home, Library, the folders, stores, consoles, Settings) opens to
  names when the focus enters it with Left. One thin line on top has the place's name, the number of
  games, sort and search at the left and the clock and battery at the right; it scrolls away with
  the covers.
- **Showcase**: the focused game's wide art fills the screen, its name, last played, play time and
  store over it at the left, Play and its options under them. Below, rows of covers one under the
  other: Continue playing, Favourites, then a row per folder, store and console. Up and Down change
  the row, Left and Right the game.
- **Split**: a narrow list of names on the left, the full height of the screen, many games at once,
  grouped by first letter, with L2 and R2 jumping a letter. The rest is the focused game's own page:
  wide art, cover, its actions, play time, where it is installed, its saves and versions, without
  opening anything.

Settings › Appearance › Interface style and the Layout panel (295) choose it. Every filter, sort, band
and folder works in each, since a style only presents what the library gives it. Touch, pointer, pad
and keys work in each, and a narrow or tall screen has a form of its own.

## The seam

Who draws the home screen today, all composed by `ui::Shell`:

| Part | Owner | What ties it to today's look |
| --- | --- | --- |
| Tiles, focus, scroll, page pill and arrows | `HomeGrid` (a `CellGrid::Cells` in the navigator's root screen), laid out by `HomeLayout` or `RailLayout` as `section_view`'s `presentationOf` says | One flat list of `ShelfItem`s; the shell's `frameGrid` gives it the insets the HUD keeps |
| Sections | `HomeDock`, a chrome screen; `Shell::draw` paints it after the scene its glass blurs | Always at the bottom; LB and RB reach it as a `TabDock` |
| Top bar and corner prompts | `Hud`, through `TopBarChrome` and `CornerHintsChrome` | Fixed places; `Hud::topInset` and `bottomInset` are the grid's margins |
| Ground, clock bar, toast | `Hud` | The toast stands above the dock |
| What the shelf holds, and where A, B and a tab lead | `ShellApp` with `library::ShelfBrowser` | Calls `shell_.grid()`, `dock()`, `topBar()` and `cornerHints()` by name in about 40 places |

`ui::HomeStyle` takes the place of the grid's name in `Shell` and `ShellApp`:

- **In:** the frame (size, dp, the bars' insets, touch), the theme, the section, and that the shelf was
  set or changed.
- **Input:** it is the `CellGrid::Cells` of the home screen (move, focus, step, drag, `at`), so pad,
  keys, wheel, pointer and touch reach every style by the path they take today.
- **Out:** the focus, from which `HomeStyle` itself says the focused tile, game, folder and heading (the
  tile menu, details, Colour from the game and the probes read only this), and the tiles whose art is
  wanted.
- **Drawing:** its cells and their print; motion by `tick` and `settle`.

`ui::ShelfTiles` holds the tiles and their art apart from any style, so a style can change with the shelf
and its covers in place. `TilePainter` and `ConsoleArt` are shared. `HomeGrid` is iiSU's style. The bars
(`Hud`, `HomeDock` and their chromes) stay the shell's: pages and the game overlay use the same top bar,
and a style without them only has the shell leave them out while Home is in front. What a second style
needs beyond this (the shelf in rows, its places, which bars show) comes with Showcase, its first user.

The check is a frame of Home, Library, a folder, XMB, List and a set page before and after, the same to
the pixel, and the focused tests of the grid, dock and HUD.

## Showcase's art

### What openSU has today

`Game::artworkWide` is filled for Steam games of a Steam client on this machine only: `library_hero` from
its library cache (`src/library/steam.cpp`). `ArtworkFetcher` downloads one picture a game, a portrait
cover, for every other game; nothing fetches a hero or a logo. A tile's textures are at most 768 pixels
on a side (`maxCoverSide`), too small for a full screen.

### Where each comes from

| Games | Wide art | Logo |
| --- | --- | --- |
| Steam, client here | `library_hero` in its cache | `logo` beside it |
| Steam, by fumarole or matched to a Steam app | Steam's CDN, `library_hero_2x.jpg`, else `library_hero.jpg`; newer apps by the hashed paths `GetItems` names, as covers already are | `logo_2x.png` or `logo.png` by the app's plain path; `GetItems` names no logo, so the newest apps, which have only hashed paths, have none |
| GOG | gamesdb's `background`, in the answer `fetchGog` already reads for the cover | the same answer's `logo` |
| Epic | the key image `DieselGameBox` (wide) in the metadata `epic.cpp` already reads | `DieselGameBoxLogo`, which many games lack |
| Consoles, own games, any still without | SteamGridDB `/heroes` and `/logos`, with the player's key, looked up as covers are (`steamGridDbGameOf`) | the same |
| Consoles without a key | none: libretro-thumbnails has box art, titles and snaps, no wide art | none |

Steam's and GOG's names are checked against real answers (2026-12-22); Epic's and SteamGridDB's are from
their published ones. A streamed game's art is its host's: the LAN protocol carries the cover alone, so
its wide art is looked up here by the Steam app or title its host names.

Owners: `ArtworkFetcher` gets a hero and a logo stage after the covers' and the icons', games on screen
first, so a library fills once in the background and never by moving the focus; `ArtworkStore` keeps
both beside the cover with misses remembered; `Game` gets a `logo` path next to `artworkWide`;
`SteamGridDb` asks for heroes and logos through the call it asks for covers with. "Choose artwork" offers
them too.

### A game without any

The logo's place takes the game's name in the title face, at the logo's height, two lines at most. The
wide art's place takes the cover, in the same composition as a hero, so it looks meant:

- the cover scaled to fill the screen, blurred until no shape reads, under the same shades;
- the cover itself, sharp and whole, standing at the right where a hero has its figure, its edges faded
  into the blur;
- a game with no cover: the theme's ground and wash in the platform's colours, and the name.

The blur is made once with the decode, small (about 160 pixels wide, stretched), not a blur pass a frame.

### Sizes

The drawing gives the art 1280 x 600 of 1280 x 800 and lets the shade take the rest. Steam's hero is
1920 x 620 (3840 x 1240 for `2x`), so filling 32:15 shows about two thirds of its width: from the drawn
point 60% across, with no player's choice at first.

| Screen | Area | Source | Texture |
| --- | --- | --- | --- |
| 1280 x 800 | 1280 x 600 | 1920 x 620 | as it is, about 5 MB |
| 1920 x 1080 | 1920 x 810 | `2x`, else 1920 x 620 enlarged 1.3 times | 2508 x 810, 8 MB |
| 3840 x 2160 | 3840 x 1620 | `2x` enlarged 1.3 times | 3840 x 1240, 19 MB |

A decode scales to the height the screen needs and never up. A tall screen crops the art to the upper
third and stands the name and the rows under it.

### Moving quickly

- The covers' row moves as the grid does now; only the art behind waits.
- When the focus has rested 120 ms, the art is asked from the image loader, decoded and scaled on
  its workers. Moving on drops the request, and a dropped one that no worker took is never decoded.
- The one before stays until the next has landed, then they cross in 250 ms. The name, line and buttons
  change at once, so nothing the player reads is late. After the cross nothing moves and no frame is drawn.
- Kept: the shown one, the one crossing out, and those of the neighbours to either side, asked for once
  the shown one landed; four at most, 76 MB at 4K and 20 MB at 1280 x 800.
- A step never downloads: art not on disk yet is the fallback above, and crosses in when it lands.
- `GameTint`'s rest and fade are the same idea; Showcase uses one clock for both, so colour and art
  arrive together.

## Phases

1. Pictures of the three at 1280 x 800 and on a television, before any code.
2. The seam: what the shell draws around the shelf (top bar, dock, prompts, grid) becomes one style
   object with today's as the first.
3. Showcase first, then Wall, then Split, each usable from start to a running game before the next.

## Progress

- 2026-12-22: the three are drawn and were shown; the player likes Showcase very much, the game's wide
  art filling the screen above all, so it is built first. Its art has to be there for games from
  every store and console, not only Steam's, whose library brings wide art and logos.
- 2026-12-22: the player approved every drawing: Showcase, Wall, Split and the coloured menus (409).
  They are built as drawn.
- 2026-12-22: wide art and logos are fetched for every store's games and, with a SteamGridDB key, the
  rest, once a style asks for them. Not built or run yet.
- 2026-12-22: the seam is built: `HomeStyle` and `ShelfTiles` out of `HomeGrid`, the shell and the app on
  them. Its before and after frames are still to be compared.
