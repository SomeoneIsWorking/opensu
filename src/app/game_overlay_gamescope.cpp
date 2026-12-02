#include "game_overlay.hpp"
#include "session/game_keys.hpp"
#include "session/gamescope_overlay.hpp"

namespace paintedwall::app {
namespace {

class GamescopeGameOverlay final : public GameOverlay {
  public:
    explicit GamescopeGameOverlay(std::uint64_t window) : overlay_{window} {
    }

    [[nodiscard]] bool seesGame() const override {
        return true;
    }
    void enter() override {
        overlay_.enter();
    }
    void show(display::OverlayMode mode) override {
        overlay_.show(mode);
    }
    void leave() override {
        overlay_.leave();
    }
    void touchEdge(int pixels) override {
        overlay_.touchEdge(pixels);
    }
    std::vector<input::Action> gameKeys(const input::Shortcuts& shortcuts) override {
        return keys_.poll(shortcuts);
    }

  private:
    session::GamescopeOverlay overlay_;
    session::GameKeys keys_;
};

} // namespace

bool embedsGames() noexcept {
    return false;
}

std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& window, EmbedSocket& /*embed*/) {
    return std::make_unique<GamescopeGameOverlay>(window.x11Window());
}

} // namespace paintedwall::app
