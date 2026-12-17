#include "game_mouse.hpp"

#include "session/ei_input.hpp"

namespace opensu::app {
namespace {

/// The client name the gyro mouse goes to Gamescope's input emulation as.
constexpr const char* mouseClient = "opensu-gyro-mouse";

class StageGameMouse final : public GameMouse {
  public:
    explicit StageGameMouse(const display::GameDisplay& stage)
        : input_{stage.eiSocket, mouseClient} {
    }

    void nudge(int dx, int dy) override {
        input_.nudge(dx, dy);
        input_.flush();
    }

  private:
    session::EiInput input_;
};

} // namespace

bool movesGameMouse(bool onGamescope) noexcept {
    return onGamescope;
}

std::unique_ptr<GameMouse> openGameMouse(const display::GameDisplay& stage) {
    return std::make_unique<StageGameMouse>(stage);
}

} // namespace opensu::app
