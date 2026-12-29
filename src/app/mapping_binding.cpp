#include "mapping_binding.hpp"

#include <utility>

#include "mapping_choices.hpp"

namespace opensu::app {
namespace {

using gamepad::Button;

constexpr std::string_view buttonPrefix = "button.";
constexpr std::string_view stickPrefix = "stick.";
constexpr std::string_view chordPrefix = "chord.";

template <class... Ts> struct Overloaded : Ts... {
    using Ts::operator()...;
};

} // namespace

std::optional<gamepad::Stick> stickOf(Button button) {
    if (button == Button::L3) {
        return gamepad::Stick::Left;
    }
    if (button == Button::R3) {
        return gamepad::Stick::Right;
    }
    return std::nullopt;
}

std::string stickGlyph(gamepad::Stick stick) {
    return stick == gamepad::Stick::Left ? "LS" : "RS";
}

std::vector<std::string> glyphsOf(const input::PadChord& chord, input::BackNames back) {
    return {std::string{input::glyphOf(chord.modifier, back)},
            std::string{input::glyphOf(chord.trigger, back)}};
}

std::optional<MappingBinding> MappingBinding::named(std::string_view id) {
    if (id.starts_with(buttonPrefix)) {
        const Button button = gamepad::buttonNamed(id.substr(buttonPrefix.size()));
        return button == Button::None ? std::nullopt : std::optional{MappingBinding{button}};
    }
    if (id.starts_with(stickPrefix)) {
        const std::optional<gamepad::Stick> stick =
            gamepad::stickNamed(id.substr(stickPrefix.size()));
        return stick ? std::optional{MappingBinding{*stick}} : std::nullopt;
    }
    if (id.starts_with(chordPrefix)) {
        const std::string_view pair = id.substr(chordPrefix.size());
        const std::size_t dot = pair.find('.');
        if (dot != std::string_view::npos) {
            return MappingBinding{input::PadChord{gamepad::buttonNamed(pair.substr(0, dot)),
                                                  gamepad::buttonNamed(pair.substr(dot + 1))}};
        }
    }
    return std::nullopt;
}

std::string MappingBinding::id() const {
    return std::visit(
        Overloaded{[](Button button) {
                       return std::string{buttonPrefix} + std::string{gamepad::name(button)};
                   },
                   [](gamepad::Stick stick) {
                       return std::string{stickPrefix} + std::string{gamepad::name(stick)};
                   },
                   [](const input::PadChord& chord) {
                       return std::string{chordPrefix} +
                              std::string{gamepad::name(chord.modifier)} + "." +
                              std::string{gamepad::name(chord.trigger)};
                   }},
        subject_);
}

bool MappingBinding::setIn(const input::ButtonMap* map) const {
    return map != nullptr && std::visit(Overloaded{[map](Button button) {
                                                       return map->buttons().contains(button);
                                                   },
                                                   [map](gamepad::Stick stick) {
                                                       return map->sticks().contains(stick);
                                                   },
                                                   [map](const input::PadChord& chord) {
                                                       return map->chord(chord) != nullptr;
                                                   }},
                                        subject_);
}

bool MappingBinding::idleIn(const input::ButtonMap& map) const {
    return std::visit(Overloaded{[&map](Button button) {
                                     return map.output(button) ==
                                            input::ButtonOutput{input::PadOutput{}};
                                 },
                                 [](gamepad::Stick) {
                                     return false;
                                 },
                                 [&map](const input::PadChord& chord) {
                                     const input::ChordOutput* does = map.chord(chord);
                                     return does == nullptr || input::removes(*does);
                                 }},
                      subject_);
}

std::string MappingBinding::valueIn(const input::ButtonMap& map) const {
    return std::visit(Overloaded{[&map](Button button) {
                                     return input::describe(map.output(button));
                                 },
                                 [&map](gamepad::Stick stick) {
                                     const input::StickOutput mouse = map.stick(stick);
                                     return mouse ? input::describe(*mouse)
                                                  : input::stickLabel(stick);
                                 },
                                 [&map](const input::PadChord& chord) {
                                     const input::ChordOutput* does = map.chord(chord);
                                     return does == nullptr || input::removes(*does)
                                                ? std::string{"Off"}
                                                : input::describe(*does);
                                 }},
                      subject_);
}

ui::MappingItem MappingBinding::rowIn(const input::ButtonMap& map, input::BackNames back) const {
    ui::MappingItem row;
    row.value = valueIn(map);
    std::visit(Overloaded{[&](Button button) {
                              const input::ButtonOutput output = map.output(button);
                              const auto* buttons = std::get_if<input::PadOutput>(&output);
                              row.button = button;
                              row.glyphs = {std::string{input::glyphOf(button, back)}};
                              row.label = input::buttonLabel(button, back);
                              row.valueGlyphs = buttons != nullptr ? glyphsOf(*buttons)
                                                                   : std::vector<std::string>{};
                              row.changed = output != input::ButtonOutput{input::PadOutput{button}};
                          },
                          [&](gamepad::Stick stick) {
                              row.glyphs = {stickGlyph(stick)};
                              row.label = input::stickLabel(stick);
                              row.changed = map.stick(stick).has_value();
                          },
                          [&](const input::PadChord& chord) {
                              const input::ChordOutput* does = map.chord(chord);
                              const auto* sent =
                                  does != nullptr ? std::get_if<input::PadOutput>(does) : nullptr;
                              row.glyphs = glyphsOf(chord, back);
                              row.label = input::describe(chord, back);
                              row.valueGlyphs = sent != nullptr && !input::removes(*does)
                                                    ? glyphsOf(*sent)
                                                    : std::vector<std::string>{};
                              row.changed = true;
                              row.chord = {chord.modifier, chord.trigger};
                          }},
               subject_);
    return row;
}

void MappingBinding::clearIn(input::ButtonMap& map) const {
    std::visit(Overloaded{[&map](Button button) {
                              map.clearButton(button);
                          },
                          [&map](gamepad::Stick stick) {
                              map.clearStick(stick);
                          },
                          [&map](const input::PadChord& chord) {
                              map.removeChord(chord);
                          }},
               subject_);
}

void MappingBinding::turnOffIn(input::ButtonMap& map) const {
    if (const auto* button = std::get_if<Button>(&subject_)) {
        static_cast<void>(map.setButton(*button, input::PadOutput{}));
    } else if (const auto* chord = std::get_if<input::PadChord>(&subject_)) {
        map.blockChord(*chord);
    }
}

void MappingBinding::copy(const input::ButtonMap& from, input::ButtonMap& to) const {
    // What a map keeps was accepted when it was set, so it is not refused here.
    if (const auto* button = std::get_if<Button>(&subject_)) {
        static_cast<void>(to.setButton(*button, from.output(*button)));
    } else if (const auto* stick = std::get_if<gamepad::Stick>(&subject_)) {
        static_cast<void>(to.setStick(*stick, from.stick(*stick)));
    } else if (const auto* chord = std::get_if<input::PadChord>(&subject_)) {
        const input::ChordOutput* does = from.chord(*chord);
        if (does != nullptr && input::removes(*does)) {
            to.blockChord(*chord);
        } else if (does != nullptr) {
            static_cast<void>(to.setChord(*chord, *does));
        }
    }
}

std::vector<MappingBinding> bindingsIn(const input::ButtonMap& map) {
    std::vector<MappingBinding> all;
    for (const auto& [button, output] : map.buttons()) {
        all.emplace_back(button);
    }
    for (const auto& [stick, output] : map.sticks()) {
        all.emplace_back(stick);
    }
    for (const input::ChordMapping& mapping : map.chords()) {
        all.emplace_back(mapping.chord);
    }
    return all;
}

void RemovedBindings::changed(const settings::Layer& level, const input::ButtonMap& before,
                              const input::ButtonMap& after) {
    input::ButtonMap& lost = lost_[level];
    for (const MappingBinding& binding : bindingsIn(before)) {
        if (!binding.setIn(&after)) {
            binding.copy(before, lost);
        }
    }
    for (const MappingBinding& binding : bindingsIn(after)) {
        binding.clearIn(lost);
    }
}

const input::ButtonMap* RemovedBindings::at(const settings::Layer& level) const {
    const auto found = lost_.find(level);
    return found == lost_.end() || found->second.empty() ? nullptr : &found->second;
}

} // namespace opensu::app
