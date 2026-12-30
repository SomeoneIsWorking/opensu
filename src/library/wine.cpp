#include "wine.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <initializer_list>
#include <system_error>
#include <thread>

#include "android_wine.hpp"
#include "fileio/atomic_write.hpp"
#include "fileio/host_path.hpp"
#include "game_fixes.hpp"
#include "ge_proton.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"
#include "lucent/wine_prefix.h"
#include "proton_prefix.hpp"
#include "shell_word.hpp"

namespace opensu::library::wine {
namespace {

namespace fs = std::filesystem;

constexpr const char* sharedPrefixName = "wine-prefix";
constexpr const char* ownPrefixesName = "wine-prefixes";
constexpr std::string_view ownBuildName = "wine-opensu-";
/// What comes before the Steam app id in a GAMEID.
constexpr std::string_view umuIdPrefix = "umu-";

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

/// The line a session's holder prints once Wine is up in its prefix.
constexpr std::string_view sessionReady = "openSU-session-ready";

/// The session's holder in `prefix`: a script Wine's `cscript` runs, which says the session is up
/// and sleeps for good; the prefix is booted before it runs. Windows programs under umu-run get no
/// stdin, so nothing that waits on input can hold it.
fs::path sessionHolder(const fs::path& prefix) {
    return prefix / "opensu-session.js";
}

/// Writes `sessionHolder(prefix)`; false with `error` when it cannot.
bool writeSessionHolder(const fs::path& prefix, std::string& error) {
    const std::string script = "WScript.Echo(\"" + std::string{sessionReady} +
                               "\");\n"
                               "for (;;) WScript.Sleep(2147483647);\n";
    return fileio::writeWhole(sessionHolder(prefix), script, error);
}

/// `runner`'s session in `prefix`, held by a program `launcher` starts in `environment`: the holder
/// keeps the wineserver, services and desktop the games there join; up once it prints
/// `sessionReady` to the file the start watches. Ended by the build's own `wineserver -k` after the
/// last game.
SharedSession heldSession(const Runner& runner, const fs::path& prefix, const fs::path& launcher,
                          std::vector<std::string> environment) {
    return SharedSession{.key = prefix.string(),
                         .start = {"/bin/sh", "-c",
                                   R"(: >"$1" && { "$0" cscript //nologo "$2" >"$1" 2>&1 & }
until grep -q "^$3" "$1"; do kill -0 $! 2>/dev/null || exit 1; sleep 0.05; done)",
                                   launcher.string(), (prefix / "opensu-session.log").string(),
                                   fileio::pathInWine(sessionHolder(prefix)),
                                   std::string{sessionReady}},
                         .stop = {(runner.wine.parent_path() / "wineserver").string(), "-k"},
                         .environment = std::move(environment)};
}

/// Proton `runner`'s session, in a container the games' umu-run join.
SharedSession protonSession(const Runner& runner, const fs::path& prefix, const fs::path& umuRun,
                            const fs::path& dataDir) {
    std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
    std::ranges::move(protonEnvironment(runner, dataDir, "", umu::unknownGameId),
                      std::back_inserter(environment));
    return heldSession(runner, prefix, umuRun, std::move(environment));
}

/// Takes the prefix `place` over from Proton for openSU's own build.
bool adoptPrefix(const std::string& place, std::string& failure) {
    return proton_prefix::adopt(place, failure);
}

/// openSU's own Wine build's session, which takes the prefix over from Proton first.
SharedSession ownBuildSession(const Runner& runner, const fs::path& prefix) {
    SharedSession session =
        heldSession(runner, prefix, runner.wine, {"WINEPREFIX=" + prefix.string()});
    // Wine starts its drivers before it has written them, so the start that sets a prefix up has no
    // controllers; the session is held by the one after.
    // It also writes its stamp first, so one cut short is told by openSU's own mark and done again.
    // `wineboot` returns after five minutes with the setup still going; `wineserver -w` waits on.
    session.start.at(2) =
        R"(stamp="$WINEPREFIX/.update-timestamp" unfinished="$WINEPREFIX/.opensu-setup"
if [ ! -e "$stamp" ] || [ -e "$unfinished" ]; then
  : >"$unfinished" && rm -f "$stamp"
  "$0" wineboot; "${0}server" -w; rm -f "$unfinished"
fi
)" + session.start.at(2);
    session.ready = adoptPrefix;
    return session;
}

/// What plain Wine `runner` gets beside the prefix for the game of `gameId`. Proton's Wine, which
/// openSU's own build is, finds its fixes for a game by these two.
std::vector<std::string> plainEnvironment(const Runner& runner, std::string_view gameId) {
    if (const fs::path build = android::buildOf(runner.wine); !build.empty()) {
        return android::environment(build);
    }
    std::vector<std::string> environment = missingAddOns(runner);
    if (isOwnBuild(runner.wine) && gameId != umu::unknownGameId &&
        gameId.starts_with(umuIdPrefix)) {
        const std::string app{gameId.substr(umuIdPrefix.size())};
        environment.insert(environment.end(), {"SteamAppId=" + app, "SteamGameId=" + app});
    }
    // The Mac's runner carries an OpenGL drawn through Metal, taken in place of macOS's own.
    const fs::path opengl = runner.wine.parent_path().parent_path() / "lib/winemetalgl";
    if (std::error_code error; fs::is_directory(opengl, error)) {
        environment.push_back("WINEDLLPATH_PREPEND=" + opengl.string());
    }
    return environment;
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
            runners.push_back(Runner{
                .name = name,
                .wine = entry.path() / "bin" / "wine",
                .origin = isOwnBuild(entry.path() / "bin" / "wine") ? Origin::OpenSUWine : origin});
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
    SharedSession session{.key = choice.fumarolePrefix.string(),
                          .start = verb("start"),
                          .stop = verb("stop"),
                          .environment = std::move(environment)};
    if (isOwnBuild(runner.wine)) {
        session.ready = adoptPrefix;
    }
    // Proton's start does more to a prefix than fumarole can tell from outside.
    if (runner.proton.empty()) {
        session.gate = "FUMAROLE_PREFIX_GATE";
    }
    return session;
}

/// The session `game` shares with the other games of `prefix` under `runner`, not launched yet;
/// `gameId` picks the fixes a fumarole prefix's starts with. Nothing for a plain Wine without a
/// wineserver of its own, or with `failure` when the prefix cannot be written.
std::optional<SharedSession> sessionOf(const Game& game, const Runner& runner, const Choice& choice,
                                       const fs::path& prefix, std::string_view gameId,
                                       std::string& failure) {
    if (!android::buildOf(runner.wine).empty()) {
        return std::nullopt;
    }
    // Another build than `runner` here is one whose update the start waits for.
    lucent::info("wine", "the session of {} runs under {}; Proton build that last set it up: {}",
                 prefix.string(), runner.name,
                 proton_prefix::lastBuild(prefix).filename().string());
    if (game.fromFumarole) {
        return fumaroleSession(game, runner, choice, gameId);
    }
    if (runner.proton.empty() && !isOwnBuild(runner.wine)) {
        return prefixSession(runner, prefix);
    }
    if (!writeSessionHolder(prefix, failure)) {
        return std::nullopt;
    }
    if (runner.proton.empty()) {
        return ownBuildSession(runner, prefix);
    }
    return protonSession(runner, prefix, choice.umuRun, choice.dataDir);
}

/// Whether `runner` is a Proton build with fixes for games in it: GE-Proton, not Valve's.
bool hasProtonFixes(const Runner& runner) {
    std::error_code error;
    return !runner.proton.empty() && fs::is_directory(runner.proton / "protonfixes", error);
}

/// Gives `game`'s launch the fix openSU's own build or GE-Proton `runner` has for `gameId`: its
/// arguments, and the prefix's part to the session it starts in. What its environment gets.
std::vector<std::string> applyFix(Game& game, const Runner& runner, const Choice& choice,
                                  const fs::path& prefix, std::string_view gameId) {
    const bool own = isOwnBuild(runner.wine);
    if (!own && (choice.protonFixes.empty() || !hasProtonFixes(runner))) {
        return {};
    }
    const fs::path root = runner.wine.parent_path().parent_path();
    const std::string_view store = isGameStore(game.source) ? umuStore(game.source) : "";
    game_fixes::Fix fix = game_fixes::read(own ? game_fixes::carriedBy(root) : choice.protonFixes,
                                           store, gameId, std::thread::hardware_concurrency());
    if (game.fromFumarole && !fix.arguments.empty()) {
        game.launch.args.emplace_back("--");
    }
    std::ranges::copy(fix.arguments, std::back_inserter(game.launch.args));
    std::string failure;
    if (game.launch.shared) {
        std::vector<std::string>& once = game.launch.shared->once;
        bool noted = false;
        if (own) {
            noted = game_fixes::applyOnce(root, prefix, gameId, fix.setup, once, failure);
        } else {
            std::vector<std::string> environment{"WINEPREFIX=" + prefix.string()};
            std::ranges::move(protonEnvironment(runner, choice.dataDir, store, fix.id),
                              std::back_inserter(environment));
            noted = game_fixes::applyOnceThroughProton(
                choice.umuRun, environment, game.installFolder, prefix, fix, once, failure);
        }
        if (!noted) {
            lucent::warn("wine", "the fix of {} is not put in its prefix: {}", game.title, failure);
        }
    }
    if (!fix.id.empty()) {
        lucent::info("wine", "{} gets the fix of {}", game.title, fix.id);
    }
    if (!game.fromFumarole) {
        std::ranges::copy(fix.programs, std::back_inserter(fix.left));
    }
    for (const std::string& left : fix.left) {
        lucent::warn("wine", "the fix of {} asks for what openSU does not do: {}", game.title,
                     left);
    }
    return std::move(fix.environment);
}

/// Whether openSU runs `game` under Wine: a Windows GOG, Epic or plugin's install, an added `.exe`
/// or a Steam game fumarole installed.
bool runsUnderWine(const Game& game) {
    return (isGameStore(game.source) || game.source == Source::Own || game.source.info().plugin ||
            game.fromFumarole) &&
           game.windowsInstall && !game.launch.empty();
}

bool hasEntry(const fs::path& path) {
    std::error_code error;
    return fs::exists(fs::symlink_status(path, error));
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

namespace {

/// `prefix`, or the one beside it when Proton made it and `runner` is another's plain Wine.
fs::path besideProtons(const fs::path& prefix, const Runner& runner) {
    // A prefix openSU's own build runs in is its own, whoever made it.
    const bool stays = !runner.proton.empty() || isOwnBuild(runner.wine);
    return stays || !proton_prefix::made(prefix) ? prefix : plainWinePrefix(prefix);
}

/// Has every Wine find the player's saves and the games' settings in `root`, `home` itself or the
/// prefix beside it for another processor's Wine.
void keepPlayersFiles(const fs::path& home, const fs::path& root) {
    namespace shared = lucent::wine_prefix;
    // A running game's folders stay as they are.
    if (shared::is_in_use(home) || shared::is_in_use(root)) {
        return;
    }
    const std::string login = shared::login();
    shared::make_user_folders(home / "drive_c" / "users", login);
    if (root != home) {
        shared::share_folders(home, root, login);
    }
    for (const fs::path& other : shared::other_prefixes(home, root)) {
        shared::carry_game_keys(other, root);
    }
}

} // namespace

bool isOwnBuild(const fs::path& wine) {
    return wine.parent_path().parent_path().filename().string().starts_with(ownBuildName);
}

std::string displayName(std::string_view name) {
    if (name.starts_with(ownBuildName)) {
        return OPENSU_DISPLAY_NAME " Wine " + std::string{name.substr(ownBuildName.size())};
    }
    if (name.starts_with(android::buildName)) {
        return "Wine " + std::string{name.substr(android::buildName.size())};
    }
    if (constexpr std::string_view arm64 = "wine-arm64-"; name.starts_with(arm64)) {
        std::string commits{name.substr(arm64.size())};
        for (const std::string_view part : {"-fex-", "-dxmt-"}) {
            if (const std::size_t at = commits.find(part); at != std::string::npos) {
                commits.replace(at, part.size(), "-");
            }
        }
        return "Wine arm64 " + commits;
    }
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
        if (!android::showsInWindow(build.name)) {
            continue;
        }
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
    if (!search.lutrisBuilds.empty()) {
        addNew(runners, buildsIn(search.lutrisBuilds, Origin::Lutris, any));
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
    return launch::resolveExecutable("umu-run", search.executablePath);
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
    const fs::path picked = pickOf(choice, gameId);
    if (!picked.empty()) {
        const Reason reason = choice.pins.contains(gameId) ? Reason::Pinned : Reason::Picked;
        if (const auto found = std::ranges::find(choice.found, picked, &Runner::wine);
            found != choice.found.end()) {
            return Resolved{.runner = *found, .reason = reason};
        }
        return Resolved{
            .runner = Runner{.name = isOwnBuild(picked)
                                         ? picked.parent_path().parent_path().filename().string()
                                         : picked.string(),
                             .wine = picked,
                             .proton = protonOf(picked)},
            .reason = reason};
    }
    if (std::optional<Resolved> ours = firstOf(choice, {Origin::OpenSU}, Reason::OpenSUGeProton)) {
        return ours;
    }
    if (std::optional<Resolved> steam =
            firstOf(choice, {Origin::SteamTools, Origin::Steam}, Reason::SteamProton)) {
        return steam;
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
        std::ranges::move(plainEnvironment(runner, gameId), std::back_inserter(environment));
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

fs::path prefixUnder(const fs::path& prefix, const Runner& runner) {
    return lucent::wine_prefix::prefix_for(besideProtons(prefix, runner), runner.wine);
}

fs::path prefixInUse(const Choice& choice, const Game& game) {
    const std::optional<Runner> runner = runnerOf(choice, game.id);
    return runner ? prefixUnder(prefixFor(choice.dataDir, game, choice.own), *runner) : fs::path{};
}

ReadyPrefix readyPrefix(const fs::path& prefix, const Runner& runner) {
    const bool proton = !runner.proton.empty();
    const bool madeByProton = proton_prefix::made(prefix);
    const fs::path runsIn = besideProtons(prefix, runner);
    const fs::path into = proton ? wineSavesCopy(prefix) : plainWinePrefix(prefix);
    const bool copy = proton ? hasEntry(prefix / "system.reg") && !madeByProton && !hasEntry(into)
                             : runsIn == into && !hasEntry(into / "drive_c" / "users");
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
    std::string failure = error ? error.message() : "";
    fs::path root = runsIn;
    // Android has the one Wine.
    if (failure.empty() && android::buildOf(runner.wine).empty()) {
        try {
            root = lucent::wine_prefix::prefix_for(runsIn, runner.wine);
            keepPlayersFiles(runsIn, root);
        } catch (const std::runtime_error& refused) {
            failure = refused.what();
        }
    }
    return {.prefix = std::move(root),
            .refusal = failure.empty() ? ""
                                       : "Could not prepare the Wine prefix for " +
                                             displayName(runner.name) + ": " + failure};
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
                           " is no longer installed; pick another in Settings › Runners › Wine",
                .environment = {}};
    }
    if (!runner->proton.empty() && choice.umuRun.empty()) {
        return {.refusal = displayName(runner->name) +
                           " needs umu-launcher, which is not installed; pick another runner in "
                           "Settings › Runners › Wine",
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
            const fs::path build = android::buildOf(runner->wine);
            if (!android::placeDxvk(build, choice.fumarolePrefix, failure)) {
                return {.refusal =
                            "Could not prepare the Wine prefix for " + game.title + ": " + failure,
                        .environment = {}};
            }
            environment = plainEnvironment(*runner, gameId);
            // fumarole itself keeps Wine from asking for Mono and Gecko, and leaves .NET on for the
            // games that brought it.
            if (build.empty()) {
                std::erase_if(environment, [](const std::string& entry) {
                    return entry.starts_with("WINEDLLOVERRIDES=");
                });
            } else {
                // The Activity joins the prefix before fumarole starts anything in it.
                environment.push_back("WINEPREFIX=" + choice.fumarolePrefix.string());
            }
            lucent::info("wine", "{} runs under {} through fumarole", game.title, runner->name);
        } else {
            // umu-run starts Proton's launcher, which puts DXVK and VKD3D-Proton in place;
            // fumarole keeps its own prefix and gives umu-run its WINEPREFIX.
            game.launch.args.insert(game.launch.args.end(), {"--wrapper", choice.umuRun.string()});
            environment = protonEnvironment(*runner, choice.dataDir, "", gameId);
            lucent::info("wine", "{} runs under {} through fumarole and umu-run, GAMEID {}",
                         game.title, runner->name, gameId);
        }
        std::ranges::move(applyFix(game, *runner, choice, choice.fumarolePrefix, gameId),
                          std::back_inserter(environment));
        if (std::string swaps = game_fixes::programSwaps(choice.programSwaps, game.sourceId);
            !swaps.empty()) {
            lucent::info("wine", "{} passes over its launcher: {}", game.title, swaps);
            environment.push_back("FUMAROLE_PROGRAM_SWAPS=" + std::move(swaps));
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
    if (own || game.launch.ask) {
        // The player's own .exe, or what a plugin names: the runner starts it, nothing in between.
        Invocation invocation =
            invocationOf(*runner, prefix, choice.umuRun, choice.dataDir, "", gameId);
        if (game.launch.ask) {
            game.launch.askedUnder = invocation.command;
        } else {
            game.launch.args.insert(game.launch.args.begin(), game.launch.program);
            game.launch.args.insert(game.launch.args.begin(), invocation.command.begin() + 1,
                                    invocation.command.end());
            game.launch.program = invocation.command.front();
        }
        std::ranges::move(applyFix(game, *runner, choice, prefix, gameId),
                          std::back_inserter(invocation.environment));
        lucent::info("wine", "{} runs under {} in {}", game.title, runner->name, prefix.string());
        return {.refusal = {}, .environment = std::move(invocation.environment)};
    }
    if (runner->proton.empty()) {
        game.launch.args.insert(game.launch.args.end(), {"--wine", runner->wine.string(),
                                                         "--wine-prefix", prefix.string()});
        lucent::info("wine", "{} runs under {} in {}", game.title, runner->name, prefix.string());
        std::vector<std::string> environment = plainEnvironment(*runner, gameId);
        std::ranges::move(applyFix(game, *runner, choice, prefix, gameId),
                          std::back_inserter(environment));
        return {.refusal = {}, .environment = std::move(environment)};
    }
    Invocation invocation =
        invocationOf(*runner, prefix, choice.umuRun, choice.dataDir, umuStore(game.source), gameId);
    game.launch.args.insert(game.launch.args.end(),
                            {"--no-wine", "--wrapper", shellWord(invocation.command.front())});
    std::ranges::move(applyFix(game, *runner, choice, prefix, gameId),
                      std::back_inserter(invocation.environment));
    lucent::info("wine", "{} runs under {} through umu-run in {}, GAMEID {}", game.title,
                 runner->name, prefix.string(), gameId);
    return {.refusal = {}, .environment = std::move(invocation.environment)};
}

namespace {

/// Whether the plain Wine `wine` updates `prefix`, which the Proton build `last` set up last if
/// any, at its next start there. Not where it makes a prefix of its own beside it first.
bool plainWineUpdates(const fs::path& prefix, const fs::path& last, const fs::path& wine) {
    std::error_code error;
    return last.empty() && !proton_prefix::made(prefix) && android::buildOf(wine).empty() &&
           fs::exists(prefix / "system.reg", error) &&
           lucent::wine_prefix::prefix_for(prefix, wine) == prefix &&
           lucent::wine_prefix::needs_update(prefix, wine);
}

} // namespace

std::vector<PrefixUpdate> prefixUpdates(const std::vector<Game>& games, const Choice& choice) {
    std::vector<PrefixUpdate> updates;
    for (const fs::path& prefix : {sharedPrefix(choice.dataDir), choice.fumarolePrefix}) {
        const Game* game = prefix.empty() ? nullptr : gameIn(prefix, games, choice);
        const std::optional<Runner> runner =
            game == nullptr ? std::nullopt : runnerOf(choice, game->id);
        std::error_code error;
        if (!runner || !canRun(*runner, choice) || !fs::is_regular_file(runner->wine, error)) {
            continue;
        }
        const fs::path last = proton_prefix::lastBuild(prefix);
        const bool plain = runner->proton.empty() && !isOwnBuild(runner->wine);
        if (plain ? !plainWineUpdates(prefix, last, runner->wine)
                  : last.empty() || sameFolder(last, runner->proton)) {
            continue;
        }
        // No game starts, so none's fixes are applied.
        std::string failure;
        std::optional<SharedSession> session =
            sessionOf(*game, *runner, choice, prefix, umu::unknownGameId, failure);
        if (!session && failure.empty()) {
            continue;
        }
        if (!session) {
            lucent::warn("wine", "{} cannot be updated for {}: {}", prefix.string(), runner->name,
                         failure);
            continue;
        }
        if (plain) {
            // winemac's own switch: its update window stays behind the player's.
            session->environment.emplace_back("WINEMAC_BACKGROUND=1");
        }
        updates.push_back(PrefixUpdate{
            .prefix = prefix, .from = last, .runner = *runner, .session = std::move(*session)});
    }
    return updates;
}

} // namespace opensu::library::wine
