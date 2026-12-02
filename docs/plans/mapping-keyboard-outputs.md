# Bind a controller button to a keyboard key, as Steam's controller settings do

Asked for 2026-12-02 (ROG Ally): "I'll also need a binding UI like Steam has so I can bind a back
button to keyboard ESC for example, I thought we had this".

## What exists

Button mappings (controls.md, Button mappings) send pad buttons and chords to the game's virtual
pad; nothing sends a keyboard key, and the Ally's back buttons are not among the buttons a mapping
can take.

On the Ally (InputPlumber, Bazzite, 2026-12-02) the back buttons arrive as F14 and F15 from the
ASUS keyboard device, which InputPlumber's capability map (`ally_type1.yaml`) turns into
`LeftPaddle1` and `RightPaddle1`; its Xbox Series pad carries paddles as `BTN_TRIGGER_HAPPY1` to
`4` (0x2c0 to 0x2c3) and Share as `KEY_RECORD`. `PadTranslator` drops those codes as unknown.

## To build

- A mapping's output may be a keyboard key (Esc, Enter, F1, a letter, ...) as well as a pad button.
- The handheld's back buttons (the Ally's M1 and M2) are buttons a mapping can bind.
- Bound from the same mapping editor, per game, per emulator and for every game.
