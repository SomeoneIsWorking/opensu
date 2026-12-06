#include "rumble_settings.hpp"

#include <charconv>
#include <string>
#include <system_error>

namespace paintedwall::settings {

void declareRumble(Schema& schema) {
    Setting strength;
    strength.key = std::string{rumbleKey};
    strength.label = "Vibration strength";
    strength.help = "How strongly the controllers rumble; 0% turns it off";
    strength.section = std::string{controlsSection};
    strength.type = SettingType::Slider;
    strength.range = {.low = 0, .high = 100, .step = 10};
    strength.unit = "%";
    strength.fallback = std::to_string(rumbleDefault);
    schema.add(std::move(strength));
}

int resolveRumble(const SettingLayers& layers, const LayerKeys& keys) {
    const std::string kept = layers.resolve(keys, rumbleKey, std::to_string(rumbleDefault)).value;
    int percent = rumbleDefault;
    const auto [end, error] = std::from_chars(kept.data(), kept.data() + kept.size(), percent);
    const bool whole = error == std::errc{} && end == kept.data() + kept.size();
    return whole && percent >= 0 && percent <= 100 ? percent : rumbleDefault;
}

} // namespace paintedwall::settings
