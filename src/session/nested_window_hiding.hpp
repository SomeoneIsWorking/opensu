// nested_window_hiding — asks Painted Wall's Gamescope fork to keep its window on the desktop
// unmapped through GAMESCOPE_NESTED_HIDDEN (CARDINAL 0/1) on the root. Gamescope goes on
// compositing, so games still run and remote play still streams; only the desktop window goes.
#pragma once

#include "root_properties.hpp"

namespace paintedwall::session {

class NestedWindowHiding {
  public:
    /// Opens a connection to the X display Painted Wall's window lives on.
    /// Throws std::runtime_error when the display cannot be opened.
    /// On the nested Gamescope of X display `display`, Painted Wall's own.
    explicit NestedWindowHiding(const std::string& display);

    void hide(bool hides);

  private:
    RootProperties root_;
};

} // namespace paintedwall::session
