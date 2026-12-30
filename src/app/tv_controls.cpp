#include "tv_controls.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "host/screens.hpp"
#include "ui/entry_screen.hpp"
#include "ui/message_text.hpp"

namespace opensu::app {
namespace {

constexpr std::string_view ownPrefix = "tv.";
constexpr std::string_view pairPrefix = "tv.pair:";
constexpr const char* searchId = "tv.search";
constexpr const char* showId = "tv.show";
constexpr const char* inputId = "tv.input";
constexpr const char* followsId = "tv.follows";
constexpr const char* volumeId = "tv.volume";
constexpr const char* forgetId = "tv.forget";
constexpr const char* codeCardId = "devices/tv/code";
constexpr std::size_t codeDigits = 6;

std::string inputName(int input) {
    return "HDMI " + std::to_string(input);
}

} // namespace

void TvControls::shownOn(const display::DrmScreen* screen) {
    const bool was = onTv_;
    onTv_ = screen != nullptr && !host::builtInConnector(screen->connector);
    cableInput_ = screen != nullptr ? screen->hdmiPort : 0;
    if (television_ != nullptr && onTv_ && !was && preferences_.values().tvFollows &&
        input() != 0) {
        television_->showInput(input());
    }
}

void TvControls::tick() {
    if (television_ == nullptr) {
        return;
    }
    using Pairing = tv::Television::Pairing;
    tv::Television::State now = television_->state();
    if (now == seen_) {
        return;
    }
    const tv::Television::State before = std::exchange(seen_, std::move(now));
    if (seen_.problems != before.problems) {
        hooks_.say(ui::sentence(seen_.problem), true);
    }
    if (seen_.pairing == Pairing::WaitsForCode && before.pairing != Pairing::WaitsForCode) {
        askCode(pairingWith_);
    } else if (seen_.pairing == Pairing::None && before.pairing != Pairing::None) {
        closeCode();
        if (seen_.paired && !before.paired) {
            hooks_.say("Connected to " + seen_.paired->name, false);
        }
    }
    hooks_.changed();
}

void TvControls::read() {
    if (television_ != nullptr && !television_->state().paired) {
        television_->search();
    }
}

std::vector<ui::SettingsRow> TvControls::rows() const {
    using ui::RowKind;
    std::vector<ui::SettingsRow> rows;
    if (television_ == nullptr) {
        return rows;
    }
    rows.push_back(ui::makeHeading("TV"));
    if (!seen_.paired) {
        const bool busy = seen_.pairing != tv::Television::Pairing::None;
        for (const tv::FoundTv& found : seen_.found) {
            rows.push_back(ui::makeRow(std::string{pairPrefix} + found.name,
                                       busy ? RowKind::Info : RowKind::Action, found.name,
                                       "Switch its input and change its volume from here. It shows "
                                       "a code to type once.",
                                       busy ? "Connecting" : "Connect"));
        }
        rows.push_back(ui::makeRow(
            searchId, seen_.searching ? RowKind::Info : RowKind::Action, "Look for TVs",
            seen_.found.empty() ? "Finds an Android TV or Google TV that is on, on this network"
                                : "",
            seen_.searching ? "Looking" : "Look"));
        return rows;
    }
    const settings::Settings& values = preferences_.values();
    const int shown = input();
    rows.push_back(ui::makeRow(showId, RowKind::Action, "Show this device on the TV",
                               "Turns " + seen_.paired->name + " on and to this device's input",
                               shown != 0 ? inputName(shown) : "Show"));
    ui::Options inputs{
        .labels = {cableInput_ != 0 ? "Automatic (" + inputName(cableInput_) + ")" : "Automatic"},
        .chosen = static_cast<std::size_t>(values.tvInput)};
    for (int each = 1; each <= settings::tvInputs; ++each) {
        inputs.labels.push_back(inputName(each));
    }
    rows.push_back(ui::makeChoice(inputId, "TV input", "The one this device is plugged into",
                                  std::move(inputs)));
    rows.push_back(ui::makeToggle(followsId, "Switch the TV by itself",
                                  "When " OPENSU_DISPLAY_NAME " starts on the TV or moves to it",
                                  values.tvFollows));
    rows.push_back(ui::makeToggle(volumeId, "Volume buttons change the TV's volume",
                                  "While " OPENSU_DISPLAY_NAME " shows on the TV",
                                  values.tvVolume));
    ui::SettingsRow forget =
        ui::makeRow(forgetId, RowKind::Action, "Forget " + seen_.paired->name, "", "Forget");
    forget.confirm = "Connecting it again takes a new code.";
    rows.push_back(std::move(forget));
    return rows;
}

bool TvControls::owns(std::string_view id) {
    return id.starts_with(ownPrefix);
}

void TvControls::run(const std::string& id, int step) {
    if (television_ == nullptr) {
        return;
    }
    settings::Settings& values = preferences_.values();
    if (id == searchId) {
        television_->search();
    } else if (id == showId) {
        if (const std::string refused = show(); !refused.empty()) {
            hooks_.say(refused, true);
        }
    } else if (id == forgetId) {
        television_->forget();
    } else if (id == inputId) {
        constexpr int choices = settings::tvInputs + 1;
        values.tvInput = ((values.tvInput + step) % choices + choices) % choices;
        preferences_.save();
    } else if (id == followsId) {
        values.tvFollows = !values.tvFollows;
        preferences_.save();
    } else if (id == volumeId) {
        values.tvVolume = !values.tvVolume;
        preferences_.save();
    } else if (id.starts_with(pairPrefix)) {
        const std::string name = id.substr(pairPrefix.size());
        const auto found = std::ranges::find(seen_.found, name, &tv::FoundTv::name);
        if (found != seen_.found.end()) {
            pairingWith_ = found->name;
            television_->pair(*found);
        }
    }
    hooks_.changed();
}

std::string TvControls::show() {
    if (television_ == nullptr || !television_->state().paired) {
        return "No TV is connected. Settings › Display connects one.";
    }
    if (input() == 0) {
        return "The TV's input is not known. Pick it in Settings › Display.";
    }
    television_->showInput(input());
    return {};
}

bool TvControls::volume(input::Action action) {
    if (television_ == nullptr || !onTv_ || !preferences_.values().tvVolume || !seen_.paired) {
        return false;
    }
    switch (action) {
    case input::Action::VolumeUp:
        television_->press(tv::VolumeKey::Up);
        return true;
    case input::Action::VolumeDown:
        television_->press(tv::VolumeKey::Down);
        return true;
    case input::Action::VolumeMute:
        television_->press(tv::VolumeKey::Mute);
        return true;
    default:
        return false;
    }
}

int TvControls::input() const {
    const int chosen = preferences_.values().tvInput;
    return chosen != 0 ? chosen : cableInput_;
}

void TvControls::askCode(const std::string& tv) {
    code_.clear();
    closeCode();
    navigator_.push(std::make_unique<ui::EntryScreen>(
        ui::Entry{.id = codeCardId,
                  .title = "Connect to " + tv,
                  .note = "Type the code the TV shows.",
                  .label = "Code",
                  .placeholder = {},
                  .secret = false,
                  .mostBytes = codeDigits,
                  .text = [this]() -> const std::string& {
                      return code_;
                  },
                  .changed =
                      [this](std::string text) {
                          code_ = std::move(text);
                      },
                  .submitted =
                      [this] {
                          if (code_.size() != codeDigits) {
                              hooks_.say("The code has 6 letters and digits.", true);
                              return;
                          }
                          closeCode();
                          television_->code(code_);
                      },
                  .cancelled =
                      [this] {
                          closeCode();
                          television_->stopPairing();
                      }}));
    hooks_.openKeyboard();
}

void TvControls::closeCode() {
    for (const gpu2d::ui::Screen* screen : navigator_.screens()) {
        if (screen->id() == codeCardId) {
            navigator_.closeFrom(*screen);
            return;
        }
    }
}

} // namespace opensu::app
