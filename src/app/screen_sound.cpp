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

bool ScreenSound::poll(std::chrono::steady_clock::time_point now, bool lit) {
    if (!std::exchange(lit_, lit) && lit) {
        settlesUntil_ = now + settling;
    }
    if (pending_.valid()) {
        if (pending_.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return false;
        }
        std::optional<Reading> reading = pending_.get();
        if (!std::exchange(readOnce_, true) || reading != this->reading()) {
            return adopt(std::move(reading));
        }
        return false;
    }
    if (readOnce_ && now - lastRead_ < (now < settlesUntil_ ? settlingInterval : interval)) {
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

bool ScreenSound::adopt(std::optional<Reading> next) {
    const std::optional<audio::NamedSink> before = target();
    const bool sameScreen = reading() && next && reading()->connector == next->connector &&
                            reading()->identity == next->identity;
    reading_.set(std::move(next));
    if (!sameScreen || target() != before) {
        logTarget();
    }
    return !sameScreen;
}

void ScreenSound::logTarget() const {
    if (!reading()) {
        lucent::info("audio", "no screen is shown on; sound plays on the system default");
        return;
    }
    if (const std::string sink = chosen(); !sink.empty()) {
        if (const std::optional<audio::NamedSink> playing = target();
            playing && playing->sink == sink) {
            lucent::info("audio", "the screen {} ({}) plays on its chosen {}", reading()->connector,
                         reading()->monitorName, sink);
            return;
        }
        lucent::info("audio", "the screen {} ({}) has its chosen {} missing; following the screen",
                     reading()->connector, reading()->monitorName, sink);
    }
    if (!reading()->sink) {
        lucent::info("audio",
                     "the screen {} ({}) has no sound output; sound plays on the system default",
                     reading()->connector, reading()->monitorName);
    } else if (!reading()->sink->playing()) {
        lucent::info("audio",
                     "the screen {} ({}) has no sound now; sound plays on the system default",
                     reading()->connector, reading()->monitorName);
    } else {
        lucent::info("audio", "sound follows the screen {} ({}) to {}", reading()->connector,
                     reading()->monitorName, reading()->sink->sink);
    }
}

std::string ScreenSound::chosen() const {
    if (!reading() || reading()->identity.empty()) {
        return {};
    }
    const auto& sinks = preferences_.values().screenSinks;
    const auto found = sinks.find(reading()->identity);
    return found == sinks.end() ? std::string{} : found->second;
}

std::string ScreenSound::choose(const std::string& sink) {
    if (!reading()) {
        return "No screen is shown on to choose its sound";
    }
    if (reading()->identity.empty()) {
        return "This screen does not say who made it, so its choice could not be kept";
    }
    auto& sinks = preferences_.values().screenSinks;
    if (sink.empty()) {
        sinks.erase(reading()->identity);
    } else {
        sinks[reading()->identity] = sink;
    }
    preferences_.save();
    logTarget();
    return {};
}

std::optional<audio::NamedSink> ScreenSound::target() const {
    if (!reading()) {
        return std::nullopt;
    }
    if (const std::string sink = chosen(); !sink.empty()) {
        const auto found = std::ranges::find(reading()->sinks, sink, &audio::NamedSink::sink);
        if (found != reading()->sinks.end()) {
            return *found;
        }
    }
    if (reading()->sink && reading()->sink->playing()) {
        return audio::NamedSink{.sink = reading()->sink->sink,
                                .description = reading()->sink->description};
    }
    return std::nullopt;
}

std::string ScreenSound::summary() const {
    if (!reading()) {
        return {};
    }
    const std::string screen = reading()->monitorName.empty()
                                   ? reading()->connector
                                   : reading()->monitorName + " (" + reading()->connector + ")";
    const std::optional<audio::NamedSink> playing = target();
    if (!chosen().empty() && playing && playing->sink == chosen()) {
        return screen + " plays on " + playing->description;
    }
    if (!reading()->sink) {
        return screen + " has no sound output, so sound plays on the system default";
    }
    if (!reading()->sink->playing()) {
        return screen + " has no sound right now, so sound plays on the system default";
    }
    return screen + " plays on its own sound, " + reading()->sink->description;
}

std::string ScreenSound::deviceName() const {
    const std::optional<audio::NamedSink> playing = target();
    return playing ? playing->description : std::string{};
}

std::vector<std::string> ScreenSound::environment(const std::string& chosen) const {
    std::optional<audio::NamedSink> playing = target();
    if (reading() && !chosen.empty()) {
        const auto found = std::ranges::find(reading()->sinks, chosen, &audio::NamedSink::sink);
        if (found != reading()->sinks.end()) {
            playing = *found;
        } else {
            lucent::info("audio", "the game's own sound output {} is not there", chosen);
        }
    }
    if (!playing) {
        return {};
    }
    return {"PIPEWIRE_NODE=" + playing->sink, "PULSE_SINK=" + playing->sink};
}

} // namespace opensu::app
