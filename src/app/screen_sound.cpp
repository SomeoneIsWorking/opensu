#include "screen_sound.hpp"

#include <utility>

#include "display/panel.hpp"
#include "lucent/log.h"

namespace opensu::app {

ScreenSound::ScreenSound(audio::Runner run) : run_{std::move(run)} {
}

ScreenSound::~ScreenSound() {
    if (pending_.valid()) {
        pending_.wait();
    }
}

bool ScreenSound::poll(std::chrono::steady_clock::time_point now) {
    if (pending_.valid()) {
        if (pending_.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return false;
        }
        std::optional<Reading> reading = pending_.get();
        const bool changed = !readOnce_ || reading != reading_;
        readOnce_ = true;
        if (changed) {
            adopt(std::move(reading));
        }
        return changed;
    }
    if (readOnce_ && now - lastRead_ < interval) {
        return false;
    }
    lastRead_ = now;
    pending_ = std::async(std::launch::async, [this] {
        return read();
    });
    return false;
}

std::optional<ScreenSound::Reading> ScreenSound::read() const {
    const std::optional<display::DrmScreen> screen = display::shownScreen();
    if (!screen) {
        return std::nullopt;
    }
    Reading reading{.connector = screen->connector, .monitorName = screen->monitorName, .sink = {}};
    const auto cards = run_("pactl", {"-f", "json", "list", "cards"});
    const auto sinks = run_("pactl", {"-f", "json", "list", "sinks"});
    if (cards && sinks && cards->status == 0 && sinks->status == 0) {
        reading.sink = audio::screenSinkOf(
            audio::ScreenIdentity{.monitorName = screen->monitorName, .gpu = screen->gpu},
            cards->output, sinks->output);
    }
    return reading;
}

void ScreenSound::adopt(std::optional<Reading> reading) {
    reading_ = std::move(reading);
    if (!reading_) {
        lucent::info("audio", "no screen is shown on; sound plays on the system default");
    } else if (!reading_->sink) {
        lucent::info("audio",
                     "the screen {} ({}) has no sound output; sound plays on the system default",
                     reading_->connector, reading_->monitorName);
    } else if (!reading_->sink->playing()) {
        lucent::info("audio",
                     "the screen {} ({}) has no sound now; sound plays on the system default",
                     reading_->connector, reading_->monitorName);
    } else {
        lucent::info("audio", "sound follows the screen {} ({}) to {}", reading_->connector,
                     reading_->monitorName, reading_->sink->sink);
    }
}

std::string ScreenSound::deviceName() const {
    if (!reading_ || !reading_->sink) {
        return {};
    }
    return reading_->sink->description;
}

std::vector<std::string> ScreenSound::environment() const {
    if (!reading_ || !reading_->sink || !reading_->sink->playing()) {
        return {};
    }
    return {"PIPEWIRE_NODE=" + reading_->sink->sink, "PULSE_SINK=" + reading_->sink->sink};
}

} // namespace opensu::app
