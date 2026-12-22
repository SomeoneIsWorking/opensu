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
        fix.left.push_back("start " + pair.at(1).get<std::string>() + " instead of " +
                           pair.at(0).get<std::string>());
    }
    if (entry.contains("incomplete")) {
        fix.left.push_back(entry.at("incomplete").get<std::string>());
    }
}

} // namespace

Fix read(const fs::path& root, std::string_view store, std::string_view gameId, unsigned cores) {
    const fs::path file = dataOf(root) / "fixes.json";
    std::string error;
    const std::optional<std::string> text = fileio::readWhole(file, error);
    if (!text) {
        lucent::warn("wine", "no per-game fixes: {}", error);
        return {};
    }
    try {
        const json stores = json::parse(*text);
        const auto found = stores.find(store.empty() ? std::string_view{"umu"} : store);
        if (found == stores.end()) {
            return {};
        }
        Fix fix;
        std::map<std::string, std::string> overrides;
        for (const std::string_view name : {std::string_view{"default"}, gameId}) {
            if (const auto entry = found->find(name); entry != found->end()) {
                add(fix, overrides, *entry, cores);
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
    const fs::path pending = done.string() + ".new";
    if (std::string unread; fileio::readWhole(done, unread) == setup) {
        return true;
    }
    std::error_code error;
    fs::create_directories(done.parent_path(), error);
    if (error) {
        failure = error.message();
        return false;
    }
    if (!fileio::writeWhole(pending, setup, failure)) {
        return false;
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

} // namespace opensu::library::game_fixes
