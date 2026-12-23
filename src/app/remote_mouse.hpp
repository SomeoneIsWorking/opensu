// remote_mouse — the mouse of the host's game as the guest's pads move it (`PadMouse`): it goes
// with the rest of the player's controls (`RemoteInput`), which the host puts into its Gamescope.
#pragma once

#include <functional>
#include <utility>

#include "game_mouse.hpp"
#include "remote_input.hpp"

namespace opensu::app {

class RemoteMouse final : public GameMouse {
  public:
    /// `hidden` says whether the host's game hides its cursor; `input` outlives this.
    RemoteMouse(RemoteInput& input, std::function<bool()> hidden)
        : input_{input}, hidden_{std::move(hidden)} {
    }

    void nudge(int dx, int dy) override {
        input_.nudge(dx, dy);
    }
    void point(double x, double y) override {
        input_.point(x, y);
    }
    void press(input::MouseButton button, bool down) override {
        input_.press(button, down);
    }
    void turn(int notches) override {
        input_.turn(notches);
    }
    bool ready() override {
        return true;
    }
    bool hidesCursor() override {
        return hidden_();
    }

  private:
    RemoteInput& input_;
    std::function<bool()> hidden_;
};

} // namespace opensu::app
