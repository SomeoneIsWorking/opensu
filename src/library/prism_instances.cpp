#include "prism_instances.hpp"

#include <algorithm>
#include <utility>

#include <nlohmann/json.hpp>

#include "game_folder.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"

namespace paintedwall::library::prism {
namespace {

using json = nlohmann::json;

constexpr std::string_view shelfFile = "org.prismlauncher.PrismLauncher.Gamepad.desktop";
constexpr std::string_view gamepadFlag = "--gamepad";

std::string text(const json& object, const char* key) {
    const auto found = object.find(key);
    return found != object.end() && found->is_string() ? found->get<std::string>() : std::string{};
}

} // namespace

bool isShelf(const own::Entry& entry) {
    return std::filesystem::path{entry.originId}.filename() == shelfFile &&
           std::ranges::find(entry.command, gamepadFlag) != entry.command.end();
}

std::optional<std::vector<Instance>> parseInstances(std::string_view line) {
    const json parsed = json::parse(line, nullptr, false);
    if (!parsed.is_object() || !parsed.contains("instances") || !parsed["instances"].is_array()) {
        return std::nullopt;
    }
    std::vector<Instance> instances;
    for (const json& each : parsed["instances"]) {
        if (!each.is_object()) {
            continue;
        }
        Instance instance{
            .id = text(each, "id"), .name = text(each, "name"), .icon = text(each, "icon")};
        if (!instance.id.empty()) {
            if (instance.name.empty()) {
                instance.name = instance.id;
            }
            instances.push_back(std::move(instance));
        }
    }
    return instances;
}

std::vector<own::Entry> gamesOf(const own::Entry& shelf, const std::vector<Instance>& instances) {
    std::vector<own::Entry> games;
    games.reserve(instances.size());
    for (const Instance& instance : instances) {
        own::Entry game = shelf;
        game.originId = shelf.originId + "#" + instance.id;
        game.id = folder::idOf(game.originId);
        game.title = instance.name;
        game.icon = instance.icon;
        game.iconIndex = 0;
        game.boxArt.clear();
        game.command.insert(game.command.end(), {"--launch", instance.id});
        games.push_back(std::move(game));
    }
    return games;
}

std::vector<Instance> listInstances(const own::Entry& shelf) {
    std::vector<std::string> args{shelf.command.begin() + 1, shelf.command.end()};
    std::ranges::replace(args, std::string{gamepadFlag}, std::string{"--list-instances"});
    const std::optional<launch::Captured> listed = launch::runCaptured(shelf.command.front(), args);
    if (!listed || listed->status != 0) {
        lucent::warn("library", "Prism Launcher could not list its instances (status {})",
                     listed ? listed->status : -1);
        return {};
    }
    std::optional<std::vector<Instance>> instances = parseInstances(listed->output);
    if (!instances) {
        lucent::warn("library", "Prism Launcher's instance list is not the JSON it should be");
        return {};
    }
    return *std::move(instances);
}

} // namespace paintedwall::library::prism
