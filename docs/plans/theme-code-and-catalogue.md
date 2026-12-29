---
id: 566
title: Themes as separate files that can carry code, and a catalogue that keeps growing
status: in-progress
created: 2026-12-25
---

# Themes as separate files that can carry code

Asked 2026-12-25: themes should be files of their own, beside openSU, so the catalogue can keep growing;
plain data probably cannot describe every look, so code (a DLL or something like it) seemed the better fit.
The user holds the form loosely.

## Design

- A theme stays one folder, as now (`docs/design/interface-themes.md`), and one that needs more than
  `theme.json` says adds a Lua script to it. Most themes need none.
- Lua and not a DLL: one file works on Linux, Windows, macOS and Android, a new openSU does not break it,
  and it runs in the plugins' sandbox (`opensu::lua`), so a theme from someone else can draw and nothing
  more: no files, no network, no programs. A DLL would be built per system and could do anything openSU
  can; Google Play also refuses downloaded native code.
- The script places and draws through a small set of calls (shapes, gradients, pictures, text, the chosen
  game's colours); openSU keeps focus, input, scrolling and the library. It has a time limit per frame,
  and one that fails or runs over falls back to the theme's plain look with a message.
- Its drawing is kept and replayed until something it reads changes, so a still screen costs no script.
- A catalogue in Settings lists, downloads and updates themes from a repository of their own, checksums
  checked.

## Steps

1. Backlit, Marquee, Cartridge and Field (558) as folders like any other, noting what `theme.json`
   cannot say: those gaps decide the script's calls.
   Done 2026-12-26. Data was enough for square covers, a Showcase without art, names under covers and
   Cartridge's labelled cards (that theme was dropped the same day); the slanted edge and the contours were not.
2. The script's calls, on Marquee's slanted edge and Field's contours first.
   Done 2026-12-26: `theme.lua` (`docs/design/interface-themes.md`), two layers and three calls. It records
   shapes when the window or layout changes rather than drawing each frame. Pictures, text and layers for
   the menus' cards come when a theme needs them.
3. The catalogue, with how to make a theme.
   Done 2026-12-26: Settings › Appearance › Get more themes (`docs/design/interface-themes.md`, Get more themes) and the
   `opensu-themes` repository with four themes (Broadsheet, Papercut, Phosphor, Skyline), its tool and the guide.
   Shown in a hidden openSU against a stand-in repository. Public and signed since 2026-12-29
   (`SomeoneIsWorking/opensu-themes`, revision 1); a download from it in openSU has not been seen yet.

4. Asked 2026-12-29: the themes' repository shows screenshots, and each theme has a page of its own there (Markdown) that
   the main README links to. Done: `docs/themes/<id>.md` there, on the player's own library as asked, made by
   `tools.screenshots.theme_pages` and linked with a picture from the README. Broadsheet's old book face went the same day
   (it was not liked): Libre Franklin, version 1.0.1, signed as revision 2.

## What was chosen in step 3

- The index holds no addresses: an entry has its commit and its files' paths, and openSU puts the address together,
  so a signed index can only ever point into the themes' repository.
- One key signs both feeds. An index cannot pass for the emulators' sources or the other way round, as each file's
  content has a name of its own (`themes`, `sources`).
- The signature check and the kept newest file are `net::SignedFeed`, moved out of `library/emulator_sources`.
- Signing is openSU's `tools.signed_feed`, so the themes' repository has no code near a key.
- `opensu --check-theme FOLDER` is the one check: the shipped themes' tests, the themes' repository and someone making a
  theme all run it. It also measures the top bar's words on Home's ground, which no test did.
- `theme.json` gained `licence` and `version`. An update is told by checksums, not by the version, and the
  repository's tool refuses changed files under an unraised version.
- A preview is fetched from the same commit but is not in the checksums: it is only shown, decoded like any
  picture from the web.
- A theme of the catalogue the player edited counts as the player's own: nothing replaces it.

