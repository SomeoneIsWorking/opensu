#include "game_typing.hpp"

#include <chrono>
#include <optional>
#include <stdexcept>

#include <linux/input-event-codes.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "session/ei_input.hpp"
#include "session/stage_keymap.hpp"

namespace paintedwall::app {
namespace {

/// The client name Painted Wall's typing goes to Gamescope's input emulation as.
constexpr const char* typingClient = "paintedwall-typing";
/// How long Gamescope gets to hand over its input device.
constexpr auto deviceWait = std::chrono::seconds{2};

class StageGameTyping final : public GameTyping {
  public:
    explicit StageGameTyping(const display::GameDisplay& stage)
        : input_{stage.eiSocket, typingClient}, keymap_{stage.waylandDisplay} {
        if (!input_.awaitReady(deviceWait)) {
            throw std::runtime_error{"Gamescope gave no input device to type with"};
        }
    }

    bool type(std::string_view text) override {
        bool all = true;
        for (const char character : text) {
            // Printable ASCII's keysyms are its codes (Latin 1).
            all = character >= ' ' && character <= '~' &&
                  tap(static_cast<std::uint32_t>(static_cast<unsigned char>(character))) && all;
        }
        return all;
    }
    void erase() override {
        tap(XKB_KEY_BackSpace);
    }
    void enter() override {
        tap(XKB_KEY_Return);
    }
    void caret(bool left) override {
        tap(left ? XKB_KEY_Left : XKB_KEY_Right);
    }

  private:
    /// Presses and lets go of the key typing `keysym`, Shift held around it where the map puts it
    /// on the second level; false when the map has no key for it.
    bool tap(std::uint32_t keysym) {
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

    session::EiInput input_;
    session::StageKeymap keymap_;
};

} // namespace

bool typesIntoGames(bool onGamescope, const EmbedSocket& /*embed*/) noexcept {
    return onGamescope;
}

std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplay& stage,
                                           EmbedSocket& /*embed*/) {
    return std::make_unique<StageGameTyping>(stage);
}

} // namespace paintedwall::app
