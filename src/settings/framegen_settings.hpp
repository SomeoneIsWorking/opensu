// framegen_settings — frame generation for a game, as the setting layers keep it. `framegen.preset`
// decides first: Off, adaptive to the display's refresh with up to 2, 3 or 4 frames shown for each
// real one, or Custom, which reads the detail keys: a fixed ratio or adaptive to a target rate with
// a maximum of generated frames per real frame and a tolerance, and the Lossless generator's
// performance mode and flow scale. `framegen.generator` picks Lossless Scaling's shaders or
// openSU's own, which runs where openSU has the game's frames: the built-in runner and
// a game played from another openSU. The keys, their schema declarations, a game's values
// resolved into what the Gamescope fork's GAMESCOPE_FRAMEGEN_* root atoms take, and the one-line
// summary the editor shows. Every default is off. A game played from another openSU generates
// on this one with the same keys, and beside them asks its host for a stream rate
// (`remote.stream-rate`).
#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "setting_choices.hpp"
#include "setting_layers.hpp"
#include "setting_schema.hpp"

namespace opensu::settings {

enum class FrameGenMode : std::uint8_t { Off, Fixed, Adaptive };
enum class FrameGenGenerator : std::uint8_t { Lossless, OpenSU };

/// One game's frame generation, in the units of the fork's atoms.
struct FrameGenSettings {
    FrameGenMode mode{FrameGenMode::Off};
    FrameGenGenerator generator{FrameGenGenerator::Lossless};
    /// Shown frames per real frame in Fixed, in thousandths (2000 is 2x).
    std::uint32_t ratioThousandths{2000};
    /// Adaptive's target in thousandths of fps; 0 is the display's refresh.
    std::uint32_t targetThousandths{0};
    /// Adaptive's most generated frames per real frame.
    std::uint32_t maxGenerated{3};
    /// Adaptive: a base rate this close to the target generates nothing, in thousandths of fps.
    std::uint32_t toleranceThousandths{0};
    /// The Lossless generator's performance size mode, else balanced.
    bool performance{false};
    /// The resolution motion is estimated at, in percent of the frame.
    std::uint32_t flowScalePercent{100};
    /// A preset's: a guest whose GPU shares the processor's power takes the light detail below.
    bool lightOnSharedGpu{false};

    /// Lossless at its lightest that still follows motion: the performance size mode, motion at
    /// half the frame.
    [[nodiscard]] FrameGenSettings light() const {
        FrameGenSettings out = *this;
        out.performance = true;
        out.flowScalePercent = 50;
        return out;
    }

    bool operator==(const FrameGenSettings&) const = default;
};

inline constexpr std::array<ChoiceText, 5> frameGenPresetChoices{{
    {"off", "Off"},
    {"adaptive-2", "Adaptive, up to 2x"},
    {"adaptive-3", "Adaptive, up to 3x"},
    {"adaptive-4", "Adaptive, up to 4x"},
    {"custom", "Custom"},
}};
inline constexpr std::array<ChoiceText, 2> frameGenGeneratorChoices{{
    {"lossless", "Lossless Scaling"},
    {"opensu", OPENSU_DISPLAY_NAME},
}};
inline constexpr std::array<ChoiceText, 2> frameGenModeChoices{{
    {"fixed", "Fixed ratio"},
    {"adaptive", "Adaptive"},
}};
inline constexpr std::array<ChoiceText, 7> frameGenRatioChoices{{
    {"1.25", "1.25x"},
    {"1.5", "1.5x"},
    {"2", "2x"},
    {"2.5", "2.5x"},
    {"3", "3x"},
    {"4", "4x"},
    {"5", "5x"},
}};
inline constexpr std::array<ChoiceText, 14> frameGenTargetChoices{{
    {"display", "Display refresh"},
    {"30", "30 fps"},
    {"40", "40 fps"},
    {"45", "45 fps"},
    {"50", "50 fps"},
    {"60", "60 fps"},
    {"72", "72 fps"},
    {"75", "75 fps"},
    {"90", "90 fps"},
    {"100", "100 fps"},
    {"120", "120 fps"},
    {"144", "144 fps"},
    {"165", "165 fps"},
    {"240", "240 fps"},
}};
/// Kept as generated frames per real frame; read as the most frames shown per real one.
inline constexpr std::array<ChoiceText, 8> frameGenMaxChoices{{
    {"1", "2x"},
    {"2", "3x"},
    {"3", "4x"},
    {"4", "5x"},
    {"5", "6x"},
    {"6", "7x"},
    {"7", "8x"},
    {"8", "9x"},
}};
inline constexpr std::array<ChoiceText, 9> frameGenToleranceChoices{{
    {"0", "None"},
    {"1", "1 fps"},
    {"2", "2 fps"},
    {"3", "3 fps"},
    {"4", "4 fps"},
    {"5", "5 fps"},
    {"6", "6 fps"},
    {"8", "8 fps"},
    {"10", "10 fps"},
}};
inline constexpr std::array<ChoiceText, 2> frameGenPerformanceChoices{{
    {"off", "Off"},
    {"on", "On"},
}};

/// The frame generation keys kept as one of a list, in the order the editor shows them.
inline constexpr std::array<ChoiceKey, 8> frameGenKeys{{
    {"framegen.preset", "Frame generation", frameGenPresetChoices, 0},
    {"framegen.generator", "Generator", frameGenGeneratorChoices, 0},
    {"framegen.mode", "Pacing", frameGenModeChoices, 1},
    {"framegen.ratio", "Ratio", frameGenRatioChoices, 2},
    {"framegen.target", "Target", frameGenTargetChoices, 0},
    {"framegen.max", "Most frames per real one", frameGenMaxChoices, 2},
    {"framegen.tolerance", "Tolerance", frameGenToleranceChoices, 0},
    {"framegen.performance", "Performance mode", frameGenPerformanceChoices, 0},
}};
inline constexpr std::array<ChoiceText, 3> remoteStreamRateChoices{{
    {"game", "The game's own"},
    {"45", "45 fps"},
    {"30", "30 fps"},
}};
/// The frames a second a remote game's host sends: fewer halve the link and the host's encoding,
/// and frame generation here fills them in.
inline constexpr ChoiceKey remoteStreamRateKey{"remote.stream-rate", "Stream rate",
                                               remoteStreamRateChoices, 0};
/// What a remote game's stream gives up first when the link cannot carry it all
/// (`stream::StreamPriority`).
inline constexpr std::array<ChoiceText, 3> remotePriorityChoices{{
    {"balanced", "Balanced"},
    {"quality", "Prefer quality"},
    {"fluidity", "Prefer fluidity"},
}};
inline constexpr ChoiceKey remotePriorityKey{"remote.priority", "Stream priority",
                                             remotePriorityChoices, 0};
inline constexpr std::array<ChoiceText, 2> remoteSlowedChoices{{
    {"generate", "Generate frames"},
    {"as-is", "Show as it comes"},
}};
/// What a remote game's guest shows when its stream comes at fewer frames than it asked for, to
/// keep up or to keep the picture: openSU's generator fills them back up to the display's rate,
/// unless frame generation already runs. Prefer fluidity never sends fewer, so it has none.
inline constexpr ChoiceKey remoteSlowedKey{"remote.when-slowed", "Fill dropped frames",
                                           remoteSlowedChoices, 0};
/// Lossless Scaling's flow scale slider: 25 to 100 percent in steps of 5.
inline constexpr std::string_view frameGenFlowScaleKey = "framegen.flow-scale";
inline constexpr Setting::Range frameGenFlowScaleRange{25, 100, 5};
inline constexpr int frameGenFlowScaleDefault = 100;

/// Declares frame generation's settings in `schema`: the preset, then the detail rows Custom shows.
void declareFrameGen(Schema& schema);

/// Declares, under Streaming, how a game played from another openSU streams: what it gives up
/// first, its rate, and whether frames it drops are generated here.
void declareRemoteStream(Schema& schema);
/// The frames a second `keys`' remote game asks its host for, 0 for the game's own.
[[nodiscard]] std::uint8_t resolveRemoteStreamRate(const SettingLayers& layers,
                                                   const LayerKeys& keys);
/// Whether a remote game's guest generates frames when its stream comes at fewer: never under
/// Prefer fluidity.
[[nodiscard]] bool resolveRemoteFillsSlowed(const SettingLayers& layers, const LayerKeys& keys);
/// What `keys`' remote game's stream gives up first, as `remotePriorityChoices` keys it.
[[nodiscard]] std::string_view resolveRemotePriority(const SettingLayers& layers,
                                                     const LayerKeys& keys);

/// `keys`' frame generation, each value from its winning layer; a kept value that is no choice is
/// reported and the default used.
[[nodiscard]] FrameGenSettings resolveFrameGen(const SettingLayers& layers, const LayerKeys& keys);
/// The same from the values `applies` reads (a scope's in the editor); `where` names them in a
/// report.
[[nodiscard]] FrameGenSettings resolveFrameGen(const SettingLookup& applies,
                                               std::string_view where);

/// What `settings` does in one line: "Off", "Fixed ratio · 2x", "Adaptive · target 60 fps · up to
/// 3x · tolerance 5 fps", with " · openSU" for openSU's generator.
[[nodiscard]] std::string frameGenSummary(const FrameGenSettings& settings);

/// The detail keys and values an adaptive preset stands for, so choosing
/// Custom over one starts from what it did; empty for another spelling.
[[nodiscard]] std::vector<std::pair<std::string_view, std::string_view>>
frameGenPresetValues(std::string_view preset);

/// Moves layers an older openSU wrote onto today's presets: a mode without a preset becomes Off or
/// Custom with it, Smooth 60 up to 2x and Match display up to 4x. True when anything moved.
bool moveFrameGenToPresets(SettingLayers& layers);

} // namespace opensu::settings
