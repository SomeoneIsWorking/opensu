// game_left_empty — what a hosted game nobody plays any more does. One started for a guest is
// suspended with its last guest's seat kept, once that guest left or dropped; it closes when no
// seat is left, the player here having removed them. The player's own game is suspended once a
// device that had taken over its own seat left or dropped. A game that cannot be suspended closes
// when its last player left cleanly.
#pragma once

#include <cstddef>

namespace opensu::app {

class GameLeftEmpty {
  public:
    /// A guest is gone; `own` when it played the seat of the player here, `dropped` when it went
    /// quiet rather than left.
    void left(bool own, bool dropped) noexcept {
        ownSeatGone_ = ownSeatGone_ || own;
        ownSeatLeft_ = ownSeatLeft_ || (own && !dropped);
    }
    /// With `seats` kept and nobody playing, whether it is suspended; `forGuest` when it was
    /// started for one.
    [[nodiscard]] bool waits(bool forGuest, std::size_t seats) const noexcept {
        return forGuest ? seats > 0 : ownSeatGone_;
    }
    /// With `seats` kept and nobody playing, whether it closes; `cannotWait` when it cannot be
    /// suspended.
    [[nodiscard]] bool closes(bool forGuest, std::size_t seats, bool cannotWait) const noexcept {
        return seats == 0 && (forGuest || (cannotWait && ownSeatLeft_));
    }

  private:
    bool ownSeatGone_{false};
    bool ownSeatLeft_{false};
};

} // namespace opensu::app
