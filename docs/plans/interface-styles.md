---
id: 408
title: Entirely different interfaces to choose from, with more room for games
status: done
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
| Tiles, focus, scroll, page pill and arrows | `HomeGrid` (a `CellGrid::Cells` in the navigator's root screen), laid out by `HomeLayout` or `ListLayout` as `section_view`'s `presentationOf` says | One flat list of `ShelfItem`s; the shell's `frameGrid` gives it the insets the HUD keeps |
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
and a style without them only has the shell leave them out while Home is in front. What
Showcase, the second, added:

- **The shelf in rows:** `library::visibleRows` gives the same tiles as `visibleShelf` grouped, a game
  standing in each row it belongs to; the tiles stay one flat list, so the focus is still an index.
- **Its own bars:** a style that `drawsBars` gets the tabs, the clock and battery and whether a finger is
  in use, and the shell leaves out its top bar, dock and ground while no page covers Home.
- **Places beside the tiles:** `pressed()` says what A does on the focus (play, details, menu, a section,
  Settings), as sections and buttons are the style's own spots.
- **Wide art:** `wideArt()` says whether and how large, `wideArtWanted()` which games first.

The check is a frame of Home, Library, a folder, List and a set page before and after, the same to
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
- The art is asked from the image loader as the focus lands, decoded and scaled on its workers. Moving
  on drops the request, and a dropped one that no worker took is never decoded.
- The one before stays until the focus has rested 180 ms and the next has landed, then they cross in
  280 ms. The name, line and buttons
  change at once, so nothing the player reads is late. After the cross nothing moves and no frame is drawn.
- Kept: the shown one, the one crossing out, and those of the neighbours to either side, asked for once
  the shown one landed; four at most, 76 MB at 4K and 20 MB at 1280 x 800.
- A step never downloads: art not on disk yet is the fallback above, and crosses in when it lands.
- The rest and the fade are `GameTint`'s own, so colour and art arrive together.

## Showcase as built

- A on a cover opens the game's details, as a tap does; Up from the first row goes to the sections. Start is
  still the menu and Y the search. The row of buttons (Play, Details, menu) the drawing had is gone since
  2026-12-23 (478): it could be reached with a controller only from the first row.
- A drag across moves the row under it, one down steps the rows. With a finger the line of sections has Back,
  Search and the Guide menu too.
- A folder, store or console shows the art of the game played last in it that has some, wide art
  before a cover, so Library fills the screen as Home does.
- White words on a dark scene in every theme; a light theme lends its accent to a dark ground.
- The corner prompts show in every style since 2026-12-26 (581). Left out, as in the drawing: the launchers' and
  downloads' badges.
- A shade under the sections was added to the drawing's, for heroes with a bright sky.
- Other pages (Library, a folder, a search) show what they hold by kind, each kind wrapping in lines.
- The game without wide art was judged on real ROM covers in a still made outside the product.

## Wall as built

- Library is every game, as drawn ("All games"): its folders, consoles and stores are in the sidebar, so
  they are not tiles too. Giveaways and the add tiles stay after the games.
- The sidebar's icons are the drawing's: one each for the consoles and the stores, which A opens in
  place once the names show. Settings is at the foot; with a finger the Guide menu is over it.
- Its open form is not in the drawing: names and counts over the covers, which dim a little.
- A on a cover opens its details as in iiSU's style, since no Play button is in view.
- Up from the first row reaches Search and the sort; the sort opens the Layout panel. A filter in force
  stands after the count.
- The caption says what is in the game's way (not installed, an update), else when it was played; a
  long name takes two lines.
- The ground is the focused game's wide art where there is any on disk, else its cover, blurred. Wall
  downloads none for it, as the blur leaves only colour.
- "Cover size" is iiSU's icon size: the default makes the drawing's seven columns.
- A window under 480 dp wide has no sidebar beside the covers; a button on the line opens it.
- White words on a dark ground in every theme, as Showcase; no badges.

## A finger

The buttons a finger needs come once it lifts, so nothing moves under its first press; the press itself
is known as a finger's at once (`HomeStyle::setFinger`).

## Covers of another shape

For Showcase and Wall (422): a cover fills its tile, cut at its sides or its top and bottom, while no
more than about a third is cut away, which takes a square in a 2:3 tile. Any other (a landscape
console box) stands whole, as large as fits, on a plain dark card. Appearance › Behind covers that do
not fit brings back a blurred copy behind it; there a cover stands whole once a quarter would be cut.
The Channels themes' tiles follow the same choice, their art standing where it did. The row shows only
where it does something, so not with iiSU's glass tiles. A game without a cover shows its name.

## Split as built

The drawing's parts, all of them, and where real content made it differ:

- The line under the title leaves out the maker and the year where no store says them (GOG, a ROM with no
  match). "Update available" and "Playing now" stand on it too.
- A box stands only for what is known: Last played always; Play time once there is any; Size for an
  installed game's folder or a ROM that is one file (a disc's `.cue`, `.gdi` or `.m3u` only names its
  files, so it has none); Saves for a ROM's slots and Epic's cloud. Size and Saves are read once the focus
  has rested, so a held Down reads nothing.
- Versions that do not fit end in "3 more", which opens the game's details. Details takes the place of
  Settings for a game that has none.
- The list has its own sort, by name at first, with running games, favourites and games not installed under
  their letters; those not installed are fainter. In another order there are no letters, and L2 and R2 move
  a screenful. Home keeps its own order and has no letters.
- The places (Home, Library, folders, consoles, stores, Settings) take the list's stead, by Left or A on
  the place's name, which the drawing does not say. An angle to the left before that name shows it.
- The names and places have the size of a Settings row's label, from the theme, where the drawing has them
  a third smaller, too small on a 7 inch screen. The rows, their small covers and letters follow it, so 17
  names show at 1280 x 800 in place of 21; the list is 400 wide in place of 340, and its heading is larger.
- Over a game's picture the clock and battery stand on a little shade, since bright art hid them.
- A folder's page is its games' covers, with its name, how many there are and Open on one line over them;
  the drawing has no folder (567).
- A tall window has the page over the list. A finger gets rows at least 50 apart, three lines before
  the place's name, Back and the sort.

## The style picker

Settings › Appearance starts with a card of the styles as small pictures, drawn as it runs from the
covers of the games played last and one wide picture, the chosen one outlined. Left and Right look, A
chooses. The Layout panel has the same choice as a plain row. The rows of iiSU's style (Home
layout, Pin navigation bar) show with it alone, and Icon size with it and, as Cover size,
with Wall and Showcase.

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
- 2026-12-22: Showcase and the style picker are written.
- 2026-12-22: `showcase_art.cpp` did not compile with libc++ (Android, macOS), whose file clock counts in 128 bits; fixed.
- 2026-12-22: both looked at on the Ally's own library at 1920 x 1080 with the pad's buttons: the picker,
  Home, its rows, buttons and sections, Library and the Layout panel. Left for Showcase: a light theme,
  a finger, a tall screen, 1280 x 800, and iiSU's frames against those from before the seam. Then Wall
  and Split.
- 2026-12-22: Wall is written: the style, its sidebar and line, its picture in the picker, and focused
  tests. Not looked at in the product yet. Then Showcase's and iiSU's frames above, and Split.
- 2026-12-22: Wall, and Showcase in the light iiSU theme, were looked at on the Ally's library at 1280 x
  800, 800 x 1280 and 1920 x 1080, with buttons and a finger. Put right there: the first finger's tap
  after a pad started the game in place of showing it; the third row and those under it stood too low;
  cards and Add did not take the covers' corners, and Add was dark on dark. A window under 480 dp is
  tested, not looked at. Then Split.
- 2026-12-22: the seam is built: `HomeStyle` and `ShelfTiles` out of `HomeGrid`, the shell and the app on
  them.
- 2026-12-23: iiSU's style is as it was before the seam: ten pages each at 1280 x 800 and 1920 x 1080 on
  the Ally's library, from this build and from 054b41f01^, differ in the clock, the badges beside it and
  how far the focus ring has turned, and in Channels in the tiles' body, plain now (422).
- 2026-12-23: Split is begun. The drawing's line under the title has who made the game and when, which
  openSU did not know: Steam says both of its games (`SteamFacts`, in the request its tags come
  with) and Epic's metadata names the maker. A GOG game and a ROM not matched to a Steam app show
  neither.
- 2026-12-23: Split is written: the style, its page's facts (`GamePage`), its own sort, its picture in the
  picker, and focused tests.
- 2026-12-23: Split was looked at on the Ally's library at 1280 x 800, 1920 x 1080 and 800 x 1280, with
  buttons, a pointer and a finger, the volume display and the Guide menu over it. Put right there: nothing
  showed how the places are reached; the clock was lost on bright art; a card without a cover showed its
  shadow through; the first version's note was cut by a rounding. That last one is not looked at again yet.
- 2026-12-23: Split's names are as large as Settings' rows, with tests. Looked at on the desktop's library at 1280 x 800 and
  1920 x 1080: names and heading read well, long names end in three dots, and "Installed" on a
  version shows whole.
- 2026-12-23: Wall, Split and Showcase were looked at in a phone-sized window (411 x 914 dp, the desktop's library, a
  finger): Wall's four columns, its button that opens the places over the covers, Split's page over its list and
  Showcase's rows all read well and nothing is cut. Every style asked for is shown, so this is done; how hard
  Showcase's buttons are to reach is 478.
- 2026-12-25: plan 564 takes Wall's opened names and Split's list of places away: both are the Guide menu, and
  Wall keeps the rail of icons.
