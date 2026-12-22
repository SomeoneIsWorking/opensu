#include "peer_question.hpp"

#include <algorithm>
#include <memory>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

namespace opensu::app {

void PeerQuestion::ask(std::string title, const std::string& body, std::string grant,
                       std::function<void(bool)> answered) {
    close();
    const auto answer = [this, answered = std::move(answered)](bool granted) {
        title_.clear();
        answered(granted);
    };
    std::vector<gpu2d::ui::Dialog::Choice> choices;
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = "Decline",
                                                .chosen =
                                                    [answer] {
                                                        answer(false);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Normal,
                                                .exits = true});
    choices.push_back(gpu2d::ui::Dialog::Choice{.label = std::move(grant),
                                                .chosen =
                                                    [answer] {
                                                        answer(true);
                                                    },
                                                .kind = gpu2d::ui::ButtonKind::Primary,
                                                .exits = false});
    title_ = std::move(title);
    sounds_.play(audio::Effect::Open);
    navigator_.push(std::make_unique<gpu2d::ui::Dialog>(title_, body, std::move(choices), 0));
}

const gpu2d::ui::Screen* PeerQuestion::dialog() const {
    if (title_.empty()) {
        return nullptr;
    }
    const std::vector<const gpu2d::ui::Screen*> open = navigator_.screens();
    const auto found = std::ranges::find_if(open, [this](const gpu2d::ui::Screen* screen) {
        return screen->id() == "dialog" && screen->title() == title_;
    });
    return found == open.end() ? nullptr : *found;
}

void PeerQuestion::close() {
    if (const gpu2d::ui::Screen* const open = dialog()) {
        navigator_.closeFrom(*open);
    }
    title_.clear();
}

} // namespace opensu::app
