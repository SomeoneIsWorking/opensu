#include "setup_windows.hpp"

#include <algorithm>
#include <cctype>
#include <format>
#include <fstream>
#include <iterator>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

namespace opensu::library {
namespace {

using nlohmann::json;

constexpr std::string_view listFile = "setup-windows.json";

/// The text `object` keeps under `key`; empty when it keeps none.
std::string textOf(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

/// Whether `a` and `b` name one program: Windows' file names do not tell letters' cases apart.
bool sameProgram(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, [](unsigned char left, unsigned char right) {
        return std::tolower(left) == std::tolower(right);
    });
}

} // namespace

std::optional<SetupWindows> SetupWindows::parse(std::string_view text, std::string& error) {
    const json root = json::parse(text, nullptr, false);
    const auto games = root.is_object() ? root.find("games") : root.end();
    if (games == root.end() || !games->is_array()) {
        error = "it needs a list of \"games\"";
        return std::nullopt;
    }
    SetupWindows list;
    for (const json& game : *games) {
        const std::string title = game.is_object() ? textOf(game, "title") : std::string{};
        if (title.empty()) {
            error = "a game has no title";
            return std::nullopt;
        }
        Listed listed;
        const json ids = game.value("ids", json::object());
        if (!ids.is_object()) {
            error = title + "'s ids are not an object";
            return std::nullopt;
        }
        for (const auto& [store, id] : ids.items()) {
            const std::optional<Source> source = sourceOfKey(store);
            if (!source || !id.is_string()) {
                error = std::format("{}'s id for {} is not text, or no such store is known", title,
                                    store);
                return std::nullopt;
            }
            listed.ids.emplace_back(*source, id.get<std::string>());
        }
        const json windows = game.value("windows", json::array());
        for (const json& window : windows) {
            Window shown;
            if (window.is_object()) {
                shown = Window{textOf(window, "title"), textOf(window, "program")};
            }
            // A program such as config.exe is many games' own.
            if (shown.title.empty() && (shown.program.empty() || listed.ids.empty())) {
                error = title + " has a window with no title, or no program and store id";
                return std::nullopt;
            }
            listed.windows.push_back(std::move(shown));
        }
        if (listed.windows.empty()) {
            error = title + " has no windows";
            return std::nullopt;
        }
        list.games_.push_back(std::move(listed));
    }
    return list;
}

SetupWindows SetupWindows::shipped(const std::filesystem::path& assetsDir) {
    const std::filesystem::path file = assetsDir / listFile;
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        lucent::error("library", "{}: cannot be read; no setup window is known", file.string());
        return {};
    }
    const std::string body{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    std::string error;
    std::optional<SetupWindows> list = parse(body, error);
    if (!list) {
        lucent::error("library", "{}: {}; no setup window is known", file.string(), error);
        return {};
    }
    return std::move(*list);
}

bool SetupWindows::has(const Game& game, std::string_view title, std::string_view program) const {
    return std::ranges::any_of(games_, [&](const Listed& listed) {
        const bool listsGame =
            listed.ids.empty() || std::ranges::any_of(listed.ids, [&game](const auto& id) {
                return id.first == game.source && id.second == game.sourceId;
            });
        return listsGame && std::ranges::any_of(listed.windows, [&](const Window& window) {
                   return (window.title.empty() || window.title == title) &&
                          (window.program.empty() || sameProgram(window.program, program));
               });
    });
}

} // namespace opensu::library
