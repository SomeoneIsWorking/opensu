// panel_inks — an interface theme's palette as the solid panels over the shell and a game use it:
// the volume display, the list of chords and the button mapping card.
#pragma once

#include "paint.hpp"
#include "theme/interface_theme.hpp"

namespace opensu::ui {

struct PanelInks {
    /// The panel, what stands out on it, and what is set into it; all opaque, so nothing behind
    /// shows through.
    Colour panel;
    Colour raised;
    Colour sunk;
    /// Behind what is chosen.
    Colour chosen;
    Colour ink;
    Colour inkSoft;
    /// The focus outline, glyphs and what the player set.
    Colour accent;
    /// A panel's rim and a slider's track.
    Colour rim;
    /// The two ends a slider's fill runs between.
    Colour fillStart;
    Colour fillEnd;
};

[[nodiscard]] PanelInks panelInksOf(const theme::Palette& palette) noexcept;

} // namespace opensu::ui
