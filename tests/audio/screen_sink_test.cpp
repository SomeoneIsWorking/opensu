// Which sink plays on a screen, from `pactl -f json` text cut down from the docked Ally's: the TV
// in standby (port available, sink present), fully off (port not available, no sink), another GPU's
// card, and a screen no port names; and the sinks listed to choose from.
#include <cstdio>
#include <string>
#include <string_view>
#include <vector>

#include "screen_sink.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::audio::ScreenIdentity;
using opensu::audio::screenSinkOf;
using opensu::test::expect;

ScreenIdentity tv() {
    return {.monitorName = "58UHD_LCD_TV", .gpu = "0000:09:00.0"};
}

std::string cardsWith(const std::string& availability) {
    return R"([{"name":"alsa_card.pci-0000_09_00.1",
                "properties":{"device.bus_path":"pci-0000:09:00.1"},
                "ports":{"hdmi-output-0":{"availability":")" +
           availability + R"(","properties":{"device.product.name":"58UHD_LCD_TV"}}}},
               {"name":"alsa_card.pci-0000_09_00.6",
                "properties":{"device.bus_path":"pci-0000:09:00.6"},
                "ports":{"analog-output-speaker":{"availability":"availability unknown",
                         "properties":{}}}}])";
}

constexpr std::string_view sinksBoth = R"json([
    {"name":"alsa_output.pci-0000_09_00.6.analog-stereo",
     "description":"Ryzen HD Audio Controller Analog Stereo",
     "active_port":"analog-output-speaker","properties":{"device.name":"alsa_card.pci-0000_09_00.6"}},
    {"name":"alsa_output.pci-0000_09_00.1.hdmi-stereo",
     "description":"Radeon High Definition Audio Controller Digital Stereo (HDMI)",
     "active_port":"hdmi-output-0","properties":{"device.name":"alsa_card.pci-0000_09_00.1"}}])json";

constexpr std::string_view sinksSpeakersOnly = R"json([
    {"name":"alsa_output.pci-0000_09_00.6.analog-stereo",
     "description":"Ryzen HD Audio Controller Analog Stereo",
     "active_port":"analog-output-speaker","properties":{"device.name":"alsa_card.pci-0000_09_00.6"}}])json";

void standbyTvPlays() {
    const auto found = screenSinkOf(tv(), cardsWith("available"), sinksBoth);
    expect(found && found->playing(), "the TV in standby has its sink");
    expect(found && found->sink == "alsa_output.pci-0000_09_00.1.hdmi-stereo" &&
               found->description ==
                   "Radeon High Definition Audio Controller Digital Stereo (HDMI)" &&
               found->port == "hdmi-output-0",
           "the sink is the one on the TV's port, with SDL's name for it");
}

void tvOffHasNoSoundNow() {
    const auto found = screenSinkOf(tv(), cardsWith("not available"), sinksSpeakersOnly);
    expect(found && !found->playing() && found->card == "alsa_card.pci-0000_09_00.1",
           "the TV fully off is found, without sound now");
}

void otherGpuIsNotTheScreens() {
    const ScreenIdentity elsewhere{.monitorName = "58UHD_LCD_TV", .gpu = "0000:0b:00.0"};
    expect(!screenSinkOf(elsewhere, cardsWith("available"), sinksBoth),
           "a port of another GPU's audio does not name this screen");
}

void unnamedScreenHasNone() {
    const ScreenIdentity panel{.monitorName = "", .gpu = "0000:09:00.0"};
    expect(!screenSinkOf(panel, cardsWith("available"), sinksBoth),
           "a screen without an EDID name has no port");
    const ScreenIdentity monitor{.monitorName = "DELL U2720Q", .gpu = "0000:09:00.0"};
    expect(!screenSinkOf(monitor, cardsWith("available"), sinksBoth),
           "a screen no port names has none");
    expect(!screenSinkOf(tv(), "not json", sinksBoth), "unreadable text gives none");
}

void sinksAreListedByName() {
    const std::vector<opensu::audio::NamedSink> sinks = opensu::audio::sinksOf(sinksBoth);
    expect(sinks.size() == 2 && sinks[0].sink == "alsa_output.pci-0000_09_00.6.analog-stereo" &&
               sinks[1].description ==
                   "Radeon High Definition Audio Controller Digital Stereo (HDMI)",
           "each sink by name, with its description");
    expect(opensu::audio::sinksOf("not json").empty(), "unreadable text lists none");
}

} // namespace

int main() try {
    standbyTvPlays();
    tvOffHasNoSoundNow();
    otherGpuIsNotTheScreens();
    unnamedScreenHasNone();
    sinksAreListedByName();
    std::printf("screen_sink: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
