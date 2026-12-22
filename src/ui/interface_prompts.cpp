#include "interface_prompts.hpp"

#include <algorithm>
#include <array>

#include "corner_hints.hpp"
#include "input/prompts.hpp"
#include "interface_input.hpp"

namespace opensu::ui {

std::string_view InterfacePrompts::glyph(gpu2d::ui::Action action) const {
    // A physical keyboard finishes a line with the key A is on.
    if (action == gpu2d::ui::Action::Submit && glyphs_.keys()) {
        return input::glyphOf(gamepad::Button::A);
    }
    return input::glyphOf(buttonOfInterfaceAction(action));
}

bool InterfacePrompts::bound(gpu2d::ui::Action action, bool typing) {
    using gpu2d::ui::Action;
    if (glyphs_.remote()) {
        constexpr std::array remoteKeys{Action::Up,    Action::Down,   Action::Left,
                                        Action::Right, Action::Accept, Action::Back};
        return !keyboard_.isOpen() && std::ranges::find(remoteKeys, action) != remoteKeys.end();
    }
    if (!glyphs_.keys()) {
        // The pad types on an open keyboard, whose own row names its buttons.
        return !keyboard_.isOpen();
    }
    if (!typing) {
        return true;
    }
    return std::ranges::any_of(typingKeys, [action](const TypingKey& key) {
        return key.action == action;
    });
}

std::optional<gpu2d::ui::Hint> InterfacePrompts::rest() const {
    if (!glyphs_.remote() || keyboard_.isOpen()) {
        return std::nullopt;
    }
    return gpu2d::ui::Hint{{gpu2d::ui::Action::Accept}, remoteRest};
}

void InterfacePrompts::print(gpu2d::Fingerprint& out) const {
    glyphs_.print(out);
    out.add(keyboard_.isOpen());
}

float InterfacePrompts::width(gpu2d::ui::Action action, float height) {
    return glyphs_.advance(glyph(action), height);
}

void InterfacePrompts::draw(gpu2d::Canvas& canvas, gpu2d::ui::Action action, const gpu2d::Rect& box,
                            gpu2d::Colour ink) {
    glyphs_.paint(canvas, glyph(action),
                  gpu2d::Point{box.x + box.width * 0.5f, box.y + box.height * 0.5f}, box.height,
                  ink);
}

} // namespace opensu::ui
