#include "version_names.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <filesystem>
#include <map>
#include <set>

#include "library/game_builds.hpp"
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

/// An added game's file may be what runs it ("uv"), so the name it was given goes before that.
std::string titleMark(const library::Game& game) {
    return game.source == library::Source::Own ? game.title : std::string{};
}

/// What can tell two versions of one label apart, best first.
using Mark = std::string (*)(const library::Game&);
constexpr std::array<Mark, 5> marks{
    [](const library::Game& game) {
        return game.versionOf.empty() ? std::string{} : game.developer;
    },
    [](const library::Game& game) {
        const std::filesystem::path file = pathOf(game);
        return library::roms::dumpTags(file.empty() ? game.artworkKey : file.stem().string());
    },
    titleMark,
    [](const library::Game& game) {
        return pathOf(game).filename().string();
    },
    [](const library::Game& game) {
        return pathOf(game).parent_path().filename().string();
    },
};

bool inWord(const std::string& text, std::size_t at) {
    const auto letter = [](char c) {
        const auto byte = static_cast<unsigned char>(c);
        return byte >= 0x80 || std::isalnum(byte) != 0;
    };
    return at > 0 && at < text.size() && letter(text[at - 1]) && letter(text[at]);
}

/// `titles` without the words they all start with, which a narrow row would cut them off after.
void keepWhatDiffers(std::vector<std::string>& titles) {
    std::size_t shared = titles.front().size();
    for (const std::string& title : titles) {
        const auto [here, there] = std::ranges::mismatch(titles.front(), title);
        shared = std::min(shared, static_cast<std::size_t>(here - titles.front().begin()));
    }
    while (std::ranges::any_of(titles, [&](const std::string& t) {
        return inWord(t, shared);
    })) {
        --shared;
    }
    for (std::string& title : titles) {
        const std::size_t from = title.find_first_not_of(" :-", shared);
        title = from == std::string::npos ? std::string{} : title.substr(from);
    }
}

/// Whether the versions of this device are the builds of one game and nothing else.
bool buildsOnly(const std::vector<library::Game>& versions) {
    const library::Game* first = nullptr;
    for (const library::Game& version : versions) {
        if (version.source == library::Source::Remote || offeredPort(version)) {
            continue;
        }
        if (first != nullptr && first->id != version.id) {
            return false;
        }
        first = &version;
    }
    return first != nullptr;
}

} // namespace

bool offeredPort(const library::Game& game) {
    return !game.installed && !game.versionOf.empty();
}

std::string versionVerb(const std::string& verb, const library::Game& game,
                        const std::string& name) {
    return library::hasTwoBuilds(game) && name == library::systemOf(game)
               ? verb + " " + name
               : verb + " (" + name + ")";
}

std::string versionLabel(const library::Game& game) {
    if (!game.portName.empty() && game.source != library::Source::Remote) {
        return game.portName;
    }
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
    const bool onlyBuilds = buildsOnly(versions);
    std::map<std::string, std::vector<std::size_t>> sharing;
    for (const library::Game& version : versions) {
        if (version.source == library::Source::Remote || !library::hasTwoBuilds(version)) {
            names.push_back(versionLabel(version));
        } else if (onlyBuilds) {
            names.push_back(library::systemOf(version));
        } else {
            names.push_back(with(versionLabel(version), library::systemOf(version)));
        }
        sharing[names.back()].push_back(names.size() - 1);
    }
    for (const auto& [label, places] : sharing) {
        if (places.size() < 2) {
            continue;
        }
        // Two versions under one port label: what each runs on goes before it.
        std::set<std::string> platforms;
        if (std::ranges::all_of(places, [&](std::size_t at) {
                const library::Game& version = versions[at];
                return !version.portName.empty() && version.source != library::Source::Remote &&
                       platforms.insert(library::versionPlatform(version)).second;
            })) {
            for (const std::size_t at : places) {
                names[at] = with(library::versionPlatform(versions[at]), label);
            }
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
        std::vector<std::string> told;
        for (const std::size_t at : places) {
            told.push_back((*mark)(versions[at]));
        }
        if (*mark == titleMark) {
            keepWhatDiffers(told);
        }
        for (std::size_t i = 0; i < places.size(); ++i) {
            names[places[i]] = with(label, told[i]);
        }
    }
    return names;
}

} // namespace opensu::ui
