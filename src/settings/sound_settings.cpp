#include "sound_settings.hpp"

#include <utility>

namespace opensu::settings {

namespace {

constexpr int fullVolume = 100;
constexpr std::string_view plays{"plays"};
constexpr std::string_view silent{"silent"};
constexpr std::string_view paused{"paused"};

} // namespace

Setting soundOutputSetting(std::vector<SettingChoice> outputs) {
    Setting output;
    output.key = std::string{soundOutputKey};
    output.label = "Play through";
    output.help = "The speakers or headphones it plays on; while they are gone, the usual ones";
    output.section = std::string{soundSection};
    output.choices = std::move(outputs);
    output.fallbackLabel = "The usual output";
    output.takes = Takes::NextLaunch;
    return output;
}

std::string resolveSoundOutput(const SettingLayers& layers, const LayerKeys& keys) {
    return layers.resolve(keys, soundOutputKey, {}).value;
}

void declareGameSound(Schema& schema) {
    Setting volume;
    volume.key = std::string{volumeKey};
    volume.label = "Volume";
    volume.help = "How loud it plays beside everything else";
    volume.section = std::string{soundSection};
    volume.type = SettingType::Slider;
    volume.range = {.low = 0, .high = 100, .step = 5};
    volume.unit = "%";
    volume.fallback = std::to_string(fullVolume);
    schema.add(std::move(volume));
    Setting behind;
    behind.key = std::string{behindKey};
    behind.label = "When another game is in front";
    behind.help = "Automatic pauses a ROM game and silences any other";
    behind.section = std::string{soundSection};
    behind.choices = {{.key = std::string{plays}, .label = "Keeps playing"},
                      {.key = std::string{silent}, .label = "Silent"},
                      {.key = std::string{paused}, .label = "Paused"}};
    behind.fallbackLabel = "Automatic";
    schema.add(std::move(behind));
}

int resolveVolume(const SettingLayers& layers, const LayerKeys& keys) {
    return resolvePercent(layers, keys, volumeKey, fullVolume);
}

float levelOf(int percent) noexcept {
    const float share = static_cast<float>(percent) / 100.0f;
    return share * share * share;
}

Behind resolveBehind(const SettingLayers& layers, const LayerKeys& keys) {
    const std::string kept = layers.resolve(keys, behindKey, {}).value;
    if (kept == plays) {
        return Behind::Plays;
    }
    if (kept == silent) {
        return Behind::Silent;
    }
    return kept == paused || !keys.system.empty() ? Behind::Paused : Behind::Silent;
}

} // namespace opensu::settings
