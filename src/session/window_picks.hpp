// window_picks — which of a game's windows the player chose to have in front, for each game here.
//
// A pick holds until its window closes. While a window the game opened after the pick shows, the
// pick steps aside, so a dialog is never behind it, and holds again once that window closes.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "launch/process_id.hpp"
#include "window_focus.hpp"

namespace opensu::session {

class WindowPicks {
  public:
    /// The processes of the game asked about.
    using Owners = std::function<std::vector<launch::ProcessId>()>;

    /// `window` of `game` is chosen while `shown` are the stage's windows, in place of the game's
    /// earlier pick.
    void pick(std::string_view game, std::uint64_t window,
              const std::vector<FocusableWindow>& shown);
    /// The window chosen for `game` when it is to be in front now; `shown` are the stage's windows.
    /// Every pick whose window closed is dropped. `owners` is asked only when a window is new.
    [[nodiscard]] std::optional<std::uint64_t>
    held(std::string_view game, const std::vector<FocusableWindow>& shown, const Owners& owners);
    /// No game has a pick.
    [[nodiscard]] bool empty() const noexcept {
        return picks_.empty();
    }

  private:
    struct Pick {
        std::string game;
        std::uint64_t window{};
        /// The windows there at the pick, and later ones of other programs.
        std::vector<std::uint64_t> known;
        /// The game's windows opened since the pick.
        std::vector<std::uint64_t> opened;
    };

    std::vector<Pick> picks_;
};

} // namespace opensu::session
