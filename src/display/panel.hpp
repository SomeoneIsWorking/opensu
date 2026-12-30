// panel — the glass of the screen a DRM connector drives, from its EDID.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <span>
#include <string>

#include "recommended_scale.hpp"

namespace opensu::display {

/// The glass an EDID base block states, as KWin reads it: the first detailed timing's size in mm
/// when its shape is its mode's within 0.1, else the screen size in cm; the cm also when they are
/// larger, since a TV may state a monitor's glass in its timing. Unknown for a short or sizeless
/// block.
[[nodiscard]] Panel panelOf(std::span<const std::uint8_t> edid, bool builtIn) noexcept;

/// The name an EDID base block gives the screen (its display product name descriptor, the name
/// HDMI and DP audio carry in their ELD); empty when it gives none.
[[nodiscard]] std::string monitorNameOf(std::span<const std::uint8_t> edid);

/// Who made the screen, which model and which one, from an EDID base block (`VES:3700:16843009`:
/// the maker's three letters, the product code in hex and the serial number), so a choice kept for
/// a screen finds it again; empty for a short block or one with no maker.
[[nodiscard]] std::string screenIdentityOf(std::span<const std::uint8_t> edid);

/// The TV's HDMI input this cable is in, from 1, by the physical address the HDMI block of a whole
/// EDID carries; 0 when it has none, or the way there leads through a receiver.
[[nodiscard]] int hdmiPortOf(std::span<const std::uint8_t> edid);

/// A screen as DRM drives it.
struct DrmScreen {
    /// The connector (`DP-2`).
    std::string connector;
    /// `monitorNameOf` its EDID; empty without one.
    std::string monitorName;
    /// `screenIdentityOf` its EDID; empty without one.
    std::string identity;
    /// The PCI address of the GPU driving it (`0000:09:00.0`).
    std::string gpu;
    /// `panelOf` its EDID.
    Panel panel{};
    /// `hdmiPortOf` its EDID.
    int hdmiPort{0};

    bool operator==(const DrmScreen&) const = default;
};

/// The screen openSU shows on: of the connected DRM connectors the enabled one, and with none or
/// several enabled an external one before a built-in one (a docked handheld shows on its TV). None
/// without one, and off Linux.
[[nodiscard]] std::optional<DrmScreen> shownScreen();

/// The same of the connectors under `drm` (`/sys/class/drm`).
[[nodiscard]] std::optional<DrmScreen> shownScreenOf(const std::filesystem::path& drm);

} // namespace opensu::display
