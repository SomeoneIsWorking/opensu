#include "keyboard_chrome.hpp"

#include "gpu2d/fingerprint.hpp"

#include <string>
#include <utility>

namespace opensu::ui {

void KeyboardChrome::setFrame(const ChromeFrame& frame, float fingerDp, float below) noexcept {
    frame_ = frame;
    below_ = below;
    keyboard_.setRoom(room(), frame.dp);
    touch_.setRoom(room(), fingerDp);
    fade_.follow(keyboard_.isOpen(), frame.now);
}

Rect KeyboardChrome::room() const noexcept {
    return Rect{0.0f, 0.0f, frame_.width, frame_.height - below_};
}

KeyboardLayout KeyboardChrome::layout() const {
    return layoutKeyboard(room(), frame_.dp, keyboard_.style(), keyboard_.preview().has_value(),
                          keyboard_.size(), keyboard_.language());
}

std::unique_ptr<ChromePart> KeyboardChrome::settingsPart(std::string id,
                                                         KeyboardSettingsPart part) {
    return std::make_unique<ChromePart>(std::move(id),
                                        [this, part](gpu2d::ui::ActContext& /*context*/) {
                                            if (settled_) {
                                                settled_(part);
                                            }
                                        });
}

float KeyboardChrome::top() const {
    return keyboard_.isOpen() ? layout().panel.y : frame_.height;
}

Rect KeyboardChrome::taken() const {
    if (touch_.isOpen()) {
        return touch_.layout().panel;
    }
    if (!keyboard_.isOpen()) {
        return {};
    }
    const float from = keyboard_.settingsOpen() ? 0.0f : top();
    return Rect{0.0f, from, frame_.width, frame_.height - from};
}

std::optional<std::uint64_t> KeyboardChrome::revision() const {
    // Its keys follow what it types; while up it is built every layout.
    if (keyboard_.isOpen()) {
        return std::nullopt;
    }
    gpu2d::Fingerprint out;
    out.add(frame_.width);
    out.add(frame_.height);
    out.add(touch_.print());
    return out.value();
}

std::unique_ptr<gpu2d::ui::Widget> KeyboardChrome::build(const gpu2d::ui::Theme& /*theme*/) {
    auto root = std::make_unique<ChromePanel>(
        [this](gpu2d::ui::Painter& painter) {
            painter_.paint(painter.canvas, keyboard_, Point{room().width, room().height}, frame_.dp,
                           fade_.look(frame_.now));
            if (touch_.isOpen()) {
                touchPainter_.paint(painter.canvas, touch_, TouchKeyboard::Clock::now(), 1.0f);
            }
        },
        [this](gpu2d::ui::PrintContext& context) {
            // Open or fading, it may change any frame: its keys, its text, its caret.
            if (fade_.visible(frame_.now)) {
                context.out.add(context.now);
            }
            context.out.add(touch_.print());
            if (touch_.moving()) {
                context.out.add(context.now);
            }
        });
    if (touch_.isOpen()) {
        root->solid(onCanvas(touch_.layout().panel));
        return root;
    }
    if (!keyboard_.isOpen()) {
        return root;
    }
    const KeyboardLayout keys = layout();
    if (keyboard_.settingsOpen()) {
        root->solid(gpu2d::Rect{0.0f, 0.0f, frame_.width, frame_.height});
        const KeyboardSettingsLayout card = layoutKeyboardSettings(keys);
        for (std::size_t i = 0; i < card.parts.size(); ++i) {
            root->part(settingsPart("keyboard/settings/" + std::to_string(i),
                                    static_cast<KeyboardSettingsPart>(i)),
                       onCanvas(card.parts[i]));
        }
        root->part(settingsPart("keyboard/settings", KeyboardSettingsPart::Toggle),
                   onCanvas(keys.settings));
        return root;
    }
    root->solid(gpu2d::Rect{0.0f, keys.panel.y, frame_.width, frame_.height - keys.panel.y});
    root->part(settingsPart("keyboard/settings", KeyboardSettingsPart::Toggle),
               onCanvas(keys.settings));
    for (std::size_t i = 0; i < keys.keys.size(); ++i) {
        root->part(std::make_unique<ChromePart>(
                       "keyboard/key/" + std::to_string(i),
                       [this, i](gpu2d::ui::ActContext& /*context*/) {
                           keyboard_.focusKey(i);
                           if (pressed_) {
                               pressed_();
                           }
                       },
                       [this, i](gpu2d::ui::ActContext& context) {
                           if (keyboard_.focusKey(i)) {
                               context.sound(gpu2d::ui::Sound::Move);
                           }
                       }),
                   onCanvas(keys.keys[i]));
    }
    return root;
}

} // namespace opensu::ui
