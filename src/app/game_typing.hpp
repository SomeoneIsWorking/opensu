// game_typing — the on-screen keyboard's way into the game in front, where Painted Wall has no
// field of its own: each character, Backspace, Return and the caret keys go straight to the game's
// window, which keeps the text. Inside Gamescope on Linux they are keys of Gamescope's input
// emulation (`session::EiInput`) found on the stage's own key map (`session::StageKeymap`), which
// Gamescope gives the window it focused while the overlay leaves it the keyboard
// (`display::OverlayMode::Typing`). On macOS they are `key` messages to a Wine game embedded in
// Painted Wall's window, through the same `EmbedSocket` its keyboard goes through
// (`game_typing_layer_host.cpp`). Elsewhere there is none (`game_typing_none.cpp`), so the
// keyboard types only into Painted Wall's own fields.
#pragma once

#include <memory>
#include <string>
#include <string_view>

#include "display/game_display.hpp"

namespace paintedwall::app {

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
    /// The character before the game's caret goes.
    virtual void erase() = 0;
    /// Return: the game takes the line.
    virtual void enter() = 0;
    /// Moves the game's caret a character left or right.
    virtual void caret(bool left) = 0;
};

class EmbedSocket;

/// Whether Painted Wall can type into the game in front here: on the Gamescope stage on Linux, into
/// a game embedded through `embed` on macOS.
[[nodiscard]] bool typesIntoGames(bool onGamescope, const EmbedSocket& embed) noexcept;
/// Typing into the games on the Gamescope stage `stage`, or the game embedded through `embed`;
/// throws std::runtime_error saying why it cannot.
[[nodiscard]] std::unique_ptr<GameTyping> openGameTyping(const display::GameDisplay& stage,
                                                         EmbedSocket& embed);

} // namespace paintedwall::app
