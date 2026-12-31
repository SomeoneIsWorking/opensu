#include "game_stages.hpp"

#include <optional>
#include <stdexcept>
#include <utility>

#include "gamescope_windows.hpp"
#include "lucent/log.h"

namespace opensu::session {
namespace {

/// A machine busy with something else takes this long to start one.
constexpr auto stageWait = std::chrono::seconds{60};
/// How often a wait for a stage looks whether its launch was cancelled.
constexpr auto stopLook = std::chrono::milliseconds{100};

} // namespace

class GameStages::Place final : public launch::GamePlace {
  public:
    Place(GameStages& stages, std::string id, GameStage::Options options)
        : stages_{stages}, id_{std::move(id)}, stage_{std::move(options)} {
    }
    ~Place() override {
        stages_.leave(id_);
    }
    Place(const Place&) = delete;
    Place& operator=(const Place&) = delete;
    Place(Place&&) = delete;
    Place& operator=(Place&&) = delete;

    /// Whether the stage came up before `stop`.
    bool wait(const std::stop_token& stop) {
        const auto until = std::chrono::steady_clock::now() + stageWait;
        while (!stop.stop_requested() && !stage_.gaveUp() &&
               std::chrono::steady_clock::now() < until) {
            if (stage_.waitForDisplay(stopLook)) {
                windows_ = std::make_unique<GamescopeWindows>(stage_.source());
                return true;
            }
        }
        return false;
    }
    [[nodiscard]] const GameStage& stage() const noexcept {
        return stage_;
    }
    [[nodiscard]] display::GameDisplaySource display() const override {
        return stage_.source();
    }
    [[nodiscard]] launch::GameWindows& windows() override {
        return *windows_;
    }

  private:
    GameStages& stages_;
    std::string id_;
    GameStage stage_;
    std::unique_ptr<GamescopeWindows> windows_;
};

GameStages::GameStages(GameStage::Options options)
    : options_{std::move(options)}, shared_{options_} {
}

bool GameStages::waitForShared(std::chrono::milliseconds wait) {
    return shared_.waitForDisplay(wait).has_value();
}

display::GameDisplaySource GameStages::shared() const {
    return shared_.source();
}

display::GameDisplaySource GameStages::front() const {
    return display::GameDisplaySource{[this] {
        const std::scoped_lock lock{mutex_};
        const auto own = own_.find(front_);
        return own == own_.end() ? shared_.display() : own->second->display();
    }};
}

void GameStages::show(const std::string& id) {
    const std::scoped_lock lock{mutex_};
    front_ = id;
}

void GameStages::startAt(const display::Output& output) {
    const std::scoped_lock lock{mutex_};
    options_.output = output;
}

std::unique_ptr<launch::GamePlace> GameStages::open(const std::string& id, std::string& failure,
                                                    const std::stop_token& stop) {
    GameStage::Options options = [this] {
        const std::scoped_lock lock{mutex_};
        GameStage::Options next = options_;
        next.name = std::to_string(++opened_);
        return next;
    }();
    // The game ends with its Gamescope, so there is nothing to start one again for.
    options.restarts.restarts = 0;
    auto place = std::make_unique<Place>(*this, id, std::move(options));
    try {
        if (!place->wait(stop)) {
            failure = stop.stop_requested() ? "" : "the game's stage did not come up";
            return nullptr;
        }
    } catch (const std::runtime_error& refused) {
        failure = refused.what();
        return nullptr;
    }
    const std::scoped_lock lock{mutex_};
    own_[id] = &place->stage();
    return place;
}

void GameStages::leave(const std::string& id) {
    const std::scoped_lock lock{mutex_};
    own_.erase(id);
}

} // namespace opensu::session
