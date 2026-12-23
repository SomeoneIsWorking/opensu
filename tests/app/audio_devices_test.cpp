// The audio outputs through the volume owner: the list, the default, choosing, and why there are
// none.
#include <cstdio>

#include "audio_devices.hpp"
#include "host_fakes.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

void listsAndChooses() {
    auto mixer = std::make_unique<test::FakeMixer>();
    audio::SystemVolume volume{std::move(mixer)};
    app::AudioDevices outputs{volume};
    expect(outputs.sinks().empty() && outputs.current() == nullptr, "nothing is read until asked");
    outputs.refresh();
    expect(outputs.sinks().size() == 2 && outputs.current()->name == "Speakers", "the default");
    expect(outputs.choose("2").empty() && outputs.current()->name == "Headphones",
           "choosing makes it the default");
    expect(outputs.unavailable().empty(), "a mixer lists outputs");
    expect(outputs.chooseSource("4").empty() && outputs.sources().back().isDefault &&
               outputs.setSourcePercent("4", 25).empty() &&
               outputs.sources().back().level.percent == 25,
           "an input is chosen and set the same way");
}

void withoutAMixerSaysWhy() {
    audio::SystemVolume volume{nullptr};
    const app::AudioDevices outputs{volume};
    expect(!outputs.unavailable().empty(), "no mixer is said");
}

} // namespace

int main() try {
    listsAndChooses();
    withoutAMixerSaysWhy();
    std::printf("audio_devices: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
