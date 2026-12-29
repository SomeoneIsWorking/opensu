#include "chord_set.hpp"

#include <utility>
#include <variant>

namespace opensu::input {

gamepad::ChordTriggers ChordSet::triggers() const {
    gamepad::ChordTriggers triggers{
        .chords = {},
        .holdDelay = holdDelay,
        .ownDelays = {{gamepad::Button::QuickMenu, quickMenuHoldDelay}}};
    for (const auto& [button, gesture] :
         {std::pair{gamepad::Button::Guide, Gesture::HoldGuide},
          std::pair{gamepad::Button::QuickMenu, Gesture::HoldQuickMenu}}) {
        if (shell_->actionFor(gesture)) {
            triggers.holds.insert(button);
        }
    }
    for (const ChordBinding& binding : shell_->chords()) {
        triggers.chords.insert(binding.chord);
    }
    for (const ChordMapping& mapping : game_) {
        triggers.chords.insert(mapping.chord);
    }
    return triggers;
}

std::optional<Action> ChordSet::actionFor(const PadChord& chord) const {
    if (const std::optional<Action> action = shell_->actionFor(chord)) {
        return action;
    }
    for (const ChordMapping& mapping : game_) {
        if (const auto* action = std::get_if<Action>(&mapping.output);
            action != nullptr && mapping.chord == chord) {
            return *action;
        }
    }
    return std::nullopt;
}

std::vector<ChordListing> ChordSet::on(gamepad::Button modifier) const {
    std::vector<ChordListing> listed;
    for (const ChordBinding& binding : shell_->chordsOn(modifier)) {
        listed.push_back(ChordListing{binding.chord, std::string{label(binding.action)}, false});
    }
    for (const ChordMapping& mapping : game_) {
        if (mapping.chord.modifier != modifier || shell_->actionFor(mapping.chord)) {
            continue;
        }
        const bool sends = !std::holds_alternative<Action>(mapping.output);
        listed.push_back(
            ChordListing{mapping.chord, (sends ? "Sends " : "") + describe(mapping.output), true});
    }
    return listed;
}

} // namespace opensu::input
