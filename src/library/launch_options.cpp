#include "launch_options.hpp"

#include <algorithm>
#include <cctype>

#include "shell_word.hpp"

namespace opensu::library {
namespace {

constexpr std::string_view commandWord = "%command%";

/// Whether `word` sets a variable: `NAME=value`, the name of letters, digits and `_`.
bool setsVariable(std::string_view word) {
    const std::size_t equals = word.find('=');
    if (equals == std::string_view::npos || equals == 0 ||
        std::isdigit(static_cast<unsigned char>(word.front())) != 0) {
        return false;
    }
    return std::ranges::all_of(word.substr(0, equals), [](unsigned char letter) {
        return std::isalnum(letter) != 0 || letter == '_';
    });
}

/// `route` as it is kept: a store's number for it alone could come to mean another.
std::string keptAs(const StartRoute& route) {
    std::string kept;
    for (const std::string& word : route.pick) {
        kept += word + ' ';
    }
    return kept + route.label;
}

} // namespace

std::optional<LaunchOptions> readLaunchOptions(std::string_view text, std::string& refusal) {
    std::vector<std::string> words = shellWords(text);
    if (words.empty() && text.find_first_not_of(" \t") != std::string_view::npos) {
        refusal = "a quote is left open";
        return std::nullopt;
    }
    LaunchOptions options;
    const auto command = std::ranges::find(words, commandWord);
    if (command == words.end()) {
        options.arguments = std::move(words);
        return options;
    }
    const auto program = std::find_if_not(words.begin(), command, setsVariable);
    if (program != command) {
        refusal = "only NAME=value can stand before %command%, not " + *program;
        return std::nullopt;
    }
    options.environment.assign(words.begin(), command);
    options.arguments.assign(command + 1, words.end());
    return options;
}

bool takesLaunchOptions(const Game& game) {
    const bool own = game.source == Source::Own && !game.file.empty();
    return game.installed && (own || game.source.info().store);
}

std::string launchOptionsOf(const settings::SettingLayers& layers, const Game& game) {
    const std::string* kept =
        layers.at(settings::Layer{settings::Layer::Kind::Game, game.id}, launchOptionsKey);
    return kept == nullptr ? std::string{} : *kept;
}

std::optional<std::string> keepLaunchOptions(settings::SettingLayers& layers, const Game& game,
                                             std::string_view text) {
    std::string refusal;
    const std::optional<LaunchOptions> options = readLaunchOptions(text, refusal);
    if (!options) {
        return refusal;
    }
    const settings::Layer layer{settings::Layer::Kind::Game, game.id};
    if (*options == LaunchOptions{}) {
        layers.clear(layer, launchOptionsKey);
    } else {
        layers.set(layer, launchOptionsKey, std::string{text});
    }
    return std::nullopt;
}

void addLaunchOptions(const LaunchOptions& options, Game& game) {
    LaunchSpec& launch = game.launch;
    launch.environment.insert(launch.environment.end(), options.environment.begin(),
                              options.environment.end());
    if (options.arguments.empty()) {
        return;
    }
    // fumarole takes what follows `--` as the game's own.
    if (game.fromFumarole && std::ranges::find(launch.args, "--") == launch.args.end()) {
        launch.args.emplace_back("--");
    }
    launch.args.insert(launch.args.end(), options.arguments.begin(), options.arguments.end());
}

void startBy(const StartRoute& route, Game& game) {
    std::vector<std::string>& args = game.launch.args;
    const auto flags = std::ranges::find_if(args, [](const std::string& word) {
        return word.starts_with("--");
    });
    args.insert(flags, route.pick.begin(), route.pick.end());
}

const StartRoute* routeKept(const settings::SettingLayers& layers, const Game& game) {
    const std::string* kept =
        layers.at(settings::Layer{settings::Layer::Kind::Game, game.id}, startsByKey);
    if (kept == nullptr) {
        return nullptr;
    }
    const auto found = std::ranges::find(game.routes, *kept, keptAs);
    return found == game.routes.end() ? nullptr : &*found;
}

void keepRoute(settings::SettingLayers& layers, const Game& game, const StartRoute* route) {
    const settings::Layer layer{settings::Layer::Kind::Game, game.id};
    if (route == nullptr) {
        layers.clear(layer, startsByKey);
    } else {
        layers.set(layer, startsByKey, keptAs(*route));
    }
}

} // namespace opensu::library
