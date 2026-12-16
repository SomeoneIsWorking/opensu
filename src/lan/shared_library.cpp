#include "shared_library.hpp"

#include <chrono>
#include <span>
#include <system_error>

#include "library/match_pick.hpp"
#include "library/titles.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

/// A token for `game`'s picture `file` as it is on disk now; empty when there is none.
std::string pictureToken(const library::Game& game, const fs::path& file) {
    std::error_code ec;
    if (file.empty() || !fs::is_regular_file(file, ec)) {
        return {};
    }
    const std::uintmax_t size = fs::file_size(file, ec);
    // libc++'s file clock counts in a 128-bit type, which std::to_string does not take.
    const auto written = std::chrono::duration_cast<std::chrono::nanoseconds>(
                             fs::last_write_time(file, ec).time_since_epoch())
                             .count();
    if (ec) {
        return {};
    }
    const secrets::crypto::Bytes digest =
        secrets::crypto::sha256(game.id + "\n" + file.string() + "\n" + std::to_string(size) +
                                "\n" + std::to_string(written));
    return secrets::hexText(std::span{digest}.first(wire::coverTokenBytes));
}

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
                               .cover = pictureToken(game, game.artwork),
                               .icon = sendsAsPicture(game.icon) ? pictureToken(game, game.icon)
                                                                 : std::string{},
                               .match = library::matchTargetOf(game),
                               .platform = library::versionPlatform(game),
                               .source = library::key(game.source),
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

void SharedLibrary::playing(std::string id, std::vector<std::string> profiles) {
    const std::lock_guard lock{mutex_};
    if (id != playingId_) {
        playingSince_ = id.empty() ? 0
                                   : std::chrono::duration_cast<std::chrono::seconds>(
                                         std::chrono::system_clock::now().time_since_epoch())
                                         .count();
    }
    playingId_ = std::move(id);
    playingAs_ = std::move(profiles);
}

wire::Listing SharedLibrary::listing() const {
    const std::lock_guard lock{mutex_};
    wire::Listing listing{.games = games_, .hosting = hosting_, .home = home_};
    for (wire::ListedGame& game : listing.games) {
        if (game.id == playingId_) {
            game.playingAs = playingAs_;
            game.since = playingSince_;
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
