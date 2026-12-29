#include "online_achievements.hpp"

#include <algorithm>
#include <exception>
#include <utility>
#include <vector>

#include "achievements/achievement_file.hpp"
#include "build_version.hpp"
#include "library/gog_achievements.hpp"
#include "lucent/log.h"

namespace opensu::app {

OnlineAchievements::OnlineAchievements(Setup setup)
    : setup_{std::move(setup)}, worker_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

OnlineAchievements::~OnlineAchievements() = default;

std::shared_ptr<const plugin::program::Client>
OnlineAchievements::pluginFor(library::Source source) const {
    std::shared_ptr<const plugin::program::Client> plugin =
        source.info().plugin && setup_.pluginOf ? setup_.pluginOf(source) : nullptr;
    return plugin != nullptr && plugin->can("achievements") ? plugin : nullptr;
}

bool OnlineAchievements::serves(const library::Game& game) const {
    return game.installed && !game.sourceId.empty() &&
           (game.source == library::Source::Gog || game.source == library::Source::Epic ||
            pluginFor(game.source) != nullptr);
}

std::filesystem::path OnlineAchievements::fileOf(const library::Game& game) const {
    return setup_.folder / (std::string{library::key(game.source)} + "-" + game.sourceId + ".json");
}

void OnlineAchievements::ask(const library::Game& game, Clock::duration age,
                             Clock::time_point now) {
    post(game.id, {.game = game, .file = fileOf(game), .plugin = pluginFor(game.source)}, age, now);
}

void OnlineAchievements::askRom(const library::Game& game, const std::filesystem::path& file,
                                Clock::duration age, Clock::time_point now) {
    // Another sign-in's answer is another one: it is not held back by the last.
    if (const auto login = setup_.retroLogin()) {
        post(game.id + "\n" + login->user, {.game = game, .file = file}, age, now);
    }
}

void OnlineAchievements::post(std::string key, Wanted wanted, Clock::duration age,
                              Clock::time_point now) {
    const auto [last, first] = asked_.try_emplace(std::move(key), now);
    if (!first && now - last->second < age) {
        return;
    }
    last->second = now;
    {
        const std::scoped_lock lock{mutex_};
        queue_.push_back(std::move(wanted));
    }
    wake_.notify_all();
}

void OnlineAchievements::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        Wanted wanted;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            wanted = std::move(queue_.front());
            queue_.pop_front();
        }
        try {
            fetch(stop, wanted);
        } catch (const library::RequestStopped&) {
            return;
        } catch (const std::exception& failed) {
            lucent::info("achievements", "{}: {}", wanted.game.title, failed.what());
        }
    }
}

std::vector<achievements::Achievement> OnlineAchievements::askRetro(const std::stop_token& stop,
                                                                    const Wanted& wanted) const {
    const auto login = setup_.retroLogin();
    if (!login) {
        return {};
    }
    std::vector<achievements::Achievement> list = library::retro_achievements::askAchievements(
        stop, web_, {.client = "openSU/" + std::string{buildVersion}, .server = setup_.retroServer},
        *login, wanted.game.sourceId, wanted.game.file);
    const std::vector<achievements::Achievement> kept = achievements::readAchievements(wanted.file);
    for (achievements::Achievement& one : list) {
        if (one.unlocked != 0) {
            continue;
        }
        const auto before = std::ranges::find(kept, one.id, &achievements::Achievement::id);
        if (before != kept.end() && before->unlocked) {
            one.unlocked = before->unlocked;
        }
    }
    return list;
}

void OnlineAchievements::fetch(const std::stop_token& stop, const Wanted& wanted) {
    const library::Game& game = wanted.game;
    std::vector<achievements::Achievement> list;
    if (game.source == library::Source::Rom) {
        list = askRetro(stop, wanted);
        if (list.empty()) {
            lucent::info("achievements", "RetroAchievements lists none for {}", game.title);
            return;
        }
    } else if (wanted.plugin != nullptr) {
        try {
            list = wanted.plugin->achievements(game.sourceId, [&stop] {
                return stop.stop_requested();
            });
        } catch (const plugin::program::Cancelled&) {
            throw library::RequestStopped{};
        }
    } else if (game.source == library::Source::Epic) {
        library::epic::AchievementHost host = setup_.epic;
        host.client = "openSU/" + std::string{buildVersion};
        list = library::epic::askAchievements(stop, web_, host, game.sourceId);
    } else {
        const library::gog::Auth auth{library::gog::TokenStore::under(setup_.dataDir), setup_.gog,
                                      web_};
        list = library::gog::askAchievements(stop, web_, auth, game.sourceId);
    }
    std::string error;
    if (!achievements::writeAchievements(wanted.file, list, error)) {
        lucent::warn("achievements", "{}: {}", wanted.file.string(), error);
        return;
    }
    ++written_;
    lucent::info("achievements", "{}: {} of {} unlocked", game.title,
                 std::ranges::count_if(list,
                                       [](const achievements::Achievement& one) {
                                           return one.unlocked.has_value();
                                       }),
                 list.size());
}

} // namespace opensu::app
