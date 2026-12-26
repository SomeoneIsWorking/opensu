# Console art and sounds

A console's card in Library and the glyph in its tiles' tabs come from a console art theme, chosen
in Settings › Library › Artwork › Console art theme:

- **Photos** (the default): photos of the hardware from Wikimedia Commons, each under the licence
  in its [credits](../../assets/consoles/photos/README.md) (the Wii U card is CC BY-SA 3.0), with
  the Drawings glyphs.
- **Drawings**: openSU's own drawings of the hardware, MIT.
- **iiSU**: iiSU's own art, once you add it (below).

A console a theme has no art for shows a plain tile with its colours, name and game count.

| Photos | Drawings | iiSU |
| --- | --- | --- |
| ![Library in the Photos theme](../screenshots/library-photos.webp) | ![Library in the Drawings theme](../screenshots/library-drawings.webp) | ![Library in the iiSU theme](../screenshots/library-iisu.webp) |

## Your own theme

Put a folder with a `theme.json` in `~/.local/share/opensu/themes/<name>/`
(`$XDG_DATA_HOME/opensu/themes/`), laid out as in
[assets/consoles/README.md](../../assets/consoles/README.md).

## iiSU's art and sounds

Download iiSU's APK from its [releases page](https://github.com/iisu-network/iiSU/releases) and put
it in `~/.local/share/opensu/themes/iiSU/`. It then appears in Settings › Library › Artwork › Console art
theme and in Settings › Audio › Interface sounds. (`iiSU_StarterPack.zip` from the same page gives
the art without the sounds.)

openSU does not ship or download iiSU's art or sounds.

## Interface sounds

openSU plays its own UI sounds on these events: focus moving, a panel opening and
closing, the context menu, a launch, entering and leaving a console, and switching sections (the
list is in [assets/sounds/README.md](../../assets/sounds/README.md)). They are synthesized by
`tools/sounds/` and MIT like the rest of openSU. Settings › Audio › Interface sounds volume sets how
loud they and the menu music play, down to 0, which is off; games and the system's volume keep theirs. Settings › Audio › Interface sounds chooses one of
openSU's three sets or iiSU's, once its APK is placed:

- **Marimba** (the default): warm wooden mallet notes in a small dry room.
- **Glass**: struck glass with a soft shimmer and a longer, airier tail.
- **Pluck**: a soft, rounder synth pluck.

All three play the same tunes, so switching changes the instrument, not what each cue means. With
iiSU's chosen, any effect its file lacks plays Marimba's.
