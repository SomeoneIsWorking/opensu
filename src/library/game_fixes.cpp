#include "game_fixes.hpp"

#include <map>
#include <optional>
#include <sstream>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/log.h"
#include "shell_word.hpp"

namespace opensu::library::game_fixes {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

fs::path dataOf(const fs::path& root) {
    return root / "share" / "wine-opensu";
}

std::vector<std::string> wordsOf(const std::string& text) {
    std::istringstream in{text};
    std::vector<std::string> words;
    for (std::string word; in >> word;) {
        words.push_back(std::move(word));
    }
    return words;
}

/// What `read` makes of `field` in the first of `lists` whose Steam app `app` has it; empty when
/// none does.
std::string firstListed(const std::vector<fs::path>& lists, std::string_view app, const char* field,
                        std::string (*read)(const json&)) {
    for (const fs::path& list : lists) {
        std::string error;
        const std::optional<std::string> text = fileio::readWhole(list, error);
        if (!text) {
            lucent::warn("wine", "no per-game fixes: {}", error);
            continue;
        }
        try {
            const json stores = json::parse(*text);
            const json games = stores.value("steam", json::object());
            const auto game = games.find(app);
            if (game != games.end() && game->contains(field)) {
                return read(game->at(field));
            }
        } catch (const json::exception& malformed) {
            lucent::warn("wine", "{} is no list of fixes: {}", list.string(), malformed.what());
        }
    }
    return {};
}

/// Adds `line` as a command that ends the script when it fails.
void addCommand(std::string& setup, const std::string& line) {
    setup += line + " || exit 1\n";
}

void addVerb(std::string& setup, const std::string& verb) {
    std::string line = R"("$FIXES/winetricks" --unattended)";
    if (verb.starts_with("verbs/")) {
        line += R"( "$FIXES"/)" + shellWord(verb);
    } else {
        for (const std::string& word : wordsOf(verb)) {
            line += " " + shellWord(word);
        }
    }
    addCommand(setup, line);
}

void addRegistry(std::string& setup, const json& entry) {
    std::string line =
        R"("$WINE" reg add )" + shellWord(entry.at("key").get<std::string>()) + " /f";
    if (entry.contains("name")) {
        line += " /v " + shellWord(entry.at("name").get<std::string>()) + " /t " +
                shellWord(entry.at("type").get<std::string>()) + " /d " +
                shellWord(entry.at("value").get<std::string>());
    }
    if (entry.value("wide", false)) {
        line += " /reg:64";
    }
    addCommand(setup, line);
}

/// WINE_CPU_TOPOLOGY for the first `limit` cores: "4:0,1,2,3".
std::string topologyOf(unsigned limit) {
    std::string topology = "WINE_CPU_TOPOLOGY=" + std::to_string(limit) + ":0";
    for (unsigned core = 1; core < limit; ++core) {
        topology += "," + std::to_string(core);
    }
    return topology;
}

/// Adds what `entry` of the runner's data asks for; throws json::exception when it is malformed.
void add(Fix& fix, std::map<std::string, std::string>& overrides, const json& entry,
         unsigned cores) {
    const json environment = entry.value("environment", json::object());
    for (const auto& [name, value] : environment.items()) {
        fix.environment.push_back(name + "=" + value.get<std::string>());
    }
    const json orders = entry.value("overrides", json::object());
    for (const auto& [dll, order] : orders.items()) {
        overrides[dll] = order.get<std::string>();
    }
    if (const unsigned limit = entry.value("cores", 0U); limit > 0 && limit < cores) {
        fix.environment.push_back(topologyOf(limit));
    }
    for (const json& argument : entry.value("arguments", json::array())) {
        for (std::string& word : wordsOf(argument.get<std::string>())) {
            fix.arguments.push_back(std::move(word));
        }
    }
    for (const json& verb : entry.value("verbs", json::array())) {
        addVerb(fix.setup, verb.get<std::string>());
    }
    for (const json& value : entry.value("registry", json::array())) {
        addRegistry(fix.setup, value);
    }
    for (const json& pair : entry.value("replace", json::array())) {
        fix.programs.push_back("start " + pair.at(1).get<std::string>() + " instead of " +
                               pair.at(0).get<std::string>());
    }
    if (entry.contains("incomplete")) {
        fix.left.push_back(entry.at("incomplete").get<std::string>());
    }
}

constexpr std::string_view umuPrefix = "umu-";

/// Writes `what` beside `done`, to be put in its place once it is applied. Nothing to do, `pending`
/// empty, when `done` holds it already; false with `failure` when it cannot be written.
bool notePending(const fs::path& done, const std::string& what, fs::path& pending,
                 std::string& failure) {
    if (std::string unread; fileio::readWhole(done, unread) == what) {
        return true;
    }
    std::error_code error;
    fs::create_directories(done.parent_path(), error);
    if (error) {
        failure = error.message();
        return false;
    }
    pending = done.string() + ".new";
    return fileio::writeWhole(pending, what, failure);
}

} // namespace

fs::path carriedBy(const fs::path& root) {
    return dataOf(root) / "fixes.json";
}

fs::path shipped(const fs::path& assetsDir) {
    return assetsDir / "game-fixes.json";
}

fs::path ownList(const fs::path& assetsDir) {
    return assetsDir / "compatibility.json";
}

std::string programSwaps(const std::vector<fs::path>& lists, std::string_view app) {
    return firstListed(lists, app, "replace", [](const json& pairs) {
        std::string swaps;
        for (const json& pair : pairs) {
            swaps += swaps.empty() ? "" : "|";
            swaps += pair.at(0).get<std::string>() + "|" + pair.at(1).get<std::string>();
        }
        return swaps;
    });
}

bool drawsThroughMetal(const std::vector<fs::path>& lists, std::string_view app) {
    return firstListed(lists, app, "opengl", [](const json& opengl) {
               return opengl.get<std::string>();
           }) == "metal";
}

Fix read(const fs::path& file, std::string_view store, std::string_view gameId, unsigned cores) {
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(file, error);
    if (!text) {
        lucent::warn("wine", "no per-game fixes: {}", error);
        return {};
    }
    try {
        const json stores = json::parse(*text);
        Fix fix;
        std::map<std::string, std::string> overrides;
        const auto take = [&](std::string_view table, std::string_view name) {
            const auto fixes = stores.find(table);
            if (fixes == stores.end() || !fixes->contains(name)) {
                return false;
            }
            add(fix, overrides, fixes->at(std::string{name}), cores);
            fix.id = gameId;
            return true;
        };
        if (!store.empty()) {
            take(store, "default");
            take(store, gameId);
        } else if (!take("umu", gameId) && gameId.starts_with(umuPrefix)) {
            const std::string_view app = gameId.substr(umuPrefix.size());
            if (take("steam", app)) {
                fix.id = app;
            }
        }
        std::string orders;
        for (const auto& [dll, order] : overrides) {
            orders += orders.empty() ? "" : ";";
            orders += dll;
            orders += '=';
            orders += order;
        }
        if (!orders.empty()) {
            fix.environment.push_back("WINEDLLOVERRIDES=" + orders);
        }
        return fix;
    } catch (const json::exception& malformed) {
        lucent::warn("wine", "{} is not the runner's fixes: {}", file.string(), malformed.what());
        return {};
    }
}

bool applyOnce(const fs::path& root, const fs::path& prefix, std::string_view gameId,
               const std::string& setup, std::vector<std::string>& command, std::string& failure) {
    if (setup.empty()) {
        return true;
    }
    const fs::path done = prefix / "opensu-fixes" / (std::string{gameId} + ".sh");
    fs::path pending;
    if (!notePending(done, setup, pending, failure) || pending.empty()) {
        return failure.empty();
    }
    const fs::path bin = root / "bin";
    command = {"/usr/bin/env",
               "WINEPREFIX=" + prefix.string(),
               "WINE=" + (bin / "wine").string(),
               "WINESERVER=" + (bin / "wineserver").string(),
               "WINETRICKS_LATEST_VERSION_CHECK=disabled",
               "FIXES=" + dataOf(root).string(),
               "/bin/sh",
               "-c",
               R"(/bin/sh "$0"; status=$?; "$WINESERVER" -k; "$WINESERVER" -w
[ $status = 0 ] && mv "$0" "$1")",
               pending.string(),
               done.string()};
    return true;
}

bool applyOnceThroughProton(const fs::path& umuRun, const std::vector<std::string>& environment,
                            const fs::path& installFolder, const fs::path& prefix, const Fix& fix,
                            std::vector<std::string>& command, std::string& failure) {
    std::string what = fix.setup;
    for (const std::string& left : fix.left) {
        what += "# " + left + '\n';
    }
    if (what.empty()) {
        return true;
    }
    const fs::path done = prefix / "opensu-fixes" / (fix.id + ".proton");
    fs::path pending;
    if (!notePending(done, what, pending, failure) || pending.empty()) {
        return failure.empty();
    }
    command = {"/usr/bin/env"};
    command.insert(command.end(), environment.begin(), environment.end());
    // Proton applies a fix only under this verb, and goes on when a part of it fails.
    command.insert(command.end(),
                   {"PROTON_VERB=waitforexitandrun",
                    "STEAM_COMPAT_INSTALL_PATH=" + installFolder.string(), "/bin/sh", "-c",
                    R"(said=$("$0" cmd /c exit 2>&1); status=$?; printf '%s\n' "$said"
case $said in *"ProtonFixes Traceback"* | *"Winetricks failed"* | *"Winetricks will be skipped"*) exit 1 ;; esac
[ $status = 0 ] && mv "$1" "$2")",
                    umuRun.string(), pending.string(), done.string()});
    return true;
}

} // namespace opensu::library::game_fixes
