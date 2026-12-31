// game_left_empty — whether a hosted game nobody plays any more closes. One started for a guest
// does once its last guest leaves. The player's own game does once its own seat was taken over by a
// device and that device left cleanly (its openSU closed, or Close game from the Guide), with no
// guest still in it. A guest that drops is held (`seatHold`) first, and is lost when it does not
// come back.
#pragma once

#include <cstddef>

namespace opensu::app {

class GameLeftEmpty {
  public:
    /// A guest left cleanly; `own` when it played the seat of the player here.
    void left(bool own) noexcept {
        ownSeatLeft_ = ownSeatLeft_ || own;
        lost_ = false;
    }
    /// A guest dropped and did not come back.
    void lost() noexcept {
        lost_ = true;
    }
    /// Whether the last one to go was lost, so nobody asked for the game to close.
    [[nodiscard]] bool wasLost() const noexcept {
        return lost_;
    }
    /// With `guests` still in it, whether the game closes; `forGuest` when it was started for one.
    [[nodiscard]] bool closes(bool forGuest, std::size_t guests) const noexcept {
        return guests == 0 && (forGuest || ownSeatLeft_);
    }

  private:
    bool ownSeatLeft_{false};
    bool lost_{false};
};

} // namespace opensu::app
