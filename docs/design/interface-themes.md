# Interface themes

An interface theme is a whole console-menu feel chosen by one setting, Settings › Appearance ›
Interface theme: palette, type, shape, spacing, Home's layout options, the interface sounds and the
menu music. A theme is a folder of data, so a new one is a folder, not code. Choosing a theme
gives what it sets back to it: the Home layout the player had picked (Settings › Appearance) and
the interface sounds (Settings › Audio, back to Theme's) go back to the theme's. The interface style is kept for each
theme (Interface styles, below).

Status: built, every key below; `docs/plans/channels-theme.md` is the plan it came from.

## Where themes live

- Shipped: `assets/interface-themes/<id>/`. `backlit` (Backlit: every
  colour the chosen game's, starting in Showcase; `docs/plans/own-default-look.md`) is the default, listed
  first; `marquee` and `field` are two looks of their own; `glass` is the look openSU had before, and `channels`
  (`docs/plans/channels-theme.md`) has pages of wide tiles. All are plain themes in the same format, each with a light
  and a dark side.
- The player's: `<data dir>/interface-themes/<folder>/` (on Linux
  `~/.local/share/opensu/interface-themes/`), listed after the shipped ones with the id
  `user/<folder>`. Installed under `~/.local`, the assets are that same folder, so its folders are
  the shipped ones and listed once.
- From the catalogue: in the player's folder too, each marked by a `.catalogue.json` of openSU's own
  (Get more themes, below).
- A folder counts when it holds `theme.json` and its name does not start with a dot. The folder rule is `theme::ThemeFolders`, which the
  console art themes (`<data dir>/themes/`) follow too: an id with a path in it names nothing.

## Owners

| Owner | Does |
| --- | --- |
| `src/theme/interface_theme.*` | The tokens with their defaults (`InterfaceTheme`) and the strict reader (`parseTheme`, `readTheme`), on one of its sides (`Side`) |
| `src/theme/theme_script.*` | A theme's `theme.lua` in the plugins' sandbox: which layers it draws and the shapes it records |
| `src/ui/script_art.*` | Those shapes as geometry, kept until the window or the layout changes; a script that fails is dropped with a toast |
| `src/theme/contrast.*` | How readable one colour is on another, and the nearest shade that is |
| `src/theme/game_colours.*` | A palette in the colours of a game's art, its accents (`inGameColours`) or all of it (`inGameHue`), and between two palettes |
| `src/theme/interface_themes.*` | The themes there are (`list`), the theme and side a choice stands for (`choiceOf`), one by id (`open`), or the default when it does not open (`openOrDefault`, logged) |
| `src/theme/theme_folders.*` | Shipped and player folders, ids, `user/` |
| `src/theme/theme_check.*` | Whether a theme is fit for others: it opens whole, its words read in any game's colours, its script draws at every window shape. The shipped themes' tests and `opensu --check-theme FOLDER` are this one check |
| `src/theme/theme_catalogue.*` | What is the themes' own of the catalogue: its limits, and the check a downloaded theme passes |
| `src/catalogue/*` | An index read strictly, its entries in the player's folder (put there whole, taken away, told from the player's own), and the worker that does it. The plugins' repository goes through it too |
| `src/app/themes_controller.*`, `themes_screen.*` | The Get more themes page and a theme's own page |
| `src/app/interface_theme_settings.*` | The rows (the theme, Dark mode, Get more themes, Colour from the game), which start Settings › Appearance, and `current`: the one theme in force, which `ShellApp::applyLayout` hands to the shell |
| `src/ui/interface_theme.*` | The tokens as the toolkit's `gpu2d::ui::Theme` |
| `ui::Shell::setTheme` | The face (`InterfaceText::useFace`), the HUD's ground, ink and clock bar, the grid's tiles (`TilePainter::setTheme`, the focus grow) and page (`HomeLayoutInput::page`), the screens' theme |
| `src/ui/game_tint.*` | When the palette goes to the focused game's colours and back (`GameTint`); `ui::Shell` hands it to the HUD, the screens and the keyboard |
| `src/ui/home_layout.*` | A page of set columns (`SetPage`): its cells' size, the fill order, the wells (`emptyCells`) |
| `InterfaceThemeSettings::style`, `styles`, `pickStyle` | The interface style: the one the player picked in this theme, else its `home.style`; the ones it offers; picking one |
| `InterfaceThemeSettings::homeMode` | The Home layout (Scrolling, Pages, Dense): the player's, else `OPENSU_HOME_MODE`'s, else the theme's `home.scroll` |
| `src/app/interface_sounds.*` | The interface sounds: the player's choice, else the theme's `sounds.set` with its folder's files over it (`theme::soundFile`) |
| `src/app/menu_music.*` | The theme's `music`, looped at the interface sounds' volume while Settings › Audio › Menu music is on, that volume is not 0 and no game runs |

## `theme.json`

UTF-8 JSON, at most 64 KiB. Every key below is optional but `format` and `name`; a key the format
does not know, a value of the wrong type or out of its range, a colour that is not `#RRGGBB` or
`#RRGGBBAA`, or a path that is not inside the folder refuses the whole theme, with why in the log
(`theme` tag), and the shell stays on (or falls back to) the default. A theme sets only what it
changes; everything else keeps the tokens' defaults, which are Glass on its light side.

| Key | Value |
| --- | --- |
| `format` | `1` |
| `name` | What the setting shows, at most 48 bytes |
| `author`, `note` | Who made it; one line for the row: whose and its licence (at most 160 bytes) |
| `licence`, `version` | At most 48 and 24 bytes, shown in the catalogue, which asks for both |
| `palette` | Colours, below |
| `light`, `dark` | The theme's two sides, below; both or neither |
| `type` | `face` (a `.ttf` or `.otf` in the folder, at most 16 MiB; openSU's Cal Sans when unset), and `title`, `heading`, `body`, `caption`, `value`, `hint`, `toast` in dp, 6 to 64 |
| `shape` | `radius`, `smallRadius` (0 to 40 dp), `outline`, `focusRing`, `focusGap` (0 to 8 dp) |
| `spacing` | `gap`, `pad`, `section` (0 to 64), `rowHeight`, `compactRowHeight` (to 160), `sidebarWidth`, `contentWidth`, `dialogWidth` (to 1200), `hintBarHeight` (20 to 120), in dp |
| `tiles` | `style`: `glass` (iiSU's chrome and turning ring) or `channel` (a white glossy body, a thin edge, empty slots as wells, an accent outline on focus) or `label` (a flat card with the picture on it and the name under that; focus colours the whole card `focus`); `grow`, the focused tile's scale, 1 to 1.3; `body`, `edge`, `well`, `focus` colours; `aspect`, a tile's width over its height on a page of set columns, 1 to 2 |
| `home` | `style`: `tiles` (unset), `showcase`, `wall` or `split`, the interface style until the player picks another in this theme; `styles`: a list of the styles the theme works in, `style` among them (unset, all four); `lightArt`: whether a light theme's Showcase is light, with dark words on art fading into its ground (unset, Showcase is dark in every theme); `scroll`: `scrolling` or `pages`, the scroll mode until the player picks one; `columns` (1 to 8, the fewest across), `rows` (1 to 6, 3 unset) and `fill` (`rows` or `columns`), the page of pages mode, below; `clockBar`: a band along the bottom edge the dock stands on, with the time and the date; `pillClock`: the time in the top bar's pill |
| `showcase` | What the Showcase style draws: `art` (`true`; `false` leaves out the game's art and logo, and the covers are large), `covers`: `upright` or `square`, `names` under the covers, and `ring`, the focused cover's outline: `ink` or `accent` (`focusRing`, with a gap) |
| `sounds` | `set`: `marimba`, `glass` or `pluck`; `folder`: a folder in the theme with the effects' files (`assets/sounds/README.md` names them), each Ogg Vorbis or WAV up to 4 MiB; an effect it lacks plays `set`'s |
| `gameColours` | `true`, `false` or `"full"`: whether Colour from the game may tint the theme, and with `"full"` every colour of it; unset, a theme that names its `accent` keeps its colours |
| `music` | An Ogg Vorbis or WAV loop in the folder, at most 16 MiB, played behind the menus when Settings › Audio › Menu music is on |

`palette` keys: the toolkit's `ground`, `surface`, `control`, `controlFocused`, `selected`, `ink`,
`inkMuted`, `inkFaint`, `accent`, `accentEnd`, `onAccent`, `track`, `focusRing`, `focusFill`,
`focusFillEnd`, `onFocus`, `accentInk`, `divider`, `cardShadow`, `washStart`, `washEnd`, `scrim`, `toast`,
`toastError`, `onToast`, `onToastError`, `danger` (gpu2d `ui::Palette` says what each colours), and the shell's
`groundTop` and `groundBottom` (Home's ground, washed top to bottom), `groundDots` (a dot
grid, `true` or `false`) and `chromeInk` (the top bar's pills, breadcrumbs, touch buttons, corner
prompts and their glyphs). The HUD's glass under them is dark when `groundTop`'s luminance is under
half (`ui::glassLook`), as the dock's pill is.

### Light and dark

A theme with two sides has a `light` and a `dark` object, and everything outside them is both sides'. A side sets colours
alone: `palette`, `tiles` (`body`, `edge`, `well`, `focus`) and `home.lightArt`, so the switch never moves anything. A
colour stands in one place: in the shared part, or in the sides. One in both refuses the theme, as does one side without
the other. Both sides are read whenever the theme is, so the switch never meets a broken one.

```json
{
  "format": 1,
  "name": "Dusk",
  "palette": { "accent": "#FFB27A", "groundDots": false },
  "light": { "palette": { "ground": "#F6EFE6", "ink": "#2B2733" } },
  "dark": { "palette": { "ground": "#221E2B", "ink": "#F3EFF8" } }
}
```

Settings › Appearance › Dark mode, under Interface theme, chooses the side (`darkMode` in `settings.json`); it is not
there for a theme with neither, which has a single look. It is one choice for every theme: going from one to the next keeps it.
Before 2026-12-29 the sides were themes of their own. `InterfaceThemes::choiceOf` reads their ids, in a
settings file or after `--theme`: `glass-dark`, `channels-dark`, `marquee-dark` and `field-dark` are the theme on its dark side,
`backlit-light` is Backlit on its light one, and with no `darkMode` kept, `glass`, `channels`, `marquee` and `field` are on
their light side and every other theme on its dark one.

### Interface styles

Interface style comes under the theme's own rows in Settings › Appearance and offers `home.styles`; a theme with one has no
such row there, in Quick settings or in the Layout panel. A theme shows in its `home.style` until the player picks another,
which is kept for that theme alone (`interfaceStyles` in `settings.json`, by the theme's id), so each theme comes back as it was
left. One the theme no longer lists is passed over. Until 2026-12-29 one style covered every theme (`interfaceStyle`): it is
read once more and goes to the theme in use, where that works in it.

### What a colour left out follows

`accentEnd` and `focusFillEnd` are the far ends of the accent's and the focus fill's gradients,
`accentInk` what values are written in, `washStart` and `washEnd` the wash over every ground from its top
left and bottom right corners. A theme written before them states none, so its own colours decide:

- It names `accent`: the accent and the focus are that one colour, no gradient; `focusRing` is the
  accent, `onFocus` is `onAccent`, `focusFill` the accent moved just far enough for `onFocus` to read on
  it, and `accentInk` the accent moved until it reads on `surface`.
- It names `ink`: `divider` is a faint trace of it.
- It names `ground`, `groundTop` or `groundBottom`: no wash.

### Colour from the game

The image loader reads two colours off each picture as it decodes it (gpu2d `image::swatchOf`), so a
frame never does. `ui::Shell::tint` gives `GameTint` those of the focused tile; once the focus has rested
180 ms the palette fades there in 280 ms and is then still. The accent, focus fill, ring, value ink,
chosen tab, ground and wash change; the inks, cards and tiles stay the theme's,
but for the `channel` style's focus outline. Every shipped theme takes part. A theme that keeps its colours has no such row in Settings. Whatever the art, body
text keeps 4.5:1 (`theme::readable`). Gray art, and tiles that are no game, take the theme's own colours.

A theme with `"gameColours": "full"` goes further (`theme::inGameHue`): every colour, the inks and cards included, takes
the hue of the art's first colour and keeps its saturation and its luminance, so every contrast the theme was made with
holds in any hue. Grays, and `danger`, `toastError` and `onToastError`, stay.

### The page

Without `home.columns` a page of Pages mode is the default's: as many square tiles across as fit, filled
column by column, the next page peeking in. With it the page is set: `rows` rows fill the
height and as many columns of about `tiles.aspect` as reach from one page arrow to the other, `columns`
at least, one page to a screen; a tile gives up to 15% of its shape for that. It fills in `fill` order, its cells past the last tile are drawn as empty slots (wells in
the `channel` style), a turn slides the page, and Left or Right off its edge turns to the next
page even where that page's row is empty. A screen taller than wide takes the lesser of `columns`
and `rows` across and as many rows as fit, up to 6. A screen with room for more shows more
tiles, not larger ones: a row joins while a cell would pass 360 dp across. The icon size (Settings › Appearance) off its default scales a set page's cells,
never past one the page can hold, and the page holds as many across and down as then fit. In the `channel` style
a game's art is cut to fill the cell.

### The clock bar

`clockBar` draws a band as tall as the dock's row along the bottom edge. The time stands
before the dock and the date after it where the corner prompts leave them room; elsewhere the top bar's
pill shows the time.

Layout assumes a face whose capitals stand about 0.70 of the em (`ui::capHeightPerEm`), as Cal
Sans's and Nunito's do.

## `theme.lua`

A theme that needs more than the keys above adds a script. It returns a table with a function for each
layer it draws, called with a pen when the window or the layout changes, never per frame:

```lua
return {
  edge = function(d)
    d:fill({0, d.rows, d.width, d.rows - 60, d.width, d.height, 0, d.height}, "ground")
  end,
}
```

| Layer | Where |
| --- | --- |
| `ground` | Over the ground of Home, Library and Showcase, under everything on it; Settings and other pages of the toolkit keep a plain ground |
| `edge` | Showcase's lower edge, over the art and under the covers; with it the art no longer fades out there |

The pen has `width`, `height`, `rows` (where Showcase's covers start), `dark` (whether the theme shows its dark side) and these calls. Lengths are dp from
the window's top left; a colour is a `palette` key, which follows the game's colours, or `#RRGGBB[AA]`, with
an opacity after it.

| Call | Draws |
| --- | --- |
| `d:fill({x, y, ...}, colour, opacity)` | A convex shape |
| `d:line({x, y, ...}, width, colour, opacity)` | A line through the points |
| `d:box(x, y, width, height, radius, colour, opacity, to, toOpacity, across)` | A box, washed down or across to a second colour when there is one |

It runs on the frame loop, so it has Lua's basics and `math` only: no `string`, `table`, `utf8` or `pcall`,
whose loops the limits cannot reach. The limits are 256 KiB of source, 8 MiB of memory, 5 million
instructions, 150 ms and 20,000 points a layer. A script that breaks one, or fails, is left out for the run:
the theme shows without it and a toast says so.

## Get more themes

Settings › Appearance › Get more themes lists the themes of their own repository, `opensu-themes`
(`docs/plans/theme-code-and-catalogue.md`): each with its picture, name, author and note, and Get, Update, Use and
Remove on its page.

- **The index** is `index.json` on the repository's `main`, with `index.json.sig` beside it, the Ed25519
  signature `net::SignedFeed` checks: the emulators' release sources go through the same code and key. The newest
  one read is kept as `<data dir>/theme-catalogue/index.json`, so the page has its list offline; an older or unsigned one is
  ignored. `OPENSU_THEMES` and `OPENSU_THEMES_KEY` name a stand-in ([environment.md](../guide/environment.md)).
- **An entry** has `id`, `name`, `author`, `licence`, `note`, `version`, `commit`, `preview` and `files`, each with `path`,
  `size` and `sha256`; and `styles` for a theme that lists its own, which its page shows. Files are read at `<repository>/<commit>/themes/<id>/<path>`: a commit does not change, so
  neither can what the checksums were made from. Entries hold no address. One whose id is no plain folder name, whose
  path leaves the folder or is hidden, or that is past 64 files or 48 MiB is left out.
- **Getting one** downloads into `.getting-<id>` beside the target, checks each file's size and SHA-256, opens the
  whole theme with the reader and the script's sandbox, writes the mark, and only then moves it in place. A failed or cancelled
  download leaves the theme that was there; what a killed run left is tidied at the next start.
- **The mark**, `.catalogue.json`, names the id, the version and each file with its checksum. A folder without one,
  or whose files are not the mark's, is the player's own: never replaced, never removed, and the page says so.
- **An update** is other files than the mark's; the version is what the player reads. It is only offered. With a
  theme from the catalogue here, the index is read at the start and daily; without one, nothing is fetched until the
  page opens.
- **Removing** the theme in use goes back to the default first. One updated while in use is shown anew.

## What a theme cannot do

It draws and nothing more: no files, no URLs, nothing fetched, no programs. Its files are opened only through the loaders
openSU uses for its own (FreeType through gpu2d's `Text` for a face, `audio::decodeSound` for
sounds, which refuses more than `audio::decodedLimit` of decoded sound), and only files inside its
folder, links followed and checked: the sounds folder's files each time they are loaded.

## A minimal theme

`<data dir>/interface-themes/dusk/theme.json`:

```json
{
  "format": 1,
  "name": "Dusk",
  "author": "You",
  "note": "Your own theme",
  "palette": {
    "groundTop": "#2B2733",
    "groundBottom": "#1B1726",
    "groundDots": false,
    "chromeInk": "#E6E4EE"
  },
  "tiles": { "aspect": 1.5 },
  "home": { "scroll": "pages", "columns": 4, "rows": 3, "fill": "rows" },
  "sounds": { "set": "glass" }
}
```

## Checking it

`opensu --check-theme FOLDER` says what is wrong with a theme and exits with 1, or says nothing: the
format, the contrast, and the script at four window sizes, on both sides. `theme_catalogue_test` reads indexes, good and bad, and
installs from a stand-in repository: bad checksums, files cut short, cancelled, broken themes, the player's own folders.
`themes_controller_test` goes through the page: get, use, a failed update, an update in use, removal, offline.

`theme_script_test` runs the shipped scripts at four window sizes and refuses the ones that never end; `interface_theme_test` measures the contrast of every shipped palette, plain and in the colours of art of
every hue, checks what an older theme's missing colours follow, opens the shipped themes, refuses broken manifests and sound files outside
the sounds folder; `settings_controller_test` (`interfaceThemeIsChosen`, `interfaceSoundsAreChosen`)
steps the rows, and `eachThemeHasItsStyles` the styles of each theme; `game_tint_test` the rest and the fade. In the running product, a hidden openSU in its own home with `"interfaceTheme"`
set in `settings.json` logs `interface theme <name> from <folder>` and its frames show the theme;
with the theme's sounds it logs `<n> of 12 UI sounds are <name>'s`, and with `--sound` and
`"menuMusic": true`, `menu music <name>: <seconds> s from <file>` and `menu music plays`
(`SDL_AUDIO_DRIVER=disk` writes what the device plays to a file).
