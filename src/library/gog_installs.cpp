#include "gog_installs.hpp"

#include <algorithm>
#include <fstream>
#include <stdexcept>
#include <system_error>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "game_builds.hpp"
#include "store_builds.hpp"

namespace opensu::library::gog {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

/// `buildId` of a goggame JSON file; empty when it has none.
std::string buildIdIn(const fs::path& file) {
    std::ifstream in{file};
    if (!in) {
        return {};
    }
    const json document = json::parse(in, nullptr, false);
    if (!document.is_object()) {
        return {};
    }
    const json::const_iterator build = document.find("buildId");
    if (build == document.end()) {
        return {};
    }
    return build->is_string() ? build->get<std::string>() : std::string{};
}

/// The version line of a Linux installer's `gameinfo`: title, then version.
std::string gameinfoVersion(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    if (!std::getline(in, line) || !std::getline(in, line)) {
        return {};
    }
    if (!line.empty() && line.back() == '\r') {
        line.pop_back();
    }
    return line;
}

/// The key a game's second build is kept under, inside its first's entry, which an openSU from
/// before there were two reads alone.
constexpr const char* secondKey = "second";

Installed installedFrom(const json& entry) {
    return Installed{.path = entry.value("path", ""),
                     .platform = entry.value("platform", ""),
                     .build = entry.value("build", "")};
}

json entryOf(const Installed& installed) {
    json entry{{"path", installed.path.string()}, {"platform", installed.platform}};
    if (!installed.build.empty()) {
        entry["build"] = installed.build;
    }
    return entry;
}

bool isRecord(const json& entry) {
    return entry.is_object() && entry.contains("path") && entry.contains("platform");
}

} // namespace

std::string installedBuild(const Installed& installed, std::string_view id) {
    if (installed.platform == "linux") {
        return gameinfoVersion(installed.path / "gameinfo");
    }
    const std::string stem = "goggame-" + std::string{id};
    if (std::string build = buildIdIn(installed.path / (stem + ".id")); !build.empty()) {
        return build;
    }
    return buildIdIn(installed.path / (stem + ".info"));
}

std::vector<StartRoute> startRoutes(const Installed& installed, std::string_view id) {
    if (installed.platform == "linux") {
        return {};
    }
    std::ifstream in{installed.path / ("goggame-" + std::string{id} + ".info")};
    const json document = in ? json::parse(in, nullptr, false) : json{};
    if (!document.is_object() || !document.contains("playTasks") ||
        !document["playTasks"].is_array()) {
        return {};
    }
    std::vector<StartRoute> routes;
    std::size_t place = 0;
    for (const json& task : document["playTasks"]) {
        const std::string index = std::to_string(place++);
        // A link or a manual is no way to start the game, and gogdl starts neither.
        if (!task.is_object() || !task.contains("path") || task.value("type", "") != "FileTask" ||
            task.value("category", "") == "document" || task.value("isHidden", false)) {
            continue;
        }
        const std::string name = task.value("name", "");
        const bool primary = task.value("isPrimary", false);
        routes.insert(primary ? routes.begin() : routes.end(),
                      {.label = name.empty() ? "Play" : name, .pick = {"--prefer-task", index}});
    }
    return routes.size() < 2 ? std::vector<StartRoute>{} : routes;
}

Paths Paths::under(const fs::path& dataDir) {
    return Paths{.records = dataDir / "gog-installs.json",
                 .games = dataDir / "gog-games",
                 .lists = dataDir / "gog-files",
                 .gogdlAuth = dataDir / "gogdl-auth.json"};
}

fs::path Paths::gameRoot(const std::optional<fs::path>& folder, std::string_view id) const {
    return (folder ? *folder : games) / id;
}

fs::path Paths::buildRoot(const std::optional<fs::path>& folder, std::string_view id,
                          std::string_view platform) const {
    return gameRoot(folder, std::string{id} + "-" + std::string{platform});
}

fs::path Paths::fileList(std::string_view id) const {
    return lists / (std::string{id} + ".json");
}

InstallRecords::InstallRecords(fs::path file) : file_{std::move(file)} {
}

InstallRecords::All InstallRecords::all() const {
    All records;
    std::error_code ec;
    if (!fs::exists(file_, ec)) {
        return records;
    }
    std::ifstream in{file_};
    const json document = json::parse(in, nullptr, false);
    if (!document.is_object()) {
        throw std::runtime_error{file_.string() + " is not a list of GOG installs"};
    }
    for (const auto& [id, entry] : document.items()) {
        if (!isRecord(entry)) {
            continue;
        }
        records[id].push_back(installedFrom(entry));
        if (const auto second = entry.find(secondKey); second != entry.end() && isRecord(*second)) {
            records[id].push_back(installedFrom(*second));
        }
    }
    return records;
}

std::optional<Installed> InstallRecords::find(std::string_view id,
                                              std::string_view platform) const {
    const All records = all();
    const auto game = records.find(id);
    if (game == records.end()) {
        return std::nullopt;
    }
    const auto build = std::ranges::find_if(game->second, [platform](const Installed& installed) {
        return platform.empty() || installed.platform == platform;
    });
    return build == game->second.end() ? std::nullopt : std::optional{*build};
}

std::optional<Installed> InstallRecords::of(const Game& game) const {
    if (!hasTwoBuilds(game)) {
        return find(game.sourceId);
    }
    return find(game.sourceId, buildOf(game) == StoreBuild::Windows ? "windows" : gogOwnPlatform);
}

void InstallRecords::add(const std::string& id, const Installed& installed) const {
    auto records = all();
    std::vector<Installed>& builds = records[id];
    const auto same = std::ranges::find(builds, installed.platform, &Installed::platform);
    if (same != builds.end()) {
        *same = installed;
    } else {
        builds.push_back(installed);
    }
    write(records);
}

void InstallRecords::remove(std::string_view id, std::string_view platform) const {
    auto records = all();
    const auto game = records.find(id);
    if (game == records.end()) {
        return;
    }
    std::erase_if(game->second, [platform](const Installed& installed) {
        return installed.platform == platform;
    });
    if (game->second.empty()) {
        records.erase(game);
    }
    write(records);
}

void InstallRecords::write(const All& records) const {
    json document = json::object();
    for (const auto& [known, builds] : records) {
        document[known] = entryOf(builds.front());
        if (builds.size() > 1) {
            document[known][secondKey] = entryOf(builds[1]);
        }
    }
    std::string error;
    if (!fileio::writeWhole(file_, document.dump(2), error)) {
        throw std::runtime_error{error};
    }
}

std::optional<fs::path> ownedFolder(const Installed& installed, const fs::path& root) {
    std::error_code ec;
    fs::path folder = fs::canonical(installed.path, ec);
    if (ec) {
        return std::nullopt;
    }
    const fs::path parent = fs::canonical(root.parent_path(), ec);
    if (ec || root.filename().empty()) {
        return std::nullopt;
    }
    const fs::path base = parent / root.filename();
    const auto [inBase, inFolder] =
        std::ranges::mismatch(base.begin(), base.end(), folder.begin(), folder.end());
    if (inBase != base.end() || inFolder == folder.end()) {
        return std::nullopt;
    }
    return folder;
}

} // namespace opensu::library::gog
