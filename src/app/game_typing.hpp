// game_typing — the on-screen keyboard's way into the game in front, where openSU has no
// field of its own: each character and the keys that type none go straight to the game's
// window, which keeps the text. Inside Gamescope on Linux they are keys of Gamescope's input
// emulation (`session::EiInput`) found on the stage's own key map (`session::StageKeymap`), which
// Gamescope gives the window it focused while the overlay leaves it the keyboard
// (`display::OverlayMode::Typing`). On macOS they are `key` messages to a Wine game embedded in
// openSU's window, through the same `EmbedSocket` its keyboard goes through
// (`game_typing_layer_host.cpp`). On Android they are key events for the Windows game in the
// shell's window (`game_typing_android.cpp`). Elsewhere there is none (`game_typing_none.cpp`), so
// the keyboard types only into openSU's own fields.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include "display/game_display.hpp"

namespace opensu::app {

/// The keys that type no character: the one before the game's caret goes (Backspace), the game
/// takes the line (Enter), its caret or menu moves (the arrows).
enum class GameKey : std::uint8_t { Backspace, Enter, Escape, Tab, Left, Right, Up, Down };

class GameTyping {
  public:
    virtual ~GameTyping() = default;
    GameTyping() = default;
    GameTyping(const GameTyping&) = delete;
    GameTyping& operator=(const GameTyping&) = delete;
    GameTyping(GameTyping&&) = delete;
    GameTyping& operator=(GameTyping&&) = delete;

    /// Types `text`; false when a character of it has no key on the game's display, which is
    /// then left out.
    virtual bool type(std::string_view text) = 0;
    /// Presses and lets go of `key`.
    virtual void press(GameKey key) = 0;
};

class EmbedSocket;

/// Whether openSU can type into the game in front here: on the Gamescope stage on Linux, into
/// a game embedded through `embed` on macOS, a Windows game on Android.
[[nodiscard]] bool typesIntoGames(bool onGamescope, const EmbedSocket& embed) noexcept;
/// Typing into the games on the Gamescope stage `stage`, or the game embedded through `embed`;
/// throws std::runtime_error saying why it cannot.
[[nodiscard]] std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplaySource& stage,
                                                         EmbedSocket& embed);

} // namespace opensu::app
