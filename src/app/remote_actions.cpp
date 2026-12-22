#include "remote_actions.hpp"

#include <algorithm>
#include <iterator>
#include <memory>
#include <utility>

#include "gpu2d/ui/screen.hpp"

#include "ui/interface_input.hpp"

namespace opensu::app {
namespace {

using gpu2d::ui::Action;

/// `label` within a phrase: "Tab" as in "Next tab".
std::string within(std::string label) {
    if (!label.empty() && label.front() >= 'A' && label.front() <= 'Z') {
        label.front() = static_cast<char>(label.front() - 'A' + 'a');
    }
    return label;
}

} // namespace

std::vector<RemoteActions::Entry>
RemoteActions::entriesOf(const std::vector<gpu2d::ui::Hint>& hints) {
    std::vector<Entry> entries;
    for (const gpu2d::ui::Hint& hint : hints) {
        for (const Action key : hint.keys) {
            if (key == Action::PreviousTab) {
                entries.push_back({"Previous " + within(hint.label), key});
            } else if (key == Action::NextTab) {
                entries.push_back({"Next " + within(hint.label), key});
            } else {
                entries.push_back({hint.label, key});
            }
        }
    }
    return entries;
}

std::vector<RemoteActions::Entry> RemoteActions::entriesOf(const std::vector<ui::Prompt>& prompts) {
    std::vector<Entry> entries;
    for (const ui::Prompt& prompt : prompts) {
        const std::optional<Action> action = ui::interfaceActionOf(prompt.button, false);
        if (action && *action != Action::Accept && *action != Action::Back) {
            entries.push_back({prompt.label, *action});
        }
    }
    return entries;
}

void RemoteActions::open(std::vector<Entry> entries) {
    if (entries.empty()) {
        return;
    }
    std::vector<std::string> labels;
    std::ranges::transform(entries, std::back_inserter(labels), &Entry::label);
    // None of them is the one in force.
    const std::size_t none = labels.size();
    navigator_.push(std::make_unique<gpu2d::ui::ChoiceList>(
        "More", std::move(labels), none, [this, entries = std::move(entries)](std::size_t at) {
            picked_ = entries.at(at).action;
        }));
}

void RemoteActions::service() {
    if (const std::optional<Action> action = std::exchange(picked_, std::nullopt)) {
        navigator_.act(*action);
    }
}

} // namespace opensu::app
