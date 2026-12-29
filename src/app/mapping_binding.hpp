// mapping_binding — one thing a button's bindings panel sets at each level: what the button sends,
// its stick (L3's and R3's), or a chord it is in. Reads, clears, turns off and copies it in a
// level's map, and draws it as a panel row. `RemovedBindings` remembers what each level lost this
// run, so the panel can offer it back.
#pragma once

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "gamepad/event.hpp"
#include "input/button_map.hpp"
#include "settings/setting_layers.hpp"
#include "ui/mapping_board_layout.hpp"

namespace opensu::app {

/// The stick `button` is the click of.
[[nodiscard]] std::optional<gamepad::Stick> stickOf(gamepad::Button button);
/// The stick's glyph key, drawn as a cap with this name.
[[nodiscard]] std::string stickGlyph(gamepad::Stick stick);
/// The glyphs of `chord`, the held button's first.
[[nodiscard]] std::vector<std::string> glyphsOf(const input::PadChord& chord,
                                                input::BackNames back);

class MappingBinding {
  public:
    using Subject = std::variant<gamepad::Button, gamepad::Stick, input::PadChord>;

    explicit MappingBinding(Subject subject) : subject_{subject} {
    }
    /// The one spelled `id`, or nothing.
    [[nodiscard]] static std::optional<MappingBinding> named(std::string_view id);
    /// `button.a`, `stick.left` or `chord.start.up`.
    [[nodiscard]] std::string id() const;

    [[nodiscard]] const Subject& subject() const noexcept {
        return subject_;
    }
    [[nodiscard]] bool isChord() const noexcept {
        return std::holds_alternative<input::PadChord>(subject_);
    }

    /// Whether `map` sets it; false for null.
    [[nodiscard]] bool setIn(const input::ButtonMap* map) const;
    /// Whether it does nothing in `map`: the button sends nothing, or the chord is not there or is
    /// turned off.
    [[nodiscard]] bool idleIn(const input::ButtonMap& map) const;
    /// What it does in `map`, in words; "Off" for a chord turned off.
    [[nodiscard]] std::string valueIn(const input::ButtonMap& map) const;
    /// Its row as `map` has it, without what depends on the level.
    [[nodiscard]] ui::MappingItem rowIn(const input::ButtonMap& map, input::BackNames back) const;

    /// Sets nothing for it, so the level under applies.
    void clearIn(input::ButtonMap& map) const;
    /// Makes the button or chord do nothing over what a level under has; a stick is left alone.
    void turnOffIn(input::ButtonMap& map) const;
    /// Sets it in `to` as `from` does.
    void copy(const input::ButtonMap& from, input::ButtonMap& to) const;

    bool operator==(const MappingBinding&) const = default;

  private:
    Subject subject_;
};

/// Everything `map` sets.
[[nodiscard]] std::vector<MappingBinding> bindingsIn(const input::ButtonMap& map);

/// What each level lost this run.
class RemovedBindings {
  public:
    /// `level` went from `before` to `after`: what it no longer sets is remembered, what it sets
    /// again forgotten.
    void changed(const settings::Layer& level, const input::ButtonMap& before,
                 const input::ButtonMap& after);
    /// What `level` lost, or null for nothing.
    [[nodiscard]] const input::ButtonMap* at(const settings::Layer& level) const;

  private:
    std::map<settings::Layer, input::ButtonMap> lost_;
};

} // namespace opensu::app
