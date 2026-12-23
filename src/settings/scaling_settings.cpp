#include "scaling_settings.hpp"

#include <algorithm>
#include <charconv>
#include <utility>

#include "lucent/log.h"

namespace opensu::settings {
namespace {

/// A kept resolution and the share of the screen, or the height, it stands for.
struct Share {
    std::string_view key;
    std::uint32_t numerator;
    std::uint32_t denominator;
    std::uint32_t lines{0};
};

constexpr std::array<Share, 6> shares{{
    {scaling4k, 1, 1, scaling4kLines},
    {scalingFullSize, 1, 1},
    {"83", 5, 6},
    {"75", 3, 4},
    {"67", 2, 3},
    {"50", 1, 2},
}};

int evenOf(std::uint64_t scaled, std::uint32_t denominator) {
    // Nearest even number of pixels.
    return static_cast<int>(((scaled + denominator) / (2ULL * denominator)) * 2ULL);
}

std::string sizeText(ScreenSize size) {
    return std::to_string(size.width) + " x " + std::to_string(size.height);
}

std::string shareLabel(const Share& share, std::optional<ScreenSize> screen) {
    const ScalingSettings scaled{
        .numerator = share.numerator, .denominator = share.denominator, .lines = share.lines};
    if (share.key == scalingFullSize) {
        return screen ? "Full: " + sizeText(*screen) : std::string{"Full"};
    }
    if (share.key == scaling4k) {
        return screen ? "4K: " + sizeText(scaled.renderSize(*screen)) : std::string{"4K"};
    }
    if (!screen) {
        return std::string{share.key} + "% of the screen";
    }
    return sizeText(scaled.renderSize(*screen));
}

std::uint32_t sharpnessOf(const std::string& kept, std::string_view where) {
    std::uint32_t percent = scalingSharpnessDefault;
    const auto [end, error] = std::from_chars(kept.data(), kept.data() + kept.size(), percent);
    if (error != std::errc{} || end != kept.data() + kept.size() ||
        percent > static_cast<std::uint32_t>(scalingSharpnessRange.high) ||
        percent % static_cast<std::uint32_t>(scalingSharpnessRange.step) != 0) {
        lucent::warn("settings", "{}: {} is not a sharpness; using {}", where, kept,
                     scalingSharpnessDefault);
        return scalingSharpnessDefault;
    }
    return percent;
}

Setting sharpnessSetting(std::string help, std::string_view section) {
    Setting sharpness;
    sharpness.key = std::string{scalingSharpnessKey};
    sharpness.label = "Sharpness";
    sharpness.help = std::move(help);
    sharpness.section = std::string{section};
    sharpness.type = SettingType::Slider;
    sharpness.range = scalingSharpnessRange;
    sharpness.unit = "%";
    sharpness.fallback = std::to_string(scalingSharpnessDefault);
    return sharpness;
}

bool sharpens(const SettingLookup& applies) {
    const std::string filter = applies(scalingFilterKey.key);
    return filter == scalingFilterChoices[1].key || filter == scalingFilterChoices[2].key;
}

} // namespace

ScreenSize ScalingSettings::renderSize(ScreenSize screen) const noexcept {
    if (!resized() || screen.height <= 0) {
        return screen;
    }
    if (lines != 0) {
        return ScreenSize{
            evenOf(static_cast<std::uint64_t>(screen.width) * lines,
                   static_cast<std::uint32_t>(screen.height)),
            static_cast<int>(lines),
        };
    }
    return ScreenSize{
        evenOf(static_cast<std::uint64_t>(screen.width) * numerator, denominator),
        evenOf(static_cast<std::uint64_t>(screen.height) * numerator, denominator),
    };
}

void declareScaling(Schema& schema, std::optional<ScreenSize> screen, Upscaler upscaler) {
    if (upscaler == Upscaler::Guest) {
        Setting filter =
            choiceSetting(guestFilterKey,
                          "How the host's picture is enlarged to fill this screen; the "
                          "host sends it at the game's resolution. AMD FSR also "
                          "sharpens it, by the Sharpness below. A game the libretro "
                          "runner plays keeps its own filter",
                          std::string{scalingSection});
        std::erase_if(filter.choices, [](const SettingChoice& choice) {
            return choice.key == scalingFilterChoices[2].key;
        });
        schema.add(std::move(filter));
        Setting sharpness =
            sharpnessSetting("How much AMD FSR sharpens the enlarged picture", scalingSection);
        sharpness.shownWhen = [](const SettingLookup& applies) {
            return applies(scalingFilterKey.key) == scalingFilterChoices[1].key;
        };
        schema.add(std::move(sharpness));
        return;
    }
    Setting resolution;
    resolution.key = std::string{scalingResolutionKey};
    resolution.label = "Resolution";
    resolution.help = "Lower runs faster: the game draws fewer pixels and is upscaled to the "
                      "screen; 4K draws more and is shrunk to it, sharper and slower";
    resolution.section = std::string{scalingSection};
    for (const Share& share : shares) {
        // No larger than the screen there.
        if (share.lines != 0 && screen && screen->height >= static_cast<int>(share.lines)) {
            continue;
        }
        resolution.choices.push_back(
            SettingChoice{std::string{share.key}, shareLabel(share, screen)});
    }
    resolution.fallback = std::string{scalingFullSize};
    resolution.takes = Takes::NextLaunch;
    schema.add(std::move(resolution));

    Setting window = choiceSetting(scalingWindowKey,
                                   "A game's window that can be resized is given the screen's "
                                   "size, so it is drawn sharp; its own size is enlarged instead",
                                   std::string{scalingSection});
    window.takes = Takes::NextLaunch;
    schema.add(std::move(window));

    schema.add(choiceSetting(scalingFilterKey,
                             "How a Resolution below Full is enlarged to fill the screen; AMD FSR "
                             "and NVIDIA Image Scaling also sharpen it, by the Sharpness below",
                             std::string{scalingSection}));

    Setting sharpness = sharpnessSetting(
        "How much FSR or NIS sharpens the upscaled picture; nothing is upscaled at Full",
        scalingSection);
    sharpness.shownWhen = sharpens;
    schema.add(std::move(sharpness));
}

ScalingSettings resolveScaling(const SettingLayers& layers, const LayerKeys& keys,
                               Upscaler upscaler) {
    return resolveScaling(
        [&layers, &keys, upscaler](std::string_view key) {
            std::string fallback = std::to_string(scalingSharpnessDefault);
            if (key == scalingResolutionKey) {
                fallback = std::string{scalingFullSize};
            } else if (key == scalingFilterKey.key) {
                fallback = std::string{upscaler == Upscaler::Guest ? guestFilterKey.defaultKey()
                                                                   : scalingFilterKey.defaultKey()};
            } else if (key == scalingWindowKey.key) {
                fallback = std::string{scalingWindowKey.defaultKey()};
            }
            return layers.resolve(keys, key, fallback).value;
        },
        keys.game, upscaler);
}

ScalingSettings resolveScaling(const SettingLookup& applies, std::string_view where,
                               Upscaler upscaler) {
    ScalingSettings settings;
    // A guest shows the host's picture as it came; only the host's game sees a share.
    if (upscaler == Upscaler::Gamescope) {
        const std::string resolution = applies(scalingResolutionKey);
        const auto share = std::ranges::find(shares, resolution, &Share::key);
        if (share != shares.end()) {
            settings.numerator = share->numerator;
            settings.denominator = share->denominator;
            settings.lines = share->lines;
        } else {
            lucent::warn("settings", "{}: {} is not a resolution; using the full size", where,
                         resolution);
        }
        settings.fillsScreen =
            choiceIndexOrDefault(scalingWindowKey, applies(scalingWindowKey.key), where) == 0;
    }
    const ChoiceKey& filterKey = upscaler == Upscaler::Guest ? guestFilterKey : scalingFilterKey;
    settings.filter = static_cast<ScalingFilter>(
        choiceIndexOrDefault(filterKey, applies(scalingFilterKey.key), where));
    if (upscaler == Upscaler::Guest && settings.filter == ScalingFilter::Nis) {
        settings.filter = ScalingFilter::Fsr;
    }
    settings.sharpnessPercent = sharpnessOf(applies(scalingSharpnessKey), where);
    return settings;
}

std::string scalingSummary(const ScalingSettings& settings, std::optional<ScreenSize> screen,
                           Upscaler upscaler) {
    std::string text;
    if (upscaler == Upscaler::Guest) {
        text = scalingFilterChoices[static_cast<std::size_t>(settings.filter)].label;
        if (settings.filter == ScalingFilter::Fsr) {
            text += " · sharpness " + std::to_string(settings.sharpnessPercent) + "%";
        }
        return text;
    }
    if (!settings.resized()) {
        text = "Full size";
    } else if (screen) {
        text = sizeText(settings.renderSize(*screen));
    } else if (settings.lines != 0) {
        text = "4K";
    } else {
        text = std::to_string((100 * settings.numerator + settings.denominator / 2) /
                              settings.denominator) +
               "% of the screen";
    }
    text += " · ";
    text += scalingFilterChoices[static_cast<std::size_t>(settings.filter)].label;
    if (settings.filter == ScalingFilter::Fsr || settings.filter == ScalingFilter::Nis) {
        text += " · sharpness " + std::to_string(settings.sharpnessPercent) + "%";
    }
    return text;
}

} // namespace opensu::settings
