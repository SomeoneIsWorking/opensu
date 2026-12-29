#include "pad_shown_setting.hpp"

#include <string>

namespace opensu::settings {
namespace {

constexpr std::string_view playStation{"playstation"};

} // namespace

void declarePadShown(Schema& schema) {
    Setting shown;
    shown.key = std::string{padShownKey};
    shown.label = "Controller the game sees";
    shown.help = "PlayStation is for a game that has gyro for that controller only; it then shows "
                 "PlayStation buttons";
    shown.section = std::string{controlsSection};
    shown.choices = {{.key = std::string{playStation}, .label = "PlayStation"}};
    shown.fallbackLabel = "Xbox";
    shown.takes = Takes::NextLaunch;
    schema.add(std::move(shown));
}

bool showsPlayStationPad(const SettingLayers& layers, const LayerKeys& keys) {
    return layers.resolve(keys, padShownKey, {}).value == playStation;
}

} // namespace opensu::settings
