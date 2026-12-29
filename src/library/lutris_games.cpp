#include "lutris_games.hpp"

#include <algorithm>
#include <format>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <utility>

#include <sqlite3.h>

#include "config/config.hpp"
#include "game.hpp"
#include "lutris_config.hpp"

namespace opensu::library::own {
namespace {

namespace fs = std::filesystem;

struct CloseDatabase {
    void operator()(sqlite3* database) const noexcept {
        sqlite3_close(database);
    }
};
struct FinishStatement {
    void operator()(sqlite3_stmt* statement) const noexcept {
        sqlite3_finalize(statement);
    }
};

/// `path` as the path of an SQLite file URI: `%`, `?` and `#` escaped.
std::string uriPath(const std::string& path) {
    std::string out;
    for (const char c : path) {
        if (c == '%') {
            out += "%25";
        } else if (c == '?') {
            out += "%3f";
        } else if (c == '#') {
            out += "%23";
        } else {
            out += c;
        }
    }
    return out;
}

std::string column(sqlite3_stmt* statement, int index) {
    const unsigned char* text = sqlite3_column_text(statement, index);
    return text == nullptr ? std::string{} : std::string{reinterpret_cast<const char*>(text)};
}

/// umu's game id for a Steam app, `umu-<app id>`, or the bare id.
std::string appOfUmuId(std::string_view gameId) {
    if (gameId.starts_with("umu-")) {
        gameId.remove_prefix(4);
    }
    return isSteamAppId(gameId) ? std::string{gameId} : std::string{};
}

/// The variables Lutris gives a game of `runner`: for every game, the runner's and its own, the
/// later winning.
std::map<std::string, std::string> environmentOf(const fs::path& lutrisConfig,
                                                 const std::string& runner, const fs::path& game) {
    std::map<std::string, std::string> environment;
    for (const fs::path& file :
         {lutrisConfig / "system.yml", lutrisConfig / "runners" / (runner + ".yml"), game}) {
        for (auto& [name, value] : lutris::configMapping(file, {"system", "env"})) {
            environment.insert_or_assign(std::move(name), std::move(value));
        }
    }
    return environment;
}

/// The value Lutris gives Wine for a game's DLL overrides, its own or else the runner's:
/// `name=value;...`, no spaces.
std::string dllOverrides(const fs::path& lutrisConfig, const fs::path& game) {
    auto named = lutris::configMapping(game, {"wine", "overrides"});
    if (named.empty()) {
        named = lutris::configMapping(lutrisConfig / "runners" / "wine.yml", {"wine", "overrides"});
    }
    std::string overrides;
    for (auto& [dll, how] : named) {
        std::erase(how, ' ');
        overrides += overrides.empty() ? "" : ";";
        overrides += dll;
        overrides += '=';
        overrides += how;
    }
    return overrides;
}

/// The Wine prefix `exe` lies in or beside, which Lutris runs it in when its config names none.
fs::path prefixAround(const fs::path& exe) {
    for (fs::path dir = exe.parent_path(); dir != dir.parent_path(); dir = dir.parent_path()) {
        for (const fs::path& prefix : {dir, dir / "prefix", dir / "pfx"}) {
            std::error_code error;
            if (fs::is_directory(prefix / "drive_c", error) &&
                fs::exists(prefix / "user.reg", error)) {
                return prefix;
            }
        }
    }
    return {};
}

/// Fills in how Lutris starts `entry`, a game of `runner` with the config `configpath`; false when
/// openSU cannot start it: a runner that is no Wine and no Linux program, or no program named.
bool readStart(const fs::path& lutrisConfig, const std::string& configpath,
               const std::string& runner, Entry& entry) {
    const bool wine = runner == "wine";
    if (configpath.empty() || (!wine && runner != "linux")) {
        return false;
    }
    const fs::path config = lutris::gameConfig(lutrisConfig, configpath);
    entry.file = lutris::configValue(config, {"game", "exe"});
    if (isWindowsProgram(entry.file) != wine) {
        return false;
    }
    if (wine) {
        const fs::path named = lutris::configValue(config, {"game", "prefix"});
        entry.file = named / entry.file;
        entry.winePrefix = named.is_absolute() ? named : prefixAround(entry.file);
    }
    if (!entry.file.is_absolute()) {
        return false;
    }
    entry.args = config::splitWords(lutris::configValue(config, {"game", "args"}));
    entry.workingDirectory = lutris::configValue(config, {"game", "working_dir"});
    std::map<std::string, std::string> environment = environmentOf(lutrisConfig, runner, config);
    if (entry.steamAppId.empty() && environment.contains("GAMEID")) {
        entry.steamAppId = appOfUmuId(environment.at("GAMEID"));
    }
    if (const std::string overrides = dllOverrides(lutrisConfig, config);
        wine && !overrides.empty()) {
        environment.insert_or_assign("WINEDLLOVERRIDES", overrides);
    }
    for (const auto& [name, value] : environment) {
        entry.environment.push_back(std::format("{}={}", name, value));
    }
    return true;
}

} // namespace

std::optional<std::vector<Entry>> lutrisGames(const lutris::Folders& folders) {
    const fs::path file = folders.data / "pga.db";
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
        return std::nullopt;
    }
    // immutable=1: no lock, journal or -shm file is made next to Lutris's database.
    const std::string uri = "file:" + uriPath(file.string()) + "?immutable=1";
    sqlite3* opened = nullptr;
    const int status =
        sqlite3_open_v2(uri.c_str(), &opened, SQLITE_OPEN_READONLY | SQLITE_OPEN_URI, nullptr);
    const std::unique_ptr<sqlite3, CloseDatabase> database{opened};
    if (status != SQLITE_OK) {
        throw std::runtime_error{"cannot open " + file.string() + ": " + sqlite3_errstr(status)};
    }
    sqlite3_stmt* prepared = nullptr;
    if (sqlite3_prepare_v2(database.get(),
                           "SELECT id, name, configpath, runner, service, service_id FROM games "
                           "WHERE installed = 1 ORDER BY name",
                           -1, &prepared, nullptr) != SQLITE_OK) {
        throw std::runtime_error{"cannot read " + file.string() + ": " +
                                 sqlite3_errmsg(database.get())};
    }
    const std::unique_ptr<sqlite3_stmt, FinishStatement> statement{prepared};
    std::vector<Entry> entries;
    while (sqlite3_step(statement.get()) == SQLITE_ROW) {
        std::string name = column(statement.get(), 1);
        if (name.empty()) {
            continue;
        }
        const std::string serviceId = column(statement.get(), 5);
        const bool steam = column(statement.get(), 4) == "steam" && isSteamAppId(serviceId);
        Entry entry{.id = {},
                    .title = std::move(name),
                    .file = {},
                    .origin = Origin::Lutris,
                    .originId = column(statement.get(), 0),
                    .steamAppId = steam ? serviceId : std::string{}};
        if (readStart(folders.config, column(statement.get(), 2), column(statement.get(), 3),
                      entry)) {
            entries.push_back(std::move(entry));
        }
    }
    return entries;
}

} // namespace opensu::library::own
