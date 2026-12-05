// stage_keymap — the key map a Gamescope stage gives its clients (its seat keyboard's XKB map, the
// one Xwayland types with), read over Wayland: which evdev key, with Shift or not, types a keysym.
#pragma once

#include <cstdint>
#include <optional>
#include <string>

#include "reconnecting.hpp"

namespace paintedwall::session {

/// An evdev key and whether Shift is held over it.
struct KeyStroke {
    std::uint32_t key{};
    bool shifted{};

    bool operator==(const KeyStroke&) const = default;
};

class StageKeymap {
  public:
    /// Connects to the Gamescope Wayland display `display` and reads its key map. Throws
    /// std::runtime_error when it cannot, or the stage sends no XKB map.
    explicit StageKeymap(const std::string& display);
    ~StageKeymap();
    StageKeymap(const StageKeymap&) = delete;
    StageKeymap& operator=(const StageKeymap&) = delete;
    StageKeymap(StageKeymap&&) = delete;
    StageKeymap& operator=(StageKeymap&&) = delete;

    /// The key that types `keysym` on the map's first layout, at its first or Shift level.
    [[nodiscard]] std::optional<KeyStroke> strokeFor(std::uint32_t keysym);

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace paintedwall::session
