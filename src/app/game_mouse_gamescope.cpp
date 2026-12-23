#include <chrono>
#include <stdexcept>

#include <linux/input-event-codes.h>

#include "game_mouse.hpp"
#include "lucent/log.h"
#include "session/ei_input.hpp"
#include "stream/game_window.hpp"

namespace opensu::app {
namespace {

unsigned evdevButton(input::MouseButton button) {
    switch (button) {
    case input::MouseButton::Left:
        return BTN_LEFT;
    case input::MouseButton::Right:
        return BTN_RIGHT;
    case input::MouseButton::Middle:
        return BTN_MIDDLE;
    case input::MouseButton::WheelUp:
    case input::MouseButton::WheelDown:
        break;
    }
    return BTN_LEFT;
}

class StageGameMouse final : public GameMouse {
  public:
    explicit StageGameMouse(const display::GameDisplay& stage)
        : input_{stage.eiSocket, session::EiInput::pictureClient} {
        try {
            window_ = std::make_unique<stream::GameWindow>(stage.waylandDisplay);
        } catch (const std::runtime_error& refused) {
            // Without the fork there is no picture to point across either: motion alone works.
            lucent::warn("pads", "the game's cursor cannot be read; its mouse gets motion only: {}",
                         refused.what());
        }
    }

    void nudge(int dx, int dy) override {
        input_.nudge(dx, dy);
        input_.flush();
    }

    void point(double x, double y) override {
        input_.move(x, y);
        input_.flush();
    }

    void press(input::MouseButton button, bool down) override {
        input_.button(evdevButton(button), down);
        input_.flush();
    }

    void turn(int notches) override {
        input_.wheel(notches);
        input_.flush();
    }

    bool ready() override {
        return input_.awaitReady(std::chrono::milliseconds{0});
    }

    bool hidesCursor() override {
        return window_ == nullptr || window_->hidesCursor();
    }

  private:
    session::EiInput input_;
    std::unique_ptr<stream::GameWindow> window_;
};

} // namespace

bool movesGameMouse(bool onGamescope) noexcept {
    return onGamescope;
}

std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplay& stage) {
    return std::make_unique<StageGameMouse>(stage);
}

} // namespace opensu::app
