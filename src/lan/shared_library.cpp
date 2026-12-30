#include "shared_library.hpp"

#include <algorithm>
#include <chrono>

#include "library/match_pick.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "picture_token.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

/// Whether a guest can read `file` as a cover is read: PNG, JPEG or WebP.
bool sendsAsPicture(const fs::path& file) {
    const std::string extension = file.extension().string();
    return extension == ".png" || extension == ".jpg" || extension == ".jpeg" ||
           extension == ".webp";
}

} // namespace

namespace {

/// The emulators `game` can be launched with here, when it has a choice of them.
std::vector<std::string> optionsOf(const library::Game& game) {
    std::vector<std::string> options;
    if (game.source != library::Source::Rom) {
        return options;
    }
    for (const library::EmulatorOption& option : game.emulatorOptions) {
        if (option.installed && option.problem.empty()) {
            options.push_back(option.name);
        }
    }
    return options;
}

/// What launches `game` here by default, for its listing's `runner`; null for none.
const library::EmulatorOption* runnerOf(const library::Game& game) {
    return game.source == library::Source::Rom ? library::runningEmulator(game) : nullptr;
}

} // namespace

void SharedLibrary::share(const std::vector<library::Game>& games, std::string hosting,
                          const std::vector<std::string>& home) {
    std::vector<wire::ListedGame> listed;
    std::map<std::string, fs::path, std::less<>> covers;
    for (const library::Game& game : games) {
        // A shortcut whose file is gone has nothing to play or copy; a ROM without an emulator
        // here still has its file for a guest's own emulator.
        const bool gone = game.source == library::Source::Own && !game.unavailable.empty();
        if (!game.installed || gone || game.source == library::Source::Remote) {
            continue;
        }
        const library::EmulatorOption* runs = runnerOf(game);
        wire::ListedGame entry{.id = game.id,
                               .title = game.title,
                               .cover = pictureToken(game.id, game.artwork),
                               .icon = sendsAsPicture(game.icon) ? pictureToken(game.id, game.icon)
                                                                 : std::string{},
                               .match = library::matchTargetOf(game),
                               .platform = library::versionPlatform(game),
                               .source = library::key(game.source),
                               .versionOf = game.versionOf,
                               .label = game.portName,
                               .options = optionsOf(game),
                               .runner = runs == nullptr ? std::string{} : runs->name,
                               .runnerId = runs == nullptr ? std::string{} : runs->id,
                               .runnerBuiltIn = runs != nullptr && runs->builtIn};
        if (!entry.cover.empty()) {
            covers.emplace(entry.cover, game.artwork);
        }
        if (!entry.icon.empty()) {
            covers.emplace(entry.icon, game.icon);
        }
        listed.push_back(std::move(entry));
    }
    lucent::info("lan", "sharing {} installed games, {} covers and icons", listed.size(),
                 covers.size());
    const std::lock_guard lock{mutex_};
    std::vector<std::string> shown;
    for (const std::string& id : home) {
        if (std::ranges::find(listed, id, &wire::ListedGame::id) != listed.end()) {
            shown.push_back(id);
        }
    }
    games_ = std::move(listed);
    hosting_ = std::move(hosting);
    home_ = std::move(shown);
    covers_ = std::move(covers);
}

void SharedLibrary::playing(wire::OpenGames open) {
    const std::lock_guard lock{mutex_};
    std::erase_if(since_, [&open](const auto& started) {
        return !open.contains(started.first);
    });
    for (const auto& [id, seats] : open) {
        since_.try_emplace(id, std::chrono::duration_cast<std::chrono::seconds>(
                                   std::chrono::system_clock::now().time_since_epoch())
                                   .count());
    }
    open_ = std::move(open);
}

wire::Listing SharedLibrary::listing() const {
    const std::lock_guard lock{mutex_};
    wire::Listing listing{.games = games_, .hosting = hosting_, .home = home_};
    for (wire::ListedGame& game : listing.games) {
        if (const auto open = open_.find(game.id); open != open_.end()) {
            game.seats = open->second;
            game.since = since_.at(game.id);
        }
    }
    return listing;
}

std::optional<fs::path> SharedLibrary::cover(std::string_view token) const {
    const std::lock_guard lock{mutex_};
    const auto found = covers_.find(token);
    if (found == covers_.end()) {
        return std::nullopt;
    }
    return found->second;
}

} // namespace opensu::lan
