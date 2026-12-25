// stage_text — text typed into a Gamescope stage's focused window as its input method, for the
// characters no key of the stage's map types: Gamescope gives the window a key map of its own for
// them and puts the stage's back when `mapLasts` has passed.
#pragma once

#include <chrono>
#include <string>

#include "reconnecting.hpp"

namespace opensu::session {

class StageText {
  public:
    /// How long the map of the last text stays in; a key pressed meanwhile may be read with it.
    static constexpr std::chrono::milliseconds mapLasts{150};

    /// Connects to the Gamescope `display`; throws std::runtime_error when it cannot or the
    /// stage takes no input method.
    explicit StageText(const display::GameDisplaySource& display);
    ~StageText();
    StageText(const StageText&) = delete;
    StageText& operator=(const StageText&) = delete;
    StageText(StageText&&) = delete;
    StageText& operator=(StageText&&) = delete;

    /// Types the UTF-8 `text`; false when the stage is away or has another input method.
    bool type(const std::string& text);

  private:
    struct Connection;
    Reconnecting<Connection> connection_;
};

} // namespace opensu::session
