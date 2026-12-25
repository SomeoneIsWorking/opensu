#include "game_typing.hpp"

#include <algorithm>
#include <chrono>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "lucent/log.h"
#include "session/ei_input.hpp"
#include "session/stage_keymap.hpp"
#include "session/stage_text.hpp"

namespace opensu::app {
namespace {

/// The client name openSU's typing goes to Gamescope's input emulation as.
constexpr const char* typingClient = "opensu-typing";
/// How long Gamescope gets to hand over its input device.
constexpr auto deviceWait = std::chrono::seconds{2};

std::uint32_t symbolOf(GameKey key) noexcept {
    switch (key) {
    case GameKey::Backspace:
        return XKB_KEY_BackSpace;
    case GameKey::Enter:
        return XKB_KEY_Return;
    case GameKey::Escape:
        return XKB_KEY_Escape;
    case GameKey::Tab:
        return XKB_KEY_Tab;
    case GameKey::Left:
        return XKB_KEY_Left;
    case GameKey::Right:
        return XKB_KEY_Right;
    case GameKey::Up:
        return XKB_KEY_Up;
    case GameKey::Down:
        return XKB_KEY_Down;
    }
    return XKB_KEY_NoSymbol;
}

class StageGameTyping final : public GameTyping {
  public:
    explicit StageGameTyping(const display::GameDisplaySource& stage)
        : stage_{stage}, input_{stage, typingClient}, keymap_{stage} {
        if (!input_.awaitReady(deviceWait)) {
            throw std::runtime_error{"Gamescope gave no input device to type with"};
        }
    }

    bool type(std::string_view text) override {
        // Printable ASCII's keysyms are its codes (Latin 1).
        const bool ascii = std::ranges::all_of(text, [](char character) {
            return character >= ' ' && character <= '~';
        });
        const auto now = std::chrono::steady_clock::now();
        // While the last text's key map is in, keys of the stage's map would be read wrong.
        if (!ascii || now < otherMapUntil_) {
            otherMapUntil_ = now + session::StageText::mapLasts;
            return typeWithoutKeys(std::string{text});
        }
        bool all = true;
        for (const char character : text) {
            all = tap(static_cast<std::uint32_t>(static_cast<unsigned char>(character))) && all;
        }
        return all;
    }
    void press(GameKey key) override {
        tap(symbolOf(key));
    }

  private:
    bool typeWithoutKeys(const std::string& text) {
        try {
            if (!text_) {
                text_ = std::make_unique<session::StageText>(stage_);
            }
        } catch (const std::runtime_error& error) {
            lucent::warn("typing", "the stage's input method: {}", error.what());
            return false;
        }
        return text_->type(text);
    }
    /// Presses and lets go of the key typing `keysym`, Shift held around it where the map puts it
    /// on the second level; false when the map has no key for it or the stage is away.
    bool tap(std::uint32_t keysym) {
        if (!input_.awaitReady(deviceWait)) {
            return false;
        }
        const std::optional<session::KeyStroke> stroke = keymap_.strokeFor(keysym);
        if (!stroke) {
            return false;
        }
        if (stroke->shifted) {
            input_.key(KEY_LEFTSHIFT, true);
        }
        input_.key(stroke->key, true);
        input_.flush();
        input_.key(stroke->key, false);
        if (stroke->shifted) {
            input_.key(KEY_LEFTSHIFT, false);
        }
        input_.flush();
        return true;
    }

    display::GameDisplaySource stage_;
    session::EiInput input_;
    session::StageKeymap keymap_;
    /// Made by the first text that needs it.
    std::unique_ptr<session::StageText> text_;
    std::chrono::steady_clock::time_point otherMapUntil_{};
};

} // namespace

bool typesIntoGames(bool onGamescope, const EmbedSocket& /*embed*/) noexcept {
    return onGamescope;
}

std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplaySource& stage,
                                           EmbedSocket& /*embed*/) {
    return std::make_unique<StageGameTyping>(stage);
}

} // namespace opensu::app
