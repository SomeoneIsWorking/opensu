#include "rumble_settings.hpp"

#include <string>

namespace opensu::settings {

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
    return resolvePercent(layers, keys, rumbleKey, rumbleDefault);
}

} // namespace opensu::settings
