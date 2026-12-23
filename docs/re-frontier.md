# RE frontier: iiSU

What of iiSU's UI and UX has been recovered from its code, and what is still
guessed. G002 builds only on rows marked grounded.

## Source

- `iiSU-Alpha-7.4.apk`, release `0.0.7.4` of `iisu-network/iiSU`, 128,322,093
  bytes, sha256 `0e9008b2b66c48f98edb7cfa42b3dbde2185ea439179ac673ed2e360769de6e8`.
  Fetch with `gh release download 0.0.7.4 -R iisu-network/iiSU -p iiSU-Alpha-7.4.apk`.
- Decompiled with jadx 1.5 into `scratch/iisu-re/jadx/` (gitignored; nothing
  from the APK enters git). App code is 56 classes under `com/iisulauncher`;
  the UI is Jetpack Compose, R8-obfuscated into `defpackage/`.
- Evidence with `file:line` citations: `reference/iisu/`; summary in `reference/design-reference.md`.
  Both are in the private `opensu-re` repository, checked out at the gitignored `docs/reference/`.

## Chain

| Step | State | Evidence |
| --- | --- | --- |
| UI framework: Compose root, custom Canvas tile renderer ("Browser2") | grounded | `reference/iisu/screens.md` §1 |
| Screen inventory, dialog router, settings pages, onboarding steps | grounded | `reference/iisu/screens.md` §2–5; detail screen did not decompile; ROM section read with Ghidra in `reference/iisu/navigation.md` |
| Home grid geometry: rows, columns, gap, fill order, paging, page pill | grounded | `reference/iisu/home-grid.md` §1 |
| Top bar: layout, title pill, status pill, clock, profile button, friends stack, corner hints | grounded | `reference/iisu/home-grid.md` §2 (Ghidra); status pill x offset on non-default device classes behind an unrecovered jumptable |
| Dock: items, bottom-centre capsule geometry, glass colours, icons, selected scale, not focusable, L1/R1, visibility policy (pinned on Home, 1200 ms reveal elsewhere), 250 ms show/hide | grounded | `reference/iisu/navigation.md` §1 (Ghidra `bk2.Y`); slide direction and whether a dock tap plays the domino cue not traced |
| ROMs category modes: Standard grid 2×4, XMB (vertical) and Carousel (horizontal) metrics, menu picker, persistence; ToggleMode unused | partial | `reference/iisu/navigation.md` §2 (Ghidra `gh3.E`/`gh3.d`); XMB/Carousel labels, hero and scrim drawing in `l39`/`nz3` not read; gz6.List has no picker or renderer. openSU keeps the grid alone (plan 494) |
| ROM browser modes inside a console: Grid / list styles | partial | `reference/iisu/navigation.md` §3; defaults and renderer rule grounded, VerticalCarousel disabled; no ROM picker for `fa0`/`ia0` found, list style to XMB path mapping open |
| ROM title source: iiSU has no local name database; it scrapes ScreenScraper/TheGamesDB per user key (`api.screenscraper.fr`, `api.thegamesdb.net` strings) and ships `psvita_title_ids.json` for Vita only | grounded | strings in the jadx output (`tg6` opens the Vita table); the scrape flow itself not read. openSU uses libretro-database instead (`project-state.md`) |
| Tile composition: chrome, frame nine-patch, art fit, tint, logo, focus ring | grounded | `reference/iisu/home-grid.md` §3; logo condition and dark chrome read with Ghidra |
| "Jump back in!" and "Been a while" tiles: size and game choice | grounded | `reference/iisu/home-grid.md` §1.4 (Ghidra); how the tile body is drawn is untraced |
| Grid insets from the HUD (`er3`, `dl3`, `jj2.q0`) | grounded | `reference/iisu/home-grid.md` §2.1; measured-HUD callbacks' call sites not recovered, captures match the unmeasured values |
| Palette | grounded | `reference/iisu/home-grid.md` §4 |
| Input routing, section cycling, grid focus rules incl. page crossing, repeat, triggers | grounded | `reference/iisu/input-sound.md` §1 |
| Per-screen key maps for Compose screens | partial | `reference/iisu/input-sound.md` §6, not re-read against source |
| Touch: corner prompt chips tap their button (B, A, + Start, − Select) with no touch look or glyph swap; dock icons tap; a bottom-middle tap reveals a hidden dock for 3200 ms; grid drag follows 1:1 past the slop, a paged release flips on a fling or 0.18 page (2 slops min) with a 260 ms snap, flow flings; long press is the system timeout; a scrim tap dismisses; system Back is B; no on-page back arrows, the one glass icon button is 52 dp | grounded | jadx `jj2.b` (chips), `g23` (dock reveal), `pb0` (grid drag), `xe4.i` (icon button); `InputMode {Controller, Touch}` has no setter found. openSU adds a top-bar Back and Menu button and 48 dp chips shown while touch was the last input, which iiSU has not |
| Haptics | grounded | `reference/iisu/input-sound.md` §2 |
| Sound effects and domino cue | grounded; effects played (`audio::`), Domino cues not (openSU has no tabs) | `reference/iisu/input-sound.md` §3; home grid moves play `Navigation.wav` |
| Music presets, loop windows, fades | grounded | `reference/iisu/input-sound.md` §4 |
| Motion: focus, domino entrance, pulse, dialogs, startup | grounded | `reference/iisu/motion.md` §1–4 |
| Motion: idle pause default, domino replay on return, art fade-in | missing | `reference/iisu/motion.md` §6 |
| Status pill bell while tasks run: Material indeterminate ring (of6.a, stroke 3, surfaceTint) of f4 = clamp(22c,10,28) behind a bell icon box f9 = clamp(50c,18,62) at (f7, f8) = (max(0, fE15 - fE13), clamp(1c,0,6)) | partial | `a32.java:5472` (a32.n), sizes `a32.java:5896-5919`; the Box alignments wj0.o/wj0.k are unresolved, so how the ring shows around a larger icon is not known |
| Game launch: pulse, OpenAppRom sound, music cut, 350 ms, then the app; no launch screen on one display ("LaunchScreen" is the dual-screen display chooser) | grounded | `reference/iisu/launch.md`; three callbacks on the launch path unresolved. openSU's launch panel is its own, since a PC game needs seconds to show a window |

Spot-checked against the decompile: setContent call, dialog state names, 3×4
default grid, gap defaults, page-dot colour, focus scale timings, trigger
thresholds, music loop window, D-pad repeat throttle, Been a while window,
dark chrome rule (dexdump).

Methods jadx fails on are read with Ghidra over the DEX bytecode
(`shared/re-harness` `ghidra-re` skill, `DecompileMatching.java`), cited as
`ghidra:<function>`.

## Corrections to earlier notes

- iiSU is a Compose app. The earlier claim that it is not rested on one import
  count in un-obfuscated files.
- `assets/shaders/*.glsl` are AndroidX Media3's stock video-effect shaders, not
  iiSU colour grading, and say nothing about its look.
- `domino_icons_*` are not friend-count notification tiers; they are the section
  change cue, chosen by how many tiles the destination shows.
- The Home grid chrome is not always dark: `ya0.e` is the theme background's luminance below 0.5.
  Ghidra decompiled that expression to a literal `true`; dexdump shows the bytecode.
- `OpenAppRom.wav` plays on every game launch; jadx dropped the lambda that triggers it, which read
  as "never played". The `makeCustomAnimation(0,0)` once cited for game launch restarts iiSU's own
  task; games open with no custom animation.
- iiSU does not promote titles to feature tiles. Wide and tall tiles come from
  widgets and user resizing.
