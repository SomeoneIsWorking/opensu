#include "route_question.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdint>
#include <string_view>
#include <vector>

#include "library/launch_options.hpp"
#include "lucent/log.h"

namespace opensu::app {
namespace {

enum class Mods : std::uint8_t { Unsaid, With, Without };

/// What a store's name for a way to start says of mods: "Play With Mods", "No mods", "Play".
Mods modsIn(std::string_view label) {
    constexpr std::array<std::string_view, 5> with{"mod", "mods", "modded", "modding", "workshop"};
    constexpr std::array<std::string_view, 5> negations{"without", "no", "non", "disable",
                                                        "disabled"};
    constexpr std::array<std::string_view, 2> without{"unmodded", "vanilla"};
    bool named = false;
    bool negated = false;
    std::string word;
    const auto take = [&] {
        named = named || std::ranges::find(with, word) != with.end();
        negated = negated || std::ranges::find(negations, word) != negations.end();
        if (std::ranges::find(without, word) != without.end()) {
            named = true;
            negated = true;
        }
        word.clear();
    };
    for (const char letter : label) {
        const auto byte = static_cast<unsigned char>(letter);
        if (std::isalnum(byte) != 0) {
            word += static_cast<char>(std::tolower(byte));
        } else {
            take();
        }
    }
    take();
    if (!named) {
        return Mods::Unsaid;
    }
    return negated ? Mods::Without : Mods::With;
}

/// The way `answer` picks, or null.
const library::StartRoute* picked(const library::Game& game, const std::string& answer) {
    for (std::size_t route = 0; route < game.routes.size(); ++route) {
        if (answer == std::to_string(route)) {
            return &game.routes[route];
        }
    }
    return nullptr;
}

} // namespace

launch::SteamLaunchQuestion routeQuestion(const library::Game& game) {
    launch::SteamLaunchQuestion question{.request = "route",
                                         .text = "How should " + game.title + " start?"};
    for (std::size_t route = 0; route < game.routes.size(); ++route) {
        question.answers.push_back(
            {.label = game.routes[route].label, .value = std::to_string(route)});
    }
    return question;
}

bool playsMods(const library::Game& game, const std::string& answer) {
    const library::StartRoute* route = picked(game, answer);
    if (route == nullptr) {
        return true;
    }
    const Mods said = modsIn(route->label);
    const bool named = std::ranges::any_of(game.routes, [](const library::StartRoute& other) {
        return modsIn(other.label) == Mods::With;
    });
    return named ? said == Mods::With : said != Mods::Without;
}

void startAsAnswered(const std::string& answer, library::Game& game) {
    if (const library::StartRoute* route = picked(game, answer)) {
        lucent::info("launch", "{} starts by {}", game.title, route->label);
        library::startBy(*route, game);
    }
    game.routes.clear();
}

} // namespace opensu::app
