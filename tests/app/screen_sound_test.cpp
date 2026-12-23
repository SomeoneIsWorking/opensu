// Where openSU's sound goes for the shown screen: its own sink, the system default while it has
// none, a sink chosen for it (kept by the screen's identity, and given up while it is missing), and
// following the screen again; through `ScreenSound` over a fake screen and `pactl` text.
#include <atomic>
#include <chrono>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "screen_sound.hpp"
#include "settings/settings.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

constexpr const char* tvSink = "alsa_output.pci-0000_09_00.1.hdmi-stereo";
constexpr const char* speakers = "alsa_output.pci-0000_09_00.6.analog-stereo";

std::string cardsWith(const std::string& availability) {
    return R"([{"name":"alsa_card.pci-0000_09_00.1",
                "properties":{"device.bus_path":"pci-0000:09:00.1"},
                "ports":{"hdmi-output-0":{"availability":")" +
           availability + R"(","properties":{"device.product.name":"58UHD_LCD_TV"}}}}])";
}

std::string sinks(bool withSpeakers, bool withTv) {
    std::vector<std::string> listed;
    if (withSpeakers) {
        listed.emplace_back(R"json({"name":"alsa_output.pci-0000_09_00.6.analog-stereo",
            "description":"Speakers","active_port":"analog-output-speaker",
            "properties":{"device.name":"alsa_card.pci-0000_09_00.6"}})json");
    }
    if (withTv) {
        listed.emplace_back(R"json({"name":"alsa_output.pci-0000_09_00.1.hdmi-stereo",
            "description":"TV","active_port":"hdmi-output-0",
            "properties":{"device.name":"alsa_card.pci-0000_09_00.1"}})json");
    }
    std::string list = "[";
    for (const std::string& sink : listed) {
        list += (list.size() > 1 ? "," : "") + sink;
    }
    return list + "]";
}

fs::path freshFile(const std::string& name) {
    const fs::path dir = fs::path{OPENSU_TEST_SCRATCH} / "screen-sound" / name;
    fs::remove_all(dir);
    return dir / "settings.json";
}

struct Rig {
    explicit Rig(const std::string& name)
        : file{freshFile(name)}, preferences{settings::Store{file}, [](const std::string&) {
                                             }} {
    }

    /// Reads again with the TV's port `availability` and these sinks; each read here changes what
    /// the screen plays on, so it waits for that change.
    void read(app::ScreenSound& sound, const std::string& availability, bool withSpeakers,
              bool withTv) {
        cards = cardsWith(availability);
        list = sinks(withSpeakers, withTv);
        clock += app::ScreenSound::interval;
        bool told = false;
        const observe::Subscription watching =
            sound.observed().subscribe([&told](const std::optional<app::ScreenSound::Reading>&) {
                told = true;
            });
        while (!told) {
            sound.poll(clock, true);
        }
    }

    [[nodiscard]] audio::Runner runner() {
        return [this](const std::string&,
                      const std::vector<std::string>& args) -> std::optional<audio::CommandOutput> {
            return audio::CommandOutput{0, args.back() == "cards" ? cards : list};
        };
    }

    fs::path file;
    app::Preferences preferences;
    std::string cards;
    std::string list;
    std::chrono::steady_clock::time_point clock{};
};

std::optional<display::DrmScreen> tv() {
    return display::DrmScreen{.connector = "DP-2",
                              .monitorName = "58UHD_LCD_TV",
                              .identity = "VES:3700:16843009",
                              .gpu = "0000:09:00.0"};
}

void followsTheScreen() {
    Rig rig{"follows"};
    app::ScreenSound sound{rig.runner(), rig.preferences, tv};
    rig.read(sound, "available", true, true);
    expect(sound.deviceName() == "TV" &&
               sound.environment() ==
                   std::vector<std::string>{std::string{"PIPEWIRE_NODE="} + tvSink,
                                            std::string{"PULSE_SINK="} + tvSink},
           "the TV's own sink plays, for openSU and the games it starts");
    expect(sound.environment(speakers) ==
                   std::vector<std::string>{std::string{"PIPEWIRE_NODE="} + speakers,
                                            std::string{"PULSE_SINK="} + speakers} &&
               sound.environment("gone") == sound.environment(),
           "a game's own output is its own, and the screen's while that output is gone");
    expect(sound.chosen().empty() && sound.reading() && sound.reading()->sinks.size() == 2,
           "it follows the screen, with both sinks to choose from");
    expect(sound.summary() == "58UHD_LCD_TV (DP-2) plays on its own sound, TV", "and says so");

    rig.read(sound, "not available", true, false);
    expect(sound.deviceName().empty() && sound.environment().empty(),
           "a TV without sound now leaves the system default");
    expect(sound.summary() ==
               "58UHD_LCD_TV (DP-2) has no sound right now, so sound plays on the system default",
           "which is said");
}

void aChosenSinkIsKeptForTheScreen() {
    Rig rig{"chosen"};
    {
        app::ScreenSound sound{rig.runner(), rig.preferences, tv};
        rig.read(sound, "available", true, true);
        expect(sound.choose(speakers).empty(), "the speakers are chosen for the TV");
        expect(sound.deviceName() == "Speakers" && sound.chosen() == speakers, "and play at once");
        expect(sound.summary() == "58UHD_LCD_TV (DP-2) plays on Speakers", "which is said");
    }
    expect(settings::Store{rig.file}.load().screenSinks ==
               std::map<std::string, std::string>{{"VES:3700:16843009", speakers}},
           "the choice is saved by the screen's identity");

    app::ScreenSound again{rig.runner(), rig.preferences, tv};
    rig.read(again, "available", true, true);
    expect(again.deviceName() == "Speakers", "a later run plays on the chosen sink");

    rig.read(again, "available", false, true);
    expect(again.deviceName() == "TV" && again.chosen() == speakers,
           "while the chosen sink is missing the screen's own plays, and the choice stays");

    expect(again.choose({}).empty() && again.chosen().empty(), "following the screen again");
    expect(settings::Store{rig.file}.load().screenSinks.empty(), "forgets the choice");
}

void noScreenNoChoice() {
    Rig rig{"none"};
    std::atomic<int> reads{0};
    app::ScreenSound sound{rig.runner(), rig.preferences, [&reads] {
                               ++reads;
                               return std::optional<display::DrmScreen>{};
                           }};
    // The second read starts once the first was taken.
    while (reads < 2) {
        rig.clock += app::ScreenSound::interval;
        sound.poll(rig.clock, true);
    }
    expect(!sound.reading() && sound.deviceName().empty() && sound.summary().empty(),
           "with no screen the system default plays");
    expect(!sound.choose(speakers).empty(), "and nothing can be chosen for it");

    Rig anonymous{"anonymous"};
    app::ScreenSound unnamed{
        anonymous.runner(), anonymous.preferences, [] {
            return std::optional<display::DrmScreen>{display::DrmScreen{
                .connector = "eDP-1", .monitorName = "", .identity = "", .gpu = "0000:09:00.0"}};
        }};
    anonymous.read(unnamed, "available", true, true);
    expect(!unnamed.choose(speakers).empty() && unnamed.chosen().empty(),
           "a screen without an identity cannot keep a choice");
}

void aSwappedOrLitScreenIsReadSooner() {
    Rig rig{"sooner"};
    std::atomic<int> reads{0};
    app::ScreenSound sound{rig.runner(), rig.preferences, [&reads] {
                               ++reads;
                               return std::optional<display::DrmScreen>{};
                           }};
    const auto readsNext = [&](std::chrono::seconds later) {
        rig.clock += later;
        for (const int before = reads; reads == before;) {
            sound.poll(rig.clock, true);
        }
    };
    const auto staysUnread = [&](std::chrono::seconds later, bool lit) {
        const int before = reads;
        rig.clock += later;
        for (int pass = 0; pass < 1000; ++pass) {
            sound.poll(rig.clock, lit);
        }
        return reads == before;
    };
    readsNext(app::ScreenSound::interval);
    expect(staysUnread(app::ScreenSound::settlingInterval, true), "a screen left alone waits");
    sound.screenSwapped(rig.clock);
    for (int second = 0; second < 5; ++second) {
        readsNext(app::ScreenSound::settlingInterval);
    }
    readsNext(app::ScreenSound::settling);
    expect(staysUnread(app::ScreenSound::settlingInterval, true), "a settled one waits again");
    expect(staysUnread(app::ScreenSound::settlingInterval, false), "a dark one waits too");
    readsNext(app::ScreenSound::settlingInterval);
    expect(reads >= 8, "a swapped and a lit screen are read each second");
}

} // namespace

int main() try {
    followsTheScreen();
    aChosenSinkIsKeptForTheScreen();
    noScreenNoChoice();
    aSwappedOrLitScreenIsReadSooner();
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
