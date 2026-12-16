#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

#include "lucent/log.h"
#include "session/gamescope_windows.hpp"
#include "session/root_properties.hpp"
#include "stage_front.hpp"

namespace opensu::app {
namespace {

constexpr std::string_view frontWindow = "GAMESCOPECTRL_BASELAYER_WINDOW";

class GamescopeStageFront final : public StageFront {
  public:
    explicit GamescopeStageFront(std::string display) : display_{std::move(display)} {
    }

    void want(Layer layer, std::vector<launch::ProcessId> pids) override {
        (layer == Layer::Browser ? browser_ : game_) = std::move(pids);
    }

    void service() override {
        const std::vector<launch::ProcessId>& leading = browser_.empty() ? game_ : browser_;
        // Outside Gamescope there is no stage whose front to set.
        if (display_.empty()) {
            return;
        }
        if (leading.empty()) {
            letGo();
            return;
        }
        try {
            if (!windows_) {
                windows_ = std::make_unique<session::GamescopeWindows>(display_);
                root_ =
                    std::make_unique<session::RootProperties>(display_, "put a window in front");
            }
        } catch (const std::runtime_error& refused) {
            lucent::warn("stage", "cannot put a window in front: {}", refused.what());
            browser_.clear();
            game_.clear();
            return;
        }
        const std::optional<std::uint64_t> window = windows_->xWindowOwnedBy(leading);
        if (window && window != front_) {
            front_ = window;
            root_->setCardinal(frontWindow, static_cast<std::uint32_t>(*window));
            root_->flush();
            lucent::info("stage", "in front: window {:#x}", *window);
        }
    }

  private:
    void letGo() {
        if (!front_) {
            return;
        }
        root_->setCardinals(frontWindow, {});
        root_->flush();
        front_.reset();
        lucent::info("stage", "nothing held in front");
    }

    std::string display_;
    std::vector<launch::ProcessId> game_;
    std::vector<launch::ProcessId> browser_;
    std::unique_ptr<session::GamescopeWindows> windows_;
    std::unique_ptr<session::RootProperties> root_;
    std::optional<std::uint64_t> front_;
};

} // namespace

std::unique_ptr<StageFront> openStageFront(const display::GameDisplay& stage) {
    return std::make_unique<GamescopeStageFront>(stage.waylandDisplay);
}

} // namespace opensu::app
