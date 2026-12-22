#include "wine.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <initializer_list>
#include <system_error>

#include "fileio/atomic_write.hpp"
#include "fileio/host_path.hpp"
#include "ge_proton.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"
#include "lutris_wine.hpp"

namespace opensu::library::wine {
namespace {

namespace fs = std::filesystem;

constexpr const char* sharedPrefixName = "wine-prefix";
constexpr const char* ownPrefixesName = "wine-prefixes";
/// umu looks a game's fixes up by id; openSU knows none, so every game gets the default.

/// The Wine binary inside Proton build `dir`: `files/bin/wine`, older builds `dist/bin/wine`.
fs::path protonWine(const fs::path& dir) {
    for (const char* layout : {"files/bin/wine", "dist/bin/wine"}) {
        std::error_code error;
        if (fs::is_regular_file(dir / layout, error)) {
            return dir / layout;
        }
    }
    return {};
}

/// The Proton build a Wine binary belongs to: `<build>/files/bin/wine` with a `proton` script.
fs::path protonOf(const fs::path& wine) {
    const fs::path build = wine.parent_path().parent_path().parent_path();
    std::error_code error;
    return !build.empty() && fs::is_regular_file(build / "proton", error) ? build : fs::path{};
}

/// The Proton builds (and, for Lutris and openSU, plain Wine builds with `bin/wine`) directly
/// inside `parent` whose name passes `accept`.
/// The `WINEDLLOVERRIDES` that keeps plain Wine from asking to install the Mono or Gecko its build
/// lacks, a dialog that would stop a launch behind openSU's window; empty when it has both.
std::vector<std::string> missingAddOns(const Runner& runner) {
    const fs::path share = runner.wine.parent_path().parent_path() / "share" / "wine";
    std::error_code error;
    std::string off;
    for (const auto& [dll, addOn] : {std::pair{"mscoree", "mono"}, std::pair{"mshtml", "gecko"}}) {
        if (!fs::is_directory(share / addOn, error)) {
            off += (off.empty() ? "" : ",") + std::string{dll};
        }
    }
    return off.empty() ? std::vector<std::string>{}
                       : std::vector<std::string>{"WINEDLLOVERRIDES=" + off + "="};
}

/// Plain Wine `runner`'s session in `prefix`: its wineserver kept up, booted, and a `cmd` that
/// waits forever so Wine keeps services.exe and explorer.exe there; ended after the last game.
std::optional<SharedSession> prefixSession(const Runner& runner, const fs::path& prefix) {
    const fs::path server = runner.wine.parent_path() / "wineserver";
    std::error_code error;
    if (!runner.proton.empty() || !fs::is_regular_file(server, error)) {
        return std::nullopt;
    }
    std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
    std::ranges::move(missingAddOns(runner), std::back_inserter(environment));
    return SharedSession{
        .key = prefix.string(),
        .start =
            {"/bin/sh", "-c",
             R"("$0" -p && "$1" wineboot && { sleep infinity | "$1" cmd /k >/dev/null 2>&1 & })",
             server.string(), runner.wine.string()},
        .stop = {server.string(), "-k"},
        .environment = std::move(environment)};
}

/// The line the Proton session's holder prints once Wine is up in its prefix.
constexpr std::string_view protonSessionReady = "openSU-session-ready";

/// The Proton session's holder in `prefix`: a script Wine's `cscript` runs, which says the session
/// is up and sleeps for good; Proton booted the prefix before it runs. Windows programs under
/// umu-run get no stdin, so nothing that waits on input can hold it.
fs::path protonHolder(const fs::path& prefix) {
    return prefix / "opensu-session.js";
}

/// Writes `protonHolder(prefix)`; false with `error` when it cannot.
bool writeProtonHolder(const fs::path& prefix, std::string& error) {
    const std::string script = "WScript.Echo(\"" + std::string{protonSessionReady} +
                               "\");\n"
                               "for (;;) WScript.Sleep(2147483647);\n";
    return fileio::writeWhole(protonHolder(prefix), script, error);
}

/// Proton `runner`'s session in `prefix` through `umuRun`, the shape of fumarole's: the holder
/// (`protonHolder`) keeps a container whose wineserver, services and desktop the games' umu-run
/// join; up once it prints `protonSessionReady` to the file the start watches. Ended by the
/// build's own `wineserver -k` after the last game.
SharedSession protonSession(const Runner& runner, const fs::path& prefix, const fs::path& umuRun,
                            const fs::path& dataDir) {
    std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
    std::ranges::move(protonEnvironment(runner, dataDir, "", umu::unknownGameId),
                      std::back_inserter(environment));
    return SharedSession{.key = prefix.string(),
                         .start = {"/bin/sh", "-c",
                                   R"(: >"$1" && { "$0" cscript //nologo "$2" >"$1" 2>&1 & }
until grep -q "^$3" "$1"; do kill -0 $! 2>/dev/null || exit 1; sleep 0.2; done)",
                                   umuRun.string(), (prefix / "opensu-session.log").string(),
                                   fileio::pathInWine(protonHolder(prefix)),
                                   std::string{protonSessionReady}},
                         .stop = {(runner.wine.parent_path() / "wineserver").string(), "-k"},
                         .environment = std::move(environment)};
}

template <typename Accept>
std::vector<Runner> buildsIn(const fs::path& parent, Origin origin, Accept accept) {
    std::vector<Runner> runners;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{parent, error}) {
        const std::string name = entry.path().filename().string();
        // A dotted name is a build being put in place or taken out (`.new`, `.old`).
        if (!accept(name) || (origin == Origin::OpenSU && name.find('.') != std::string::npos)) {
            continue;
        }
        if (fs::path binary = protonWine(entry.path()); !binary.empty()) {
            const fs::path build = protonOf(binary);
            runners.push_back(
                Runner{.name = name, .wine = std::move(binary), .proton = build, .origin = origin});
        } else if (std::error_code ec; (origin == Origin::Lutris || origin == Origin::OpenSU) &&
                                       fs::is_regular_file(entry.path() / "bin" / "wine", ec)) {
            runners.push_back(
                Runner{.name = name, .wine = entry.path() / "bin" / "wine", .origin = origin});
        }
    }
    return runners;
}

/// Newest first by the version in the name; builds without one after, by name.
void sortNewestFirst(std::vector<Runner>& runners) {
    std::ranges::stable_sort(runners, [](const Runner& a, const Runner& b) {
        const std::optional<ge_proton::Version> va = ge_proton::protonVersionOf(a.name);
        const std::optional<ge_proton::Version> vb = ge_proton::protonVersionOf(b.name);
        if (va.has_value() != vb.has_value()) {
            return va.has_value();
        }
        return va && *va != *vb ? *va > *vb : a.name < b.name;
    });
}

void addNew(std::vector<Runner>& runners, std::vector<Runner> more) {
    sortNewestFirst(more);
    for (Runner& runner : more) {
        if (std::ranges::find(runners, runner.wine, &Runner::wine) == runners.end()) {
            runners.push_back(std::move(runner));
        }
    }
}

bool canRun(const Runner& runner, const Choice& choice) {
    return runner.proton.empty() || !choice.umuRun.empty();
}

std::optional<Resolved> firstOf(const Choice& choice, std::initializer_list<Origin> origins,
                                Reason reason) {
    const auto found = std::ranges::find_if(choice.found, [&choice, origins](const Runner& runner) {
        return std::ranges::find(origins, runner.origin) != origins.end() && canRun(runner, choice);
    });
    return found == choice.found.end()
               ? std::nullopt
               : std::optional{Resolved{.runner = *found, .reason = reason}};
}

bool isGameStore(Source source) {
    return source == Source::Gog || source == Source::Epic;
}

/// umu's name for the store, which picks the store's fixes.
std::string_view umuStore(Source source) {
    return source == Source::Gog ? "gog" : "egs";
}

/// `word` as one word for a POSIX shell, which is how gogdl and legendary split `--wrapper`.
std::string shellWord(const std::string& word) {
    std::string quoted = "'";
    for (const char c : word) {
        if (c == '\'') {
            quoted += "'\\''";
        } else {
            quoted += c;
        }
    }
    return quoted + "'";
}

/// The Proton build that last set up `prefix`, from the library folder Proton's `config_info` names
/// on its third line (`<build>/files/lib/`); empty when no Proton build did.
fs::path lastProton(const fs::path& prefix) {
    std::ifstream info{prefix / "config_info"};
    std::string libraries;
    for (int line = 0; line < 3; ++line) {
        if (!std::getline(info, libraries)) {
            return {};
        }
    }
    return (fs::path{libraries} / "").parent_path().parent_path().parent_path();
}

/// Whether `a` and `b` are one folder, through any link on the way (`/home` to `/var/home`).
bool sameFolder(const fs::path& a, const fs::path& b) {
    std::error_code error;
    return fs::weakly_canonical(a, error) == fs::weakly_canonical(b, error);
}

/// The session of fumarole's one prefix (`fumarole prefix start|stop`) for its game `game` under
/// `runner`, with the fixes of `gameId`.
SharedSession fumaroleSession(const Game& game, const Runner& runner, const Choice& choice,
                              std::string_view gameId) {
    std::vector<std::string> runs{"--os", "windows", "--wine", runner.wine.string()};
    std::vector<std::string> environment;
    if (!runner.proton.empty()) {
        runs.insert(runs.end(), {"--wrapper", choice.umuRun.string()});
        environment = protonEnvironment(runner, choice.dataDir, "", gameId);
    }
    const auto verb = [&](const char* name) {
        std::vector<std::string> command{game.launch.program, "prefix", name, game.sourceId};
        command.insert(command.end(), runs.begin(), runs.end());
        return command;
    };
    return SharedSession{.key = "fumarole " + runner.wine.string(),
                         .start = verb("start"),
                         .stop = verb("stop"),
                         .environment = std::move(environment)};
}

/// The session `game` shares with the other games of `prefix` under `runner`, not launched yet;
/// `gameId` picks the fixes a fumarole prefix's starts with. Nothing for a plain Wine without a
/// wineserver of its own, or with `failure` when the prefix cannot be written.
std::optional<SharedSession> sessionOf(const Game& game, const Runner& runner, const Choice& choice,
                                       const fs::path& prefix, std::string_view gameId,
                                       std::string& failure) {
    // Another build than `runner` here is one whose update the start waits for.
    lucent::info("wine", "the session of {} runs under {}; Proton build that last set it up: {}",
                 prefix.string(), runner.name, lastProton(prefix).filename().string());
    if (game.fromFumarole) {
        return fumaroleSession(game, runner, choice, gameId);
    }
    if (runner.proton.empty()) {
        return prefixSession(runner, prefix);
    }
    if (!writeProtonHolder(prefix, failure)) {
        return std::nullopt;
    }
    return protonSession(runner, prefix, choice.umuRun, choice.dataDir);
}

/// Whether openSU runs `game` under Wine: a Windows GOG or Epic install, an added `.exe` or a
/// Steam game fumarole installed.
bool runsUnderWine(const Game& game) {
    return (isGameStore(game.source) || game.source == Source::Own || game.fromFumarole) &&
           game.windowsInstall && !game.launch.empty();
}

bool hasEntry(const fs::path& path) {
    std::error_code error;
    return fs::exists(fs::symlink_status(path, error));
}

/// umu gives a prefix Proton runs in a `pfx` link to itself.
bool isProtonPrefix(const fs::path& prefix) {
    return hasEntry(prefix / "pfx");
}

/// The game of `games` that says which runner `prefix` is for: the first there with no pin of its
/// own, else the first there; null when none is.
const Game* gameIn(const fs::path& prefix, const std::vector<Game>& games, const Choice& choice) {
    const Game* pinned = nullptr;
    for (const Game& game : games) {
        if (!runsUnderWine(game) ||
            (game.fromFumarole ? choice.fumarolePrefix
                               : prefixFor(choice.dataDir, game, choice.own)) != prefix) {
            continue;
        }
        if (!choice.pins.contains(game.id)) {
            return &game;
        }
        pinned = pinned == nullptr ? &game : pinned;
    }
    return pinned;
}

} // namespace

std::string displayName(std::string_view name) {
    for (const std::string_view cpu : {"-x86_64", "-aarch64"}) {
        if (name.ends_with(cpu)) {
            name.remove_suffix(cpu.size());
        }
    }
    std::string shown;
    for (const char c : name) {
        if (c != '(' && c != ')') {
            shown += c;
        }
    }
    const std::size_t digit = shown.find_first_of("0123456789");
    if (digit != std::string::npos && digit > 0) {
        const char before = shown[digit - 1];
        if (before == '-') {
            shown[digit - 1] = ' ';
        } else if (std::isalpha(static_cast<unsigned char>(before)) != 0) {
            shown.insert(digit, " ");
        }
    }
    return shown;
}

std::vector<Runner> discover(const Search& search) {
    std::vector<Runner> runners;
    const std::vector<ge_proton::Build> managed = ge_proton::installed(search.managed);
    runners.reserve(managed.size());
    for (const ge_proton::Build& build : managed) {
        runners.push_back(Runner{.name = build.name,
                                 .wine = build.wine,
                                 .proton = build.proton,
                                 .origin = Origin::OpenSU});
    }
    // A Wine build put there by hand.
    if (!search.managed.empty()) {
        std::vector<Runner> ours =
            buildsIn(search.managed, Origin::OpenSU, [&managed](const std::string& name) {
                return std::ranges::find(managed, name, &ge_proton::Build::name) == managed.end();
            });
        addNew(runners, std::move(ours));
    }
    const auto any = [](const std::string&) {
        return true;
    };
    std::vector<Runner> steam;
    for (const fs::path& root : search.steamRoots) {
        std::ranges::move(buildsIn(root / "compatibilitytools.d", Origin::SteamTools, any),
                          std::back_inserter(steam));
    }
    for (const fs::path& library : search.steamLibraries) {
        std::ranges::move(buildsIn(library / "steamapps" / "common", Origin::Steam,
                                   [](const std::string& name) {
                                       return name.starts_with("Proton");
                                   }),
                          std::back_inserter(steam));
    }
    addNew(runners, std::move(steam));
    if (!search.lutris.data.empty()) {
        addNew(runners, buildsIn(lutris::wineDir(search.lutris.data), Origin::Lutris, any));
    }
    if (fs::path system = launch::resolveExecutable("wine", search.executablePath);
        !system.empty()) {
        runners.push_back(Runner{.name = "System Wine", .wine = std::move(system)});
    }
    return runners;
}

fs::path umuRunOf(const fs::path& managed, const Search& search) {
    if (!managed.empty()) {
        return managed;
    }
    if (fs::path onPath = launch::resolveExecutable("umu-run", search.executablePath);
        !onPath.empty()) {
        return onPath;
    }
    return search.lutris.data.empty() ? fs::path{} : lutris::umuRun(search.lutris.data);
}

std::optional<Runner> lutrisDefault(const lutris::Folders& folders,
                                    const std::vector<Runner>& found) {
    if (folders.config.empty()) {
        return std::nullopt;
    }
    const std::string version = lutris::defaultWineVersion(folders.config);
    if (version == lutris::geProtonLatest) {
        // umu's GE-Proton lives in a compatibilitytools.d; `found` is newest first.
        const auto newest = std::ranges::find_if(found, [](const Runner& runner) {
            return runner.origin == Origin::SteamTools && runner.name.starts_with("GE-Proton");
        });
        return newest == found.end() ? std::nullopt : std::optional{*newest};
    }
    if (const auto named = std::ranges::find(found, version, &Runner::name); named != found.end()) {
        return *named;
    }
    if (const std::optional<fs::path> system = lutris::systemWineOf(version)) {
        const auto same = std::ranges::find_if(found, [&system](const Runner& runner) {
            return runner.origin == Origin::System &&
                   (system->is_relative() ? runner.wine.filename() == *system
                                          : runner.wine == *system);
        });
        if (same != found.end()) {
            return *same;
        }
        std::error_code error;
        if (system->is_absolute() && fs::is_regular_file(*system, error)) {
            return Runner{.name = version, .wine = *system, .origin = Origin::Lutris};
        }
    }
    return std::nullopt;
}

void OwnPrefixes::set(const std::string& gameId, bool own) {
    if (own) {
        ids_.insert(gameId);
    } else {
        ids_.erase(gameId);
    }
}

fs::path sharedPrefix(const fs::path& dataDir) {
    return dataDir / sharedPrefixName;
}

fs::path ownPrefix(const fs::path& dataDir, const Game& game) {
    std::string name = key(game.source) + '-';
    for (const char c : game.sourceId) {
        const bool plain =
            std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '.' || c == '_' || c == '-';
        name += plain ? c : '_';
    }
    return dataDir / ownPrefixesName / name;
}

bool picksPrefix(const Game& game) {
    return game.windowsInstall && isGameStore(game.source);
}

fs::path prefixFor(const fs::path& dataDir, const Game& game, const OwnPrefixes& own) {
    if (!game.winePrefix.empty()) {
        return game.winePrefix;
    }
    return own.contains(game.id) || game.source == Source::Own ? ownPrefix(dataDir, game)
                                                               : sharedPrefix(dataDir);
}

fs::path umuFolders(const fs::path& dataDir) {
    return dataDir / "wine";
}

fs::path pickOf(const Choice& choice, const std::string& gameId) {
    const auto pinned = choice.pins.find(gameId);
    return pinned != choice.pins.end() ? pinned->second : choice.runner;
}

std::optional<Resolved> resolve(const Choice& choice, const std::string& gameId) {
    if (const fs::path picked = pickOf(choice, gameId); !picked.empty()) {
        const Reason reason = choice.pins.contains(gameId) ? Reason::Pinned : Reason::Picked;
        if (const auto found = std::ranges::find(choice.found, picked, &Runner::wine);
            found != choice.found.end()) {
            return Resolved{.runner = *found, .reason = reason};
        }
        return Resolved{
            .runner = Runner{.name = picked.string(), .wine = picked, .proton = protonOf(picked)},
            .reason = reason};
    }
    if (std::optional<Resolved> ours = firstOf(choice, {Origin::OpenSU}, Reason::OpenSUGeProton)) {
        return ours;
    }
    if (std::optional<Resolved> steam =
            firstOf(choice, {Origin::SteamTools, Origin::Steam}, Reason::SteamProton)) {
        return steam;
    }
    if (choice.lutris && canRun(*choice.lutris, choice)) {
        return Resolved{.runner = *choice.lutris, .reason = Reason::Lutris};
    }
    return firstOf(choice, {Origin::System}, Reason::SystemWine);
}

std::optional<Runner> runnerOf(const Choice& choice, const std::string& gameId) {
    std::optional<Resolved> resolved = resolve(choice, gameId);
    return resolved ? std::optional{std::move(resolved->runner)} : std::nullopt;
}

std::vector<std::string> protonEnvironment(const Runner& runner, const fs::path& dataDir,
                                           std::string_view store, std::string_view gameId) {
    return {"PROTONPATH=" + runner.proton.string(), "GAMEID=" + std::string{gameId},
            "STORE=" + std::string{store}, "UMU_FOLDERS_PATH=" + umuFolders(dataDir).string(),
            "PROTON_VERB=run"};
}

Invocation invocationOf(const Runner& runner, const fs::path& prefix, const fs::path& umuRun,
                        const fs::path& dataDir, std::string_view store, std::string_view gameId) {
    if (runner.proton.empty()) {
        std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
        std::ranges::move(missingAddOns(runner), std::back_inserter(environment));
        return Invocation{.command = {runner.wine.string()}, .environment = std::move(environment)};
    }
    std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
    std::ranges::move(protonEnvironment(runner, dataDir, store, gameId),
                      std::back_inserter(environment));
    return Invocation{.command = {umuRun.string()}, .environment = std::move(environment)};
}

fs::path wineSavesCopy(const fs::path& prefix) {
    return prefix.parent_path() / (prefix.filename().string() + ".system-wine-saves");
}

fs::path plainWinePrefix(const fs::path& prefix) {
    return prefix.parent_path() / (prefix.filename().string() + ".plain-wine");
}

ReadyPrefix readyPrefix(const fs::path& prefix, const Runner& runner) {
    const bool proton = !runner.proton.empty();
    const bool madeByProton = isProtonPrefix(prefix);
    const fs::path into = proton ? wineSavesCopy(prefix) : plainWinePrefix(prefix);
    const bool copy = proton ? hasEntry(prefix / "system.reg") && !madeByProton && !hasEntry(into)
                             : madeByProton && !hasEntry(into / "drive_c" / "users");
    const fs::path runsIn = proton || !madeByProton ? prefix : into;
    std::error_code error;
    fs::create_directories(runsIn, error);
    if (copy && !error) {
        fs::create_directories(into / "drive_c", error);
        for (const char* tree : {"users", "ProgramData"}) {
            if (!error && hasEntry(prefix / "drive_c" / tree)) {
                fs::copy(prefix / "drive_c" / tree, into / "drive_c" / tree,
                         fs::copy_options::recursive | fs::copy_options::copy_symlinks, error);
            }
        }
        for (const char* hive : {"system.reg", "user.reg", "userdef.reg"}) {
            if (proton && !error && hasEntry(prefix / hive)) {
                fs::copy_file(prefix / hive, into / hive, error);
            }
        }
        if (!error) {
            lucent::info("wine", "{} was made by {}; its saves are copied to {} before {} runs",
                         prefix.string(), proton ? "plain Wine" : "Proton", into.string(),
                         runner.name);
        }
    }
    if (error) {
        return {.prefix = runsIn,
                .refusal = "Could not prepare the Wine prefix for " + displayName(runner.name) +
                           ": " + error.message()};
    }
    return {.prefix = runsIn, .refusal = {}};
}

Prepared prepare(Game& game, const Choice& choice) {
    const bool own = game.source == Source::Own;
    // fumarole keeps its own prefix.
    const bool fumarole = game.fromFumarole;
    if (!runsUnderWine(game)) {
        return {};
    }
    const std::optional<Runner> runner = runnerOf(choice, game.id);
    if (!runner) {
        return {.refusal = game.title + " cannot start: no Wine or Proton is installed",
                .noRunner = true,
                .environment = {}};
    }
    std::error_code error;
    if (!fs::is_regular_file(runner->wine, error)) {
        return {.refusal = "The runner picked for " + game.title +
                           " is no longer installed; pick another in Settings › Wine",
                .environment = {}};
    }
    if (!runner->proton.empty() && choice.umuRun.empty()) {
        return {.refusal = displayName(runner->name) +
                           " needs umu-launcher, which is not installed; pick another runner in "
                           "Settings › Wine",
                .environment = {}};
    }
    const std::string gameId =
        choice.umu != nullptr ? choice.umu->gameIdOf(game) : std::string{umu::unknownGameId};
    std::string failure;
    if (fumarole) {
        game.launch.shared =
            sessionOf(game, *runner, choice, choice.fumarolePrefix, gameId, failure);
        game.launch.args.insert(game.launch.args.end(), {"--wine", runner->wine.string()});
        std::vector<std::string> environment;
        if (runner->proton.empty()) {
            lucent::info("wine", "{} runs under {} through fumarole", game.title, runner->name);
        } else {
            // umu-run starts Proton's launcher, which puts DXVK and VKD3D-Proton in place;
            // fumarole keeps its own prefix and gives umu-run its WINEPREFIX.
            game.launch.args.insert(game.launch.args.end(), {"--wrapper", choice.umuRun.string()});
            environment = protonEnvironment(*runner, choice.dataDir, "", gameId);
            lucent::info("wine", "{} runs under {} through fumarole and umu-run, GAMEID {}",
                         game.title, runner->name, gameId);
        }
        return {.refusal = {}, .environment = std::move(environment)};
    }
    ReadyPrefix ready = readyPrefix(prefixFor(choice.dataDir, game, choice.own), *runner);
    if (!ready.refusal.empty()) {
        return {.refusal = std::move(ready.refusal), .environment = {}};
    }
    const fs::path& prefix = ready.prefix;
    game.launch.shared = sessionOf(game, *runner, choice, prefix, gameId, failure);
    if (!failure.empty()) {
        return {.refusal = "Could not prepare the Wine prefix for " + game.title + ": " + failure,
                .environment = {}};
    }
    if (own) {
        // The player's own .exe: the runner starts it, nothing in between.
        Invocation invocation =
            invocationOf(*runner, prefix, choice.umuRun, choice.dataDir, "", gameId);
        game.launch.args.insert(game.launch.args.begin(), game.launch.program);
        game.launch.args.insert(game.launch.args.begin(), invocation.command.begin() + 1,
                                invocation.command.end());
        game.launch.program = invocation.command.front();
        lucent::info("wine", "{} runs under {} in {}", game.title, runner->name, prefix.string());
        return {.refusal = {}, .environment = std::move(invocation.environment)};
    }
    if (runner->proton.empty()) {
        game.launch.args.insert(game.launch.args.end(), {"--wine", runner->wine.string(),
                                                         "--wine-prefix", prefix.string()});
        lucent::info("wine", "{} runs under {} in {}", game.title, runner->name, prefix.string());
        return {.refusal = {}, .environment = missingAddOns(*runner)};
    }
    Invocation invocation =
        invocationOf(*runner, prefix, choice.umuRun, choice.dataDir, umuStore(game.source), gameId);
    game.launch.args.insert(game.launch.args.end(),
                            {"--no-wine", "--wrapper", shellWord(invocation.command.front())});
    lucent::info("wine", "{} runs under {} through umu-run in {}, GAMEID {}", game.title,
                 runner->name, prefix.string(), gameId);
    return {.refusal = {}, .environment = std::move(invocation.environment)};
}

std::vector<PrefixUpdate> prefixUpdates(const std::vector<Game>& games, const Choice& choice) {
    std::vector<PrefixUpdate> updates;
    for (const fs::path& prefix : {sharedPrefix(choice.dataDir), choice.fumarolePrefix}) {
        const fs::path last = prefix.empty() ? fs::path{} : lastProton(prefix);
        const Game* game = last.empty() ? nullptr : gameIn(prefix, games, choice);
        const std::optional<Runner> runner =
            game == nullptr ? std::nullopt : runnerOf(choice, game->id);
        std::error_code error;
        if (!runner || runner->proton.empty() || !canRun(*runner, choice) ||
            !fs::is_regular_file(runner->wine, error) || sameFolder(last, runner->proton)) {
            continue;
        }
        // No game starts, so none's fixes are applied.
        std::string failure;
        std::optional<SharedSession> session =
            sessionOf(*game, *runner, choice, prefix, umu::unknownGameId, failure);
        if (!session) {
            lucent::warn("wine", "{} cannot be updated for {}: {}", prefix.string(), runner->name,
                         failure);
            continue;
        }
        updates.push_back(PrefixUpdate{
            .prefix = prefix, .from = last, .runner = *runner, .session = std::move(*session)});
    }
    return updates;
}

} // namespace opensu::library::wine
