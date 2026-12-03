// edge_touch — whose a touch is while a game has the controls: one that goes down within the left
// edge's band (`ui::EdgeGuideChrome::band`, where a swipe starts and the button while it shows) is
// the shell's until it lifts, so the swipe and the button's tap reach the shell, not the game.
#pragma once

#include "shell_window.hpp"

namespace paintedwall::app {

class EdgeTouch {
  public:
    /// Whether `frame`'s pointer is the shell's, `band` pixels from the left edge being its.
    [[nodiscard]] bool shells(const PointerFrame& frame, float band) noexcept;

  private:
    /// A finger that went down in the band is still held.
    bool held_{false};
};

} // namespace paintedwall::app
