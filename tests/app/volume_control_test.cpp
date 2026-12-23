// The volume actions over a fake mixer: each moves the mixer five percent or mutes it, every change
// is shown once but a row's own, a step at 0 or 100 still shows the volume, the volume at start is
// not a change, and a missing mixer is refused with a toast.
#include <cstdio>
#include <memory>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"
#include "volume_control.hpp"

namespace {

using namespace opensu;
using input::Action;
using test::expect;

class FakeMixer final : public audio::VolumeBackend {
  public:
    FakeMixer(audio::VolumeState* state, bool* wrote) : state_{state}, wrote_{wrote} {
    }
    [[nodiscard]] std::string_view name() const override {
        return "fake";
    }
    std::optional<audio::VolumeState> read() override {
        return *state_;
    }
    bool setPercent(int percent) override {
        *wrote_ = true;
        state_->percent = percent;
        return true;
    }
    bool setMuted(bool muted) override {
        *wrote_ = true;
        state_->muted = muted;
        return true;
    }

    std::vector<audio::AudioDevice> sinks() override {
        return {};
    }
    bool setDefaultSink(const std::string&) override {
        return false;
    }

  private:
    audio::VolumeState* state_;
    bool* wrote_;
};

void actionsMoveTheMixerAndAreShownOnce() {
    audio::VolumeState mixer{40, false};
    bool wrote = false;
    std::vector<audio::VolumeState> shown;
    std::vector<std::string> said;
    app::VolumeControl control{std::make_unique<FakeMixer>(&mixer, &wrote),
                               {[&](const audio::VolumeState& s) {
                                    shown.push_back(s);
                                },
                                [&](const std::string& text, bool) {
                                    said.push_back(text);
                                }}};
    expect(shown.empty(), "the volume at start is not shown");
    control.act(Action::VolumeUp);
    expect(mixer.percent == 45 && shown.size() == 1 && shown[0].percent == 45, "up");
    control.act(Action::VolumeDown);
    control.act(Action::VolumeDown);
    expect(mixer.percent == 35 && shown.size() == 3, "down, each shown once");
    control.act(Action::VolumeMute);
    expect(mixer.muted && shown.back().muted, "mute");
    control.act(Action::VolumeMute);
    expect(!mixer.muted, "unmute");
    wrote = false;
    control.act(Action::Home);
    control.act(Action::Confirm);
    expect(!wrote, "an action that is not the volume's does nothing");
    expect(said.empty(), "nothing was refused");
}

void aStepAtEitherEndStillShowsTheVolume() {
    audio::VolumeState full{100, false};
    bool wrote = false;
    std::vector<audio::VolumeState> shown;
    app::VolumeControl atFull{std::make_unique<FakeMixer>(&full, &wrote),
                              {[&](const audio::VolumeState& s) {
                                   shown.push_back(s);
                               },
                               [](const std::string&, bool) {
                               }}};
    atFull.act(Action::VolumeUp);
    expect(full.percent == 100 && shown.size() == 1 && shown[0].percent == 100,
           "up at 100 shows 100");

    audio::VolumeState silent{0, false};
    std::vector<audio::VolumeState> shownAtZero;
    app::VolumeControl atZero{std::make_unique<FakeMixer>(&silent, &wrote),
                              {[&](const audio::VolumeState& s) {
                                   shownAtZero.push_back(s);
                               },
                               [](const std::string&, bool) {
                               }}};
    atZero.act(Action::VolumeDown);
    expect(silent.percent == 0 && shownAtZero.size() == 1 && shownAtZero[0].percent == 0,
           "down at 0 shows 0");
}

void aRowsOwnChangeIsNotShownAgain() {
    audio::VolumeState mixer{40, false};
    bool wrote = false;
    std::size_t shown = 0;
    app::VolumeControl control{std::make_unique<FakeMixer>(&mixer, &wrote),
                               {[&](const audio::VolumeState&) {
                                    ++shown;
                                },
                                [](const std::string&, bool) {
                                }}};
    expect(control.setPercent(70).empty() && control.toggleMute().empty(), "the rows act");
    expect(mixer.percent == 70 && mixer.muted && shown == 0, "and are their own display");
    control.act(Action::VolumeUp);
    expect(shown == 1, "a key after them is shown");
}

void onlyADesktopWithItsOwnDisplayHidesOpenSUs() {
    using app::VolumeControl;
    expect(VolumeControl::desktopShowsVolume(false, "KDE"), "Plasma draws its own");
    expect(VolumeControl::desktopShowsVolume(false, "ubuntu:GNOME"), "GNOME draws its own");
    expect(!VolumeControl::desktopShowsVolume(true, "KDE"),
           "the login session always shows its own");
    expect(!VolumeControl::desktopShowsVolume(false, ""), "no desktop named: openSU shows its own");
    expect(!VolumeControl::desktopShowsVolume(false, "gamescope"), "Gamescope draws none");
    expect(!VolumeControl::desktopShowsVolume(false, "KDEish"), "a name only like KDE is not it");
}

void withoutAMixerEveryActionIsRefused() {
    std::vector<std::string> said;
    std::size_t shown = 0;
    app::VolumeControl control{nullptr,
                               {[&](const audio::VolumeState&) {
                                    ++shown;
                                },
                                [&](const std::string& text, bool error) {
                                    said.push_back(error ? text : "");
                                }}};
    control.act(Action::VolumeUp);
    control.act(Action::VolumeMute);
    expect(said.size() == 2 && said[0].find("install") != std::string::npos && shown == 0,
           "each is refused with the install advice and shows nothing");
}

} // namespace

int main() try {
    actionsMoveTheMixerAndAreShownOnce();
    aStepAtEitherEndStillShowsTheVolume();
    aRowsOwnChangeIsNotShownAgain();
    onlyADesktopWithItsOwnDisplayHidesOpenSUs();
    withoutAMixerEveryActionIsRefused();
    std::printf("volume_control: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
