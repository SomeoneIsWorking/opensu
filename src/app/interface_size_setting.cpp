#include "interface_size_setting.hpp"

#include <utility>

#include "host/screens.hpp"

namespace opensu::app {

SizedScreen sizedScreenOf(std::string identity, const std::string& connector,
                          const std::string& monitorName) {
    std::string name = host::builtInConnector(connector) ? "the built-in screen"
                       : monitorName.empty()             ? connector
                                                         : monitorName;
    return {.identity = std::move(identity), .name = std::move(name)};
}

int interfaceSize(const settings::Settings& values, const SizedScreen& screen) {
    const auto own = values.screenUiScales.find(screen.identity);
    return own == values.screenUiScales.end() ? values.uiScale : own->second;
}

ui::SettingsRow interfaceSizeRow(std::string id, const settings::Settings& values,
                                 const SizedScreen& screen) {
    return ui::makeSlider(std::move(id), "Interface size",
                          screen.name.empty() ? std::string{} : "On " + screen.name,
                          ui::SliderRange{.level = interfaceSize(values, screen),
                                          .low = settings::minUiScale,
                                          .high = settings::maxUiScale,
                                          .step = settings::uiScaleStep,
                                          .unit = "%"});
}

void setInterfaceSize(Preferences& preferences, const SizedScreen& screen, int percent) {
    const int offered = settings::offeredUiScale(percent);
    if (screen.identity.empty()) {
        preferences.values().uiScale = offered;
    } else {
        preferences.values().screenUiScales[screen.identity] = offered;
    }
    preferences.save();
}

} // namespace opensu::app
