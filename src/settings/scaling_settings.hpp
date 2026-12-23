// scaling_settings — a game's render resolution and upscaling, as the setting layers keep it, the
// Steam Deck's per-game "Game resolution" and "Scaling filter". `scaling.resolution` is a size that
// keeps the screen's shape: 4K (2160 pixels tall, shrunk to the screen), or a share of the screen
// (its own, or 5/6, 3/4, 2/3, 1/2 of it), read as the size it comes to on the screen;
// `scaling.filter` how Gamescope fills the screen from it (Linear, FSR, NIS, Nearest, Integer);
// `scaling.window` whether a window that can be resized is given the screen's size;
// `scaling.sharpness` FSR's and NIS's sharpening. A remote game's picture is enlarged by this
// openSU as the host's guest, with the same two keys in the remote game's layers: the guest's
// filters (all but NIS) and FSR's sharpening. The keys, their schema declarations, a game's values
// resolved into what Gamescope's root atoms or the guest's drawing take, and the one-line summary
// the editor shows. Every Gamescope default leaves Gamescope as it starts: full size, linear; a
// guest enlarges with FSR unless told otherwise.
#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

#include "setting_choices.hpp"
#include "setting_layers.hpp"
#include "setting_schema.hpp"

namespace opensu::settings {

/// The screen Gamescope draws on, in pixels.
struct ScreenSize {
    int width{0};
    int height{0};

    bool operator==(const ScreenSize&) const = default;
};

/// Gamescope's upscale filters as the player picks them; Integer is Nearest in whole steps.
enum class ScalingFilter : std::uint8_t { Linear, Fsr, Nis, Nearest, Integer };

/// Who enlarges the picture: Gamescope here, or this openSU as the guest of a remote game, which
/// draws the host's picture and has no NIS.
enum class Upscaler : std::uint8_t { Gamescope, Guest };

/// One game's resolution and upscaling.
struct ScalingSettings {
    /// The share of the screen's size the game sees, as a fraction; 1/1 is the screen's own.
    std::uint32_t numerator{1};
    std::uint32_t denominator{1};
    /// How tall a screen the game sees instead of a share, as wide as the screen's shape makes
    /// it; 0 for a share.
    std::uint32_t lines{0};
    ScalingFilter filter{ScalingFilter::Linear};
    /// FSR's and NIS's sharpening, 0 to 100 in steps of 5.
    std::uint32_t sharpnessPercent{90};
    /// A resizable window is given the screen's size.
    bool fillsScreen{true};

    bool operator==(const ScalingSettings&) const = default;

    /// Whether the game sees another size than the screen's own.
    [[nodiscard]] bool resized() const noexcept {
        return lines != 0 || numerator != denominator;
    }
    /// The size the game sees on `screen`, each side rounded to an even number of pixels.
    [[nodiscard]] ScreenSize renderSize(ScreenSize screen) const noexcept;
    /// Gamescope's sharpness, 0 sharpest to 20 softest.
    [[nodiscard]] std::uint32_t gamescopeSharpness() const noexcept {
        return 20 - (sharpnessPercent / 5);
    }
    /// FSR's sharpening as Gamescope gives it: stops below the strongest, 0 to 2.
    [[nodiscard]] float sharpenStops() const noexcept {
        return static_cast<float>(gamescopeSharpness()) / 10.0F;
    }
};

inline constexpr std::array<ChoiceText, 5> scalingFilterChoices{{
    {"linear", "Linear"},
    {"fsr", "AMD FSR"},
    {"nis", "NVIDIA Image Scaling"},
    {"nearest", "Nearest"},
    {"integer", "Integer"},
}};
inline constexpr ChoiceKey scalingFilterKey{"scaling.filter", "Upscaling", scalingFilterChoices, 0};
/// The same key as a guest reads it: FSR when nothing is kept.
inline constexpr ChoiceKey guestFilterKey{"scaling.filter", "Upscaling", scalingFilterChoices, 1};
inline constexpr std::array<ChoiceText, 2> scalingWindowChoices{{
    {"fill", "Fills the screen"},
    {"own", "Its own size"},
}};
inline constexpr ChoiceKey scalingWindowKey{"scaling.window", "Window", scalingWindowChoices, 0};
inline constexpr std::string_view scalingResolutionKey = "scaling.resolution";
/// The kept spelling of the screen's own size.
inline constexpr std::string_view scalingFullSize = "full";
/// The kept spelling of 4K, and how tall a screen it is.
inline constexpr std::string_view scaling4k = "4k";
inline constexpr std::uint32_t scaling4kLines = 2160;
/// FSR and NIS sharpening: 0 to 100 percent in steps of 5, Gamescope's 20 steps.
inline constexpr std::string_view scalingSharpnessKey = "scaling.sharpness";
inline constexpr Setting::Range scalingSharpnessRange{0, 100, 5};
inline constexpr int scalingSharpnessDefault = 90;

/// Declares the scaling settings in `schema` as `upscaler` takes them: for Gamescope the
/// resolution (`screen` names each by the size it comes to, else by its share of the screen), the
/// window's size, its filter and sharpness; for a guest its filters and FSR's sharpness, the host's
/// game keeping its own resolution.
void declareScaling(Schema& schema, std::optional<ScreenSize> screen, Upscaler upscaler);

/// `keys`' scaling as `upscaler` takes it, each value from its winning layer; a kept value that is
/// no choice is reported and the default used, and NIS is FSR to a guest.
[[nodiscard]] ScalingSettings resolveScaling(const SettingLayers& layers, const LayerKeys& keys,
                                             Upscaler upscaler);
/// The same from the values `applies` reads (a scope's in the editor); `where` names them in a
/// report.
[[nodiscard]] ScalingSettings resolveScaling(const SettingLookup& applies, std::string_view where,
                                             Upscaler upscaler);

/// What `settings` does in one line: "Full size · Linear", "1280 x 720 · AMD FSR · sharpness 90%";
/// a guest's has no size: "AMD FSR · sharpness 90%".
[[nodiscard]] std::string scalingSummary(const ScalingSettings& settings,
                                         std::optional<ScreenSize> screen, Upscaler upscaler);

} // namespace opensu::settings
