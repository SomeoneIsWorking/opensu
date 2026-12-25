#include "game_overlay.hpp"

namespace opensu::app {
namespace {

/// The game runs on the stage and shows inside the window, which stays the one in front with the
/// keyboard: what is over the game is only what the shell draws, and the game's keys are the
/// window's.
class HostedGameOverlay final : public GameOverlay {
  public:
    explicit HostedGameOverlay(const ShellWindow& window) : window_{window} {
    }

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
        std::vector<input::Action> actions;
        for (const input::ActionEdge& edge : shortcuts.keyEdges(window_.keys(), held_)) {
            if (edge.pressed && input::worksInGame(edge.action)) {
                actions.push_back(edge.action);
            }
        }
        return actions;
    }

  private:
    const ShellWindow& window_;
    input::HeldKeys held_;
};

} // namespace

bool embedsGames() noexcept {
    return false;
}

std::function<bool()> windowsGamePicture() {
    return {};
}

std::filesystem::path windowsGameLog() {
    return {};
}

std::unique_ptr<GameOverlay> openGameOverlay(ShellWindow& window, EmbedSocket& /*embed*/) {
    return std::make_unique<HostedGameOverlay>(window);
}

} // namespace opensu::app
