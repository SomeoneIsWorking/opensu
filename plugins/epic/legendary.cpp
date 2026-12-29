#include "legendary.hpp"

#include <algorithm>
#include <chrono>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "clock/iso_time.hpp"
#include "content/folder_fill.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/log.h"
#include "manifest.hpp"

namespace opensu::epic {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

/// `name` as legendary writes a file name: without what Windows refuses in one.
std::string fileName(std::string name) {
    std::erase_if(name, [](char c) {
        return std::string_view{"<>:\"/\\|?*"}.find(c) != std::string_view::npos;
    });
    return name;
}

} // namespace

struct LegendaryGames::Game {
    Installed install;
    std::string platform;
    std::string manifest;
    bool addOn{false};
};

std::map<std::string, LegendaryGames::Game> LegendaryGames::all() const {
    std::map<std::string, Game> games;
    std::string unread;
    const json document = json::parse(
        fileio::readWhole(config_ / "installed.json", unread).value_or(""), nullptr, false);
    if (!document.is_object()) {
        return games;
    }
    for (const auto& [app, entry] : document.items()) {
        if (!entry.is_object()) {
            continue;
        }
        Game game{.install = {.title = textAt(entry, "title"),
                              .build = textAt(entry, "version"),
                              .folder = textAt(entry, "install_path"),
                              .program = textAt(entry, "executable"),
                              .arguments = textAt(entry, "launch_parameters")},
                  .platform = textAt(entry, "platform"),
                  .manifest = textAt(entry, "manifest_path"),
                  .addOn = entry.value("is_dlc", false)};
        std::ranges::replace(game.install.program, '\\', '/');
        game.install.windows = game.platform != "Mac";
        if (!game.install.folder.empty()) {
            games.emplace(app, std::move(game));
        }
    }
    return games;
}

std::optional<Session::Other> LegendaryGames::signIn() const {
    std::string unread;
    const json document =
        json::parse(fileio::readWhole(config_ / "user.json", unread).value_or(""), nullptr, false);
    if (!document.is_object()) {
        return std::nullopt;
    }
    const auto lasts = [&document](const char* until) {
        // Long enough to be used right away.
        constexpr std::chrono::minutes margin{5};
        return std::chrono::system_clock::time_point{
                   std::chrono::seconds{clock::parseIsoTime(textAt(document, until)).value_or(0)}} >
               std::chrono::system_clock::now() + margin;
    };
    Session::Other found{.name = textAt(document, "displayName"),
                         .access =
                             lasts("expires_at") ? textAt(document, "access_token") : std::string{},
                         .refresh = textAt(document, "refresh_token")};
    return found.refresh.empty() || !lasts("refresh_expires_at") ? std::nullopt
                                                                 : std::optional{std::move(found)};
}

std::optional<std::string> LegendaryGames::manifestOf(const std::string& app,
                                                      const Game& game) const {
    const fs::path folder = config_ / "manifests";
    std::vector<fs::path> places{
        folder / (fileName(app + "_" + game.platform + "_" + game.install.build) + ".manifest"),
        folder / (fileName(app + "_" + game.install.build) + ".manifest")};
    if (!game.manifest.empty()) {
        places.emplace_back(game.manifest);
    }
    for (const fs::path& place : places) {
        std::string unread;
        if (std::optional<std::string> bytes = fileio::readWhole(place, unread)) {
            return bytes;
        }
    }
    return std::nullopt;
}

void LegendaryGames::noteFiles(const std::string& app, const Game& game,
                               const Installs& installs) const {
    try {
        if (const std::optional<std::string> bytes = manifestOf(app, game)) {
            content::note(readManifest(*bytes).build, installs.filesOf(app));
        }
    } catch (const std::runtime_error& error) {
        // Without it Epic is asked for the list when it is needed.
        lucent::warn("epic", "legendary's list of {}'s files is of no use: {}", app, error.what());
    }
}

void LegendaryGames::handOver(const Installs& installs) const {
    const std::map<std::string, Game> games = all();
    for (const auto& [app, game] : games) {
        // One uninstalled since may have left its folder, with saves in it, and is not there again.
        std::error_code ec;
        if (game.addOn || installs.find(app) || game.install.program.empty() ||
            !fs::is_regular_file(game.install.folder / game.install.program, ec)) {
            continue;
        }
        Installed taken = game.install;
        noteFiles(app, game, installs);
        for (const auto& [other, addOn] : games) {
            if (addOn.addOn && addOn.install.folder == taken.folder) {
                noteFiles(other, addOn, installs);
                taken.addOns.emplace(other, addOn.install.build);
            }
        }
        installs.keep(app, taken);
        lucent::info("epic", "{} is taken over from legendary in {}", app, taken.folder.string());
    }
}

} // namespace opensu::epic
