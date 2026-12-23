#include "audio_devices.hpp"

#include <algorithm>

namespace opensu::app {

void AudioDevices::refresh() {
    sinks_.set(volume_.sinks());
    sources_.set(volume_.sources());
}

const audio::AudioDevice* AudioDevices::current() const {
    const auto found = std::ranges::find(sinks(), true, &audio::AudioDevice::isDefault);
    return found == sinks().end() ? nullptr : &*found;
}

std::string AudioDevices::choose(const std::string& id) {
    std::string refused = volume_.setDefaultSink(id);
    refresh();
    return refused;
}

std::string AudioDevices::chooseSource(const std::string& id) {
    std::string refused = volume_.setDefaultSource(id);
    refresh();
    return refused;
}

std::string AudioDevices::setSinkPercent(const std::string& id, int percent) {
    std::string refused = volume_.setSinkPercent(id, percent);
    refresh();
    return refused;
}

std::string AudioDevices::setSourcePercent(const std::string& id, int percent) {
    std::string refused = volume_.setSourcePercent(id, percent);
    refresh();
    return refused;
}

std::string AudioDevices::unavailable() const {
    return volume_.available() ? std::string{} : volume_.unavailable();
}

} // namespace opensu::app
