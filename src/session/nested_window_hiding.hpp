// nested_window_hiding — asks openSU's Gamescope fork to keep its window on the desktop unmapped
// through GAMESCOPE_NESTED_HIDDEN (CARDINAL 0/1) on the root. Gamescope goes on compositing,
// so games still run and remote play still streams; only the desktop window goes.
#pragma once

#include "root_properties.hpp"

namespace opensu::session {

class NestedWindowHiding {
  public:
    /// Opens a connection to the X display opensu's window lives on.
    /// Throws std::runtime_error when the display cannot be opened.
    NestedWindowHiding();

    void hide(bool hides);

  private:
    RootProperties root_;
};

} // namespace opensu::session
