#include "game_overlay.hpp"
#include "session/game_keys.hpp"

namespace paintedwall::app {
namespace {

/// The game runs on the stage and shows inside the window, which stays the one in front: what is
/// over the game is only what the shell draws.
class HostedGameOverlay final : public GameOverlay {
  public:
    [[nodiscard]] bool seesGame() const override {
        return true;
    }
    void enter() override {
    }
    void show(display::OverlayMode /*mode*/) override {
    }
    void leave() override {
    }
    std::vector<input::Action> gameKeys(const input::Shortcuts& shortcuts) override {
        return keys_.poll(shortcuts);
    }

  private:
    session::GameKeys keys_;
};

} // namespace

bool embedsGames() noexcept {
    return false;
}

std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& /*window*/, EmbedSocket& /*embed*/) {
    return std::make_unique<HostedGameOverlay>();
}

} // namespace paintedwall::app
