#include "game_builds.hpp"

#include <algorithm>
#include <utility>

#include "store_builds.hpp"

namespace opensu::library {
namespace {

constexpr std::string_view windowsMark{"@windows"};

std::string marked(const std::string& id, const Game& game) {
    return hasTwoBuilds(game) && buildOf(game) == StoreBuild::Windows
               ? id + std::string{windowsMark}
               : id;
}

} // namespace

BuildInstall takeInstall(Game& game) {
    return BuildInstall{.installFolder = std::move(game.installFolder),
                        .windowsInstall = game.windowsInstall,
                        .fromFumarole = game.fromFumarole,
                        .updateAvailable = game.updateAvailable,
                        .cloudSaves = game.cloudSaves,
                        .processHint = std::move(game.processHint),
                        .launch = std::move(game.launch),
                        .routes = std::move(game.routes)};
}

void startFrom(Game& game, BuildInstall install) {
    game.installed = true;
    game.installFolder = std::move(install.installFolder);
    game.windowsInstall = install.windowsInstall;
    game.fromFumarole = install.fromFumarole;
    game.updateAvailable = install.updateAvailable;
    game.cloudSaves = install.cloudSaves;
    game.processHint = std::move(install.processHint);
    game.launch = std::move(install.launch);
    game.routes = std::move(install.routes);
}

void swapBuilds(Game& game) {
    if (!game.otherBuild) {
        return;
    }
    BuildInstall lead = std::move(*game.otherBuild);
    game.otherBuild = takeInstall(game);
    startFrom(game, std::move(lead));
}

void applyBuildPicks(std::vector<Game>& games, const std::set<std::string>& windows,
                     const std::set<std::string>& throughFumarole) {
    for (Game& game : games) {
        const bool besideSteams =
            game.otherBuild && game.fromFumarole != game.otherBuild->fromFumarole;
        game.windowsFirst =
            windows.contains(game.id) || (besideSteams && throughFumarole.contains(game.id));
        if (game.otherBuild && game.windowsInstall != game.windowsFirst) {
            swapBuilds(game);
        }
    }
}

bool hasTwoBuilds(const Game& game) {
    return game.build || game.otherBuild || choosesBuild(game);
}

StoreBuild buildOf(const Game& game) {
    if (game.build) {
        return *game.build;
    }
    const bool windows = game.installed ? game.windowsInstall : game.windowsFirst;
    return windows ? StoreBuild::Windows : StoreBuild::Own;
}

std::string systemOf(const Game& game) {
    return buildOf(game) == StoreBuild::Windows ? "Windows" : std::string{ownSystemName};
}

std::vector<Game> buildsOf(const Game& game) {
    if (game.build || !hasTwoBuilds(game)) {
        return {game};
    }
    Game lead = game;
    lead.build = buildOf(game);
    lead.otherBuild.reset();
    Game other = lead;
    other.build = lead.build == StoreBuild::Own ? StoreBuild::Windows : StoreBuild::Own;
    other.steamAndFumarole = false;
    if (game.otherBuild) {
        startFrom(other, *game.otherBuild);
    } else {
        // Steam's client installs only this OS's own build where fumarole installs both.
        startFrom(other, BuildInstall{.fromFumarole = game.fromFumarole ||
                                                      (game.source == Source::Steam &&
                                                       other.build == StoreBuild::Windows)});
        other.installed = false;
    }
    return {std::move(lead), std::move(other)};
}

std::vector<Game> updatable(const std::vector<Game>& games) {
    std::vector<Game> found;
    for (const Game& game : games) {
        if (game.installed && game.source != Source::Rom) {
            std::ranges::copy_if(buildsOf(game), std::back_inserter(found), &Game::updateAvailable);
        }
    }
    return found;
}

std::string buildKey(const Game& game) {
    return marked(game.id, game);
}

std::string buildSourceId(const Game& game) {
    return marked(game.sourceId, game);
}

std::string gameOfKey(std::string_view key) {
    if (key.ends_with(windowsMark)) {
        key.remove_suffix(windowsMark.size());
    }
    return std::string{key};
}

Game buildNamed(const Game& game, std::string_view key) {
    const std::vector<Game> builds = buildsOf(game);
    const auto found = std::ranges::find_if(builds, [key](const Game& build) {
        return buildKey(build) == key;
    });
    return found == builds.end() ? game : *found;
}

std::string buildTitle(const Game& game) {
    return hasTwoBuilds(game) ? game.title + " (" + systemOf(game) + ")" : game.title;
}

} // namespace opensu::library
