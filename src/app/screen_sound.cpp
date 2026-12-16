#include "screen_sound.hpp"

#include <algorithm>
#include <utility>

#include "lucent/log.h"

namespace opensu::app {

ScreenSound::ScreenSound(audio::Runner run, Preferences& preferences, ScreenReader shown)
    : run_{std::move(run)}, preferences_{preferences}, shown_{std::move(shown)} {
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
    const std::optional<display::DrmScreen> screen = shown_();
    if (!screen) {
        return std::nullopt;
    }
    Reading reading{.connector = screen->connector,
                    .monitorName = screen->monitorName,
                    .identity = screen->identity,
                    .sink = {},
                    .sinks = {}};
    const auto cards = run_("pactl", {"-f", "json", "list", "cards"});
    const auto sinks = run_("pactl", {"-f", "json", "list", "sinks"});
    if (cards && sinks && cards->status == 0 && sinks->status == 0) {
        reading.sink = audio::screenSinkOf(
            audio::ScreenIdentity{.monitorName = screen->monitorName, .gpu = screen->gpu},
            cards->output, sinks->output);
        reading.sinks = audio::sinksOf(sinks->output);
    }
    return reading;
}

void ScreenSound::adopt(std::optional<Reading> reading) {
    const std::optional<audio::NamedSink> before = target();
    const bool sameScreen = reading_ && reading && reading_->connector == reading->connector &&
                            reading_->identity == reading->identity;
    reading_ = std::move(reading);
    if (!sameScreen || target() != before) {
        logTarget();
    }
}

void ScreenSound::logTarget() const {
    if (!reading_) {
        lucent::info("audio", "no screen is shown on; sound plays on the system default");
        return;
    }
    if (const std::string sink = chosen(); !sink.empty()) {
        if (const std::optional<audio::NamedSink> playing = target();
            playing && playing->sink == sink) {
            lucent::info("audio", "the screen {} ({}) plays on its chosen {}", reading_->connector,
                         reading_->monitorName, sink);
            return;
        }
        lucent::info("audio", "the screen {} ({}) has its chosen {} missing; following the screen",
                     reading_->connector, reading_->monitorName, sink);
    }
    if (!reading_->sink) {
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

std::string ScreenSound::chosen() const {
    if (!reading_ || reading_->identity.empty()) {
        return {};
    }
    const auto& sinks = preferences_.values().screenSinks;
    const auto found = sinks.find(reading_->identity);
    return found == sinks.end() ? std::string{} : found->second;
}

std::string ScreenSound::choose(const std::string& sink) {
    if (!reading_) {
        return "No screen is shown on to choose its sound";
    }
    if (reading_->identity.empty()) {
        return "This screen does not say who made it, so its choice could not be kept";
    }
    auto& sinks = preferences_.values().screenSinks;
    if (sink.empty()) {
        sinks.erase(reading_->identity);
    } else {
        sinks[reading_->identity] = sink;
    }
    preferences_.save();
    logTarget();
    return {};
}

std::optional<audio::NamedSink> ScreenSound::target() const {
    if (!reading_) {
        return std::nullopt;
    }
    if (const std::string sink = chosen(); !sink.empty()) {
        const auto found = std::ranges::find(reading_->sinks, sink, &audio::NamedSink::sink);
        if (found != reading_->sinks.end()) {
            return *found;
        }
    }
    if (reading_->sink && reading_->sink->playing()) {
        return audio::NamedSink{.sink = reading_->sink->sink,
                                .description = reading_->sink->description};
    }
    return std::nullopt;
}

std::string ScreenSound::summary() const {
    if (!reading_) {
        return {};
    }
    const std::string screen = reading_->monitorName.empty()
                                   ? reading_->connector
                                   : reading_->monitorName + " (" + reading_->connector + ")";
    const std::optional<audio::NamedSink> playing = target();
    if (!chosen().empty() && playing && playing->sink == chosen()) {
        return screen + " plays on " + playing->description;
    }
    if (!reading_->sink) {
        return screen + " has no sound output, so sound plays on the system default";
    }
    if (!reading_->sink->playing()) {
        return screen + " has no sound right now, so sound plays on the system default";
    }
    return screen + " plays on its own sound, " + reading_->sink->description;
}

std::string ScreenSound::deviceName() const {
    const std::optional<audio::NamedSink> playing = target();
    return playing ? playing->description : std::string{};
}

std::vector<std::string> ScreenSound::environment() const {
    const std::optional<audio::NamedSink> playing = target();
    if (!playing) {
        return {};
    }
    return {"PIPEWIRE_NODE=" + playing->sink, "PULSE_SINK=" + playing->sink};
}

} // namespace opensu::app
