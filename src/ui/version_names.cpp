#include "version_names.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <map>
#include <set>

#include "library/own_games.hpp"
#include "library/rom_titles.hpp"
#include "library/titles.hpp"

namespace opensu::ui {
namespace {

std::string with(const std::string& text, const std::string& more) {
    return more.empty() ? text : text + " \xC2\xB7 " + more;
}

/// The path `game`'s file is at; empty for a document URI, whose text is no name.
std::filesystem::path pathOf(const library::Game& game) {
    return game.file.string().starts_with("content:") ? std::filesystem::path{} : game.file;
}

/// What can tell two versions of one label apart, best first.
using Mark = std::string (*)(const library::Game&);
constexpr std::array<Mark, 3> marks{
    [](const library::Game& game) {
        const std::filesystem::path file = pathOf(game);
        return library::roms::dumpTags(file.empty() ? game.artworkKey : file.stem().string());
    },
    [](const library::Game& game) {
        return pathOf(game).filename().string();
    },
    [](const library::Game& game) {
        return pathOf(game).parent_path().filename().string();
    },
};

} // namespace

std::string versionLabel(const library::Game& game) {
    if (std::string program = library::own::programOf(game); !program.empty()) {
        return program;
    }
    const std::string platform = library::versionPlatform(game);
    if (game.source == library::Source::Remote) {
        return with(with("On " + game.hostName, platform), game.remote.option);
    }
    return game.source == library::Source::Rom ? with(platform, game.emulator) : platform;
}

std::vector<std::string> versionNames(const std::vector<library::Game>& versions) {
    std::vector<std::string> names;
    names.reserve(versions.size());
    std::map<std::string, std::vector<std::size_t>> sharing;
    for (const library::Game& version : versions) {
        names.push_back(versionLabel(version));
        sharing[names.back()].push_back(names.size() - 1);
    }
    for (const auto& [label, places] : sharing) {
        if (places.size() < 2) {
            continue;
        }
        const auto tellsApart = [&versions, &places](Mark mark) {
            std::set<std::string> told;
            return std::ranges::all_of(places, [&](std::size_t at) {
                return told.insert(mark(versions[at])).second;
            });
        };
        const auto mark = std::ranges::find_if(marks, tellsApart);
        if (mark == marks.end()) {
            continue;
        }
        for (const std::size_t at : places) {
            names[at] = with(label, (*mark)(versions[at]));
        }
    }
    return names;
}

} // namespace opensu::ui
