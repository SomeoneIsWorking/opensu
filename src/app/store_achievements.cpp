#include "store_achievements.hpp"

#include <exception>
#include <utility>
#include <vector>

#include "achievements/achievement_file.hpp"
#include "build_version.hpp"
#include "library/gog_achievements.hpp"
#include "lucent/log.h"

namespace opensu::app {

StoreAchievements::StoreAchievements(Setup setup)
    : setup_{std::move(setup)}, worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

StoreAchievements::~StoreAchievements() = default;

bool StoreAchievements::serves(const library::Game& game) {
    return game.installed && !game.sourceId.empty() &&
           (game.source == library::Source::Gog || game.source == library::Source::Epic);
}

std::filesystem::path StoreAchievements::fileOf(const library::Game& game) const {
    return setup_.folder / (std::string{library::key(game.source)} + "-" + game.sourceId + ".json");
}

void StoreAchievements::ask(const library::Game& game, Clock::duration age, Clock::time_point now) {
    const auto [last, first] = asked_.try_emplace(game.id, now);
    if (!first && now - last->second < age) {
        return;
    }
    last->second = now;
    {
        const std::scoped_lock lock{mutex_};
        queue_.push_back(game);
    }
    wake_.notify_all();
}

void StoreAchievements::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        library::Game game;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            game = std::move(queue_.front());
            queue_.pop_front();
        }
        try {
            fetch(stop, game);
        } catch (const library::RequestStopped&) {
            return;
        } catch (const std::exception& failed) {
            lucent::info("achievements", "{}: {}", game.title, failed.what());
        }
    }
}

void StoreAchievements::fetch(const std::stop_token& stop, const library::Game& game) const {
    std::vector<achievements::Achievement> list;
    if (game.source == library::Source::Epic) {
        library::epic::AchievementHost host = setup_.epic;
        host.client = "openSU/" + std::string{buildVersion};
        list = library::epic::askAchievements(stop, web_, host, game.sourceId);
    } else {
        const library::gog::Auth auth{library::gog::TokenStore::under(setup_.dataDir), setup_.gog,
                                      web_};
        list = library::gog::askAchievements(stop, web_, auth, game.sourceId);
    }
    const std::filesystem::path file = fileOf(game);
    std::string error;
    if (!achievements::writeAchievements(file, list, error)) {
        lucent::warn("achievements", "{}: {}", file.string(), error);
    }
}

} // namespace opensu::app
