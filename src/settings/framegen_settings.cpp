#include "framegen_settings.hpp"

#include <algorithm>
#include <charconv>
#include <string>

#include "lucent/log.h"

namespace opensu::settings {
namespace {

enum class Key : std::uint8_t {
    Preset,
    Generator,
    Mode,
    Ratio,
    Target,
    Max,
    Tolerance,
    Performance
};
enum class Preset : std::uint8_t { Off, UpTo2, UpTo3, UpTo4, Custom };

const ChoiceKey& keyOf(Key key) {
    return frameGenKeys[static_cast<std::size_t>(key)];
}

std::string_view spellingOf(Preset preset) {
    return frameGenPresetChoices[static_cast<std::size_t>(preset)].key;
}

std::string_view fixedMode() {
    return frameGenModeChoices[0].key;
}

std::string_view adaptiveMode() {
    return frameGenModeChoices[1].key;
}

/// A decimal choice spelling ("1.25", "60") in thousandths; the choices are all such numbers.
std::uint32_t thousandths(std::string_view spelling) {
    const std::size_t point = spelling.find('.');
    const std::string_view whole = spelling.substr(0, point);
    std::uint32_t value = 0;
    std::from_chars(whole.data(), whole.data() + whole.size(), value);
    value *= 1000;
    if (point != std::string_view::npos) {
        std::uint32_t scale = 100;
        for (const char digit : spelling.substr(point + 1, 3)) {
            value += static_cast<std::uint32_t>(digit - '0') * scale;
            scale /= 10;
        }
    }
    return value;
}

constexpr std::string_view presetTolerance = "5";

/// The most generated frames per real one of the adaptive preset spelt `preset`, as `Key::Max`
/// keeps it; empty for another.
std::string_view presetMax(std::string_view preset) {
    for (const Preset adaptive : {Preset::UpTo2, Preset::UpTo3, Preset::UpTo4}) {
        if (preset == spellingOf(adaptive)) {
            return frameGenMaxChoices[static_cast<std::size_t>(adaptive) - 1].key;
        }
    }
    return {};
}

/// The setting `key` declares, from its choice table.
Setting choiceSetting(Key key, std::string help, SettingType type = SettingType::Choice) {
    return settings::choiceSetting(keyOf(key), std::move(help), std::string{frameGenSection}, type);
}

/// Shown when the values that apply are Custom's, and in `mode` when one is named.
std::function<bool(const SettingLookup&)> customIn(std::string_view mode) {
    return [mode](const SettingLookup& applies) {
        return applies(keyOf(Key::Preset).key) == spellingOf(Preset::Custom) &&
               (mode.empty() || applies(keyOf(Key::Mode).key) == mode);
    };
}

/// Shown when Custom's values apply to Lossless Scaling's generator, whose own settings these are.
bool customLossless(const SettingLookup& applies) {
    return customIn({})(applies) &&
           applies(keyOf(Key::Generator).key) != frameGenGeneratorChoices[1].key;
}

std::string fps(std::uint32_t thousandthsOfFps) {
    return std::to_string(thousandthsOfFps / 1000) + " fps";
}

} // namespace

void declareFrameGen(Schema& schema) {
    schema.add(choiceSetting(
        Key::Preset,
        "Fills a game up to the screen's refresh rate, with no more than this many frames for "
        "each real one. More than 2x shows more flaws",
        SettingType::Preset));
    Setting generator =
        choiceSetting(Key::Generator, OPENSU_DISPLAY_NAME
                      "'s own frame generation, no Lossless Scaling needed. Works in the "
                      "libretro runner and for games streamed from another " OPENSU_DISPLAY_NAME);
    generator.shownWhen = [](const SettingLookup& applies) {
        const std::string preset = applies(keyOf(Key::Preset).key);
        return !preset.empty() && preset != spellingOf(Preset::Off);
    };
    schema.add(std::move(generator));
    Setting mode = choiceSetting(
        Key::Mode, "Fixed shows a set number of frames per real one; Adaptive only what it takes");
    mode.shownWhen = customIn({});
    schema.add(std::move(mode));
    Setting ratio = choiceSetting(Key::Ratio, "Frames shown for each real frame");
    ratio.shownWhen = customIn(fixedMode());
    schema.add(std::move(ratio));
    Setting target = choiceSetting(Key::Target, "The frame rate Adaptive fills up to");
    target.shownWhen = customIn(adaptiveMode());
    schema.add(std::move(target));
    Setting most = choiceSetting(Key::Max, "The most frames shown for each real frame");
    most.shownWhen = customIn(adaptiveMode());
    schema.add(std::move(most));
    Setting tolerance =
        choiceSetting(Key::Tolerance, "A game this close to the target gets no generated frames");
    tolerance.shownWhen = customIn(adaptiveMode());
    schema.add(std::move(tolerance));
    Setting performance = choiceSetting(
        Key::Performance, "A lighter generator: faster on a weak GPU, a little softer",
        SettingType::Toggle);
    performance.shownWhen = customLossless;
    schema.add(std::move(performance));
    Setting flow;
    flow.key = std::string{frameGenFlowScaleKey};
    flow.label = "Flow scale";
    flow.help = "The size motion is estimated at; lower is faster at high resolutions";
    flow.section = std::string{frameGenSection};
    flow.type = SettingType::Slider;
    flow.range = frameGenFlowScaleRange;
    flow.unit = "%";
    flow.fallback = std::to_string(frameGenFlowScaleDefault);
    flow.shownWhen = customLossless;
    schema.add(std::move(flow));
}

void declareRemoteStream(Schema& schema) {
    schema.add(settings::choiceSetting(remotePriorityKey,
                                       "When the link cannot carry it all: quality drops frames "
                                       "to keep the picture sharp, fluidity keeps every frame",
                                       std::string{streamingSection}, SettingType::Choice));
    schema.add(settings::choiceSetting(remoteStreamRateKey,
                                       "Fewer frames a second lighten the link and the host's "
                                       "encoding; frame generation fills them in here",
                                       std::string{streamingSection}, SettingType::Choice));
    schema.add(settings::choiceSetting(remoteSlowedKey,
                                       "When the stream drops frames, generate them here; not "
                                       "with Prefer fluidity, which drops none",
                                       std::string{streamingSection}, SettingType::Choice));
}

std::string_view resolveRemotePriority(const SettingLayers& layers, const LayerKeys& keys) {
    const std::string kept =
        layers.resolve(keys, remotePriorityKey.key, std::string{remotePriorityKey.defaultKey()})
            .value;
    return remotePriorityChoices[choiceIndexOrDefault(remotePriorityKey, kept, keys.game)].key;
}

bool resolveRemoteFillsSlowed(const SettingLayers& layers, const LayerKeys& keys) {
    if (resolveRemotePriority(layers, keys) == "fluidity") {
        return false;
    }
    const std::string kept =
        layers.resolve(keys, remoteSlowedKey.key, std::string{remoteSlowedKey.defaultKey()}).value;
    return remoteSlowedChoices[choiceIndexOrDefault(remoteSlowedKey, kept, keys.game)].key ==
           "generate";
}

std::uint8_t resolveRemoteStreamRate(const SettingLayers& layers, const LayerKeys& keys) {
    const std::string kept =
        layers.resolve(keys, remoteStreamRateKey.key, std::string{remoteStreamRateKey.defaultKey()})
            .value;
    const std::size_t index = choiceIndexOrDefault(remoteStreamRateKey, kept, keys.game);
    return static_cast<std::uint8_t>(thousandths(remoteStreamRateChoices[index].key == "game"
                                                     ? std::string_view{"0"}
                                                     : remoteStreamRateChoices[index].key) /
                                     1000);
}

FrameGenSettings resolveFrameGen(const SettingLayers& layers, const LayerKeys& keys) {
    return resolveFrameGen(
        [&layers, &keys](std::string_view key) {
            const auto declared = std::ranges::find(frameGenKeys, key, &ChoiceKey::key);
            const std::string fallback = declared != frameGenKeys.end()
                                             ? std::string{declared->defaultKey()}
                                             : std::to_string(frameGenFlowScaleDefault);
            return layers.resolve(keys, key, fallback).value;
        },
        keys.game);
}

FrameGenSettings resolveFrameGen(const SettingLookup& applies, std::string_view where) {
    const auto spelling = [&](Key key) {
        const ChoiceKey& setting = keyOf(key);
        return setting.choices[choiceIndexOrDefault(setting, applies(setting.key), where)].key;
    };
    const std::string_view preset = spelling(Key::Preset);
    if (preset == spellingOf(Preset::Off)) {
        return FrameGenSettings{};
    }
    const FrameGenGenerator generator = spelling(Key::Generator) == frameGenGeneratorChoices[1].key
                                            ? FrameGenGenerator::OpenSU
                                            : FrameGenGenerator::Lossless;
    if (const std::string_view most = presetMax(preset); !most.empty()) {
        return FrameGenSettings{
            .mode = FrameGenMode::Adaptive,
            .generator = generator,
            .targetThousandths = 0,
            .maxGenerated = thousandths(most) / 1000,
            .toleranceThousandths = thousandths(presetTolerance),
            .lightOnSharedGpu = true,
        };
    }
    const std::string_view target = spelling(Key::Target);
    std::uint32_t flow = frameGenFlowScaleDefault;
    const std::string kept = applies(frameGenFlowScaleKey);
    const auto [end, error] = std::from_chars(kept.data(), kept.data() + kept.size(), flow);
    if (error != std::errc{} || end != kept.data() + kept.size() ||
        flow < static_cast<std::uint32_t>(frameGenFlowScaleRange.low) ||
        flow > static_cast<std::uint32_t>(frameGenFlowScaleRange.high)) {
        lucent::warn("settings", "{}: {} is not a flow scale; using {}", where, kept,
                     frameGenFlowScaleDefault);
        flow = frameGenFlowScaleDefault;
    }
    return FrameGenSettings{
        .mode = spelling(Key::Mode) == fixedMode() ? FrameGenMode::Fixed : FrameGenMode::Adaptive,
        .generator = generator,
        .ratioThousandths = thousandths(spelling(Key::Ratio)),
        .targetThousandths = target == keyOf(Key::Target).defaultKey() ? 0 : thousandths(target),
        .maxGenerated = thousandths(spelling(Key::Max)) / 1000,
        .toleranceThousandths = thousandths(spelling(Key::Tolerance)),
        .performance = spelling(Key::Performance) == frameGenPerformanceChoices[1].key,
        .flowScalePercent = flow,
    };
}

std::string frameGenSummary(const FrameGenSettings& settings) {
    std::string text;
    switch (settings.mode) {
    case FrameGenMode::Off:
        return "Off";
    case FrameGenMode::Fixed: {
        const std::uint32_t whole = settings.ratioThousandths / 1000;
        const std::uint32_t part = settings.ratioThousandths % 1000;
        text = "Fixed ratio · " + std::to_string(whole);
        if (part != 0) {
            std::string decimals = std::to_string(part + 1000).substr(1);
            while (decimals.ends_with('0')) {
                decimals.pop_back();
            }
            text += "." + decimals;
        }
        text += 'x';
        break;
    }
    case FrameGenMode::Adaptive:
        text = "Adaptive · ";
        text += settings.targetThousandths == 0 ? std::string{"display refresh"}
                                                : "target " + fps(settings.targetThousandths);
        text += " · up to " + std::to_string(settings.maxGenerated + 1) + "x";
        if (settings.toleranceThousandths != 0) {
            text += " · tolerance " + fps(settings.toleranceThousandths);
        }
        break;
    }
    if (settings.generator == FrameGenGenerator::OpenSU) {
        return text + " · " OPENSU_DISPLAY_NAME;
    }
    if (settings.performance) {
        text += " · performance";
    }
    if (settings.flowScalePercent != static_cast<std::uint32_t>(frameGenFlowScaleDefault)) {
        text += " · flow " + std::to_string(settings.flowScalePercent) + "%";
    }
    return text;
}

std::vector<std::pair<std::string_view, std::string_view>>
frameGenPresetValues(std::string_view preset) {
    const std::string_view most = presetMax(preset);
    if (most.empty()) {
        return {};
    }
    return {{keyOf(Key::Mode).key, adaptiveMode()},
            {keyOf(Key::Target).key, keyOf(Key::Target).defaultKey()},
            {keyOf(Key::Max).key, most},
            {keyOf(Key::Tolerance).key, presetTolerance}};
}

bool moveFrameGenToPresets(SettingLayers& layers) {
    const std::string_view mode = keyOf(Key::Mode).key;
    const std::string_view preset = keyOf(Key::Preset).key;
    std::vector<std::pair<Layer, std::string>> older;
    std::vector<std::pair<Layer, Preset>> renamed;
    for (const auto& [layer, values] : layers.layers()) {
        if (const auto named = values.find(preset); named != values.end()) {
            if (named->second == "smooth-60") {
                renamed.emplace_back(layer, Preset::UpTo2);
            } else if (named->second == "display") {
                renamed.emplace_back(layer, Preset::UpTo4);
            }
        }
        const auto kept = values.find(mode);
        if (kept != values.end() && !values.contains(preset)) {
            older.emplace_back(layer, kept->second);
        }
    }
    for (const auto& [layer, value] : older) {
        if (value == "off") {
            layers.clear(layer, mode);
            layers.set(layer, preset, std::string{spellingOf(Preset::Off)});
        } else {
            layers.set(layer, preset, std::string{spellingOf(Preset::Custom)});
        }
    }
    for (const auto& [layer, now] : renamed) {
        layers.set(layer, preset, std::string{spellingOf(now)});
    }
    return !older.empty() || !renamed.empty();
}

} // namespace opensu::settings
