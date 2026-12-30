#include "screen_resolution.hpp"

#include <algorithm>
#include <format>
#include <memory>
#include <utility>

namespace opensu::app {

void ScreenResolution::shownOn(const SizedScreen& screen) {
    if (screens_ == nullptr) {
        return;
    }
    // Moved mid-question: the screen left behind goes by what is kept for it.
    if (trial_) {
        const gpu2d::ui::Screen* question = trial_->question;
        trial_.reset();
        if (isOpen(question)) {
            navigator_.closeFrom(*question);
        }
    }
    screen_ = screen;
    modes_ = screens_->modes();
    // Without one the screen already starts with its own.
    if (const Mode mode = kept()) {
        give(mode);
    }
}

void ScreenResolution::tick(Clock::time_point now) {
    if (!trial_) {
        return;
    }
    const bool asking = isOpen(trial_->question);
    if (asking && now < trial_->until) {
        return;
    }
    const gpu2d::ui::Screen* question = trial_->question;
    takeBack();
    if (asking) {
        navigator_.closeFrom(*question);
    }
}

std::optional<ui::SettingsRow> ScreenResolution::row(std::string id) const {
    if (modes_.empty() || screen_.identity.empty()) {
        return std::nullopt;
    }
    return ui::makeChoice(std::move(id), "Resolution",
                          "Of " + screen_.name + ". A game's own resolution follows it.",
                          ui::optionsOf(offered(), current(), [](const Mode& mode) {
                              return mode ? host::label(*mode) : std::string{"Automatic"};
                          }));
}

void ScreenResolution::choose(int step, Clock::time_point now) {
    if (modes_.empty() || trial_) {
        return;
    }
    const Mode before = current();
    const Mode mode = ui::stepped(offered(), before, step);
    if (mode == before || !give(mode)) {
        return;
    }
    using Dialog = gpu2d::ui::Dialog;
    std::vector<Dialog::Choice> choices;
    choices.push_back(Dialog::Choice{.label = "Keep",
                                     .chosen =
                                         [this] {
                                             keep();
                                         },
                                     .kind = gpu2d::ui::ButtonKind::Primary});
    choices.push_back(Dialog::Choice{.label = "Go back",
                                     .chosen =
                                         [this] {
                                             takeBack();
                                         },
                                     .exits = true});
    auto question = std::make_unique<Dialog>(
        "Keep this resolution?",
        std::format("{}. Without an answer the last one comes back in {} seconds.",
                    mode ? host::label(*mode) : std::string{"Automatic"}, answerWithin.count()),
        std::move(choices));
    trial_ = Trial{
        .before = before, .shown = mode, .until = now + answerWithin, .question = question.get()};
    navigator_.push(std::move(question));
}

std::vector<ScreenResolution::Mode> ScreenResolution::offered() const {
    std::vector<Mode> offered{std::nullopt};
    offered.insert(offered.end(), modes_.begin(), modes_.end());
    return offered;
}

ScreenResolution::Mode ScreenResolution::current() const {
    return trial_ ? trial_->shown : kept();
}

ScreenResolution::Mode ScreenResolution::kept() const {
    const auto& all = preferences_.values().screenModes;
    const auto own = all.find(screen_.identity);
    const Mode mode = own == all.end() ? std::nullopt : host::screenModeSpelled(own->second);
    // Another cable or dock may not carry it.
    return mode && std::ranges::find(modes_, *mode) != modes_.end() ? mode : std::nullopt;
}

bool ScreenResolution::isOpen(const gpu2d::ui::Screen* question) const {
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    return std::ranges::find(open, question) != open.end();
}

bool ScreenResolution::give(const Mode& mode) {
    const std::string why = screens_->setMode(mode);
    if (!why.empty()) {
        refused_(why);
    }
    return why.empty();
}

void ScreenResolution::keep() {
    if (!trial_) {
        return;
    }
    auto& all = preferences_.values().screenModes;
    if (trial_->shown) {
        all[screen_.identity] = host::spelling(*trial_->shown);
    } else {
        all.erase(screen_.identity);
    }
    trial_.reset();
    preferences_.save();
}

void ScreenResolution::takeBack() {
    if (trial_) {
        const Mode before = trial_->before;
        trial_.reset();
        give(before);
    }
}

} // namespace opensu::app
