// wine — how openSU runs a Windows GOG or Epic install, or a Windows `.exe` the player added:
// the Wine runner and the prefix.
//
// Every store game shares one prefix, `<data dir>/wine-prefix`, unless the player gave it its own,
// `<data dir>/wine-prefixes/<store>-<id>`; an added `.exe` always has its own (`own-<id>`). The
// runner is the game's pin, else the player's pick, else Automatic, the first that can run of: the
// newest GE-Proton openSU installed (`ge_proton`), the newest Proton in Steam's folders, what
// Lutris uses (`lutris`), system Wine. A launch never waits for a download. Discovery only reads
// Steam's and Lutris's folders. Steam's own games are left to Steam. Plain Wine runs the game
// itself; a Proton build runs it through `umu-run` (openSU's, else one on PATH, else
// Lutris's) with `PROTONPATH`, inside the Steam Linux Runtime umu keeps under openSU's data
// dir.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"
#include "lutris_wine.hpp"
#include "umu_database.hpp"

namespace opensu::library::wine {

/// A runner's name as the player reads it, from its folder or Lutris name: the CPU suffix
/// (`-x86_64`, `-aarch64`) and parentheses dropped, a space before the version
/// ("GE-Proton11-5-x86_64" is "GE-Proton 11-5", "Proton 9.0 (Beta)" is "Proton 9.0 Beta").
[[nodiscard]] std::string displayName(std::string_view name);

/// Who put a runner on this machine.
enum class Origin : std::uint8_t {
    /// openSU's own GE-Proton builds.
    OpenSU,
    /// openSU's own Wine build, which runs a Proton prefix with no umu (`isOwnBuild`).
    OpenSUWine,
    /// Added to Steam's `compatibilitytools.d` (GE-Proton and other third-party builds), by
    /// whatever put them there.
    SteamTools,
    /// Valve's Proton builds Steam installed into a library's `steamapps/common`.
    Steam,
    /// Lutris's `runners/wine`.
    Lutris,
    System,
};

/// One Wine or Proton build a Windows game can run under.
struct Runner {
    std::string name;
    /// Its Wine binary, which names the runner in the settings.
    std::filesystem::path wine;
    /// The Proton build's folder (the one holding `proton`); empty for plain Wine.
    std::filesystem::path proton{};
    Origin origin{Origin::System};

    bool operator==(const Runner&) const = default;
};

/// Whether `wine` belongs to openSU's own Wine build (`SomeoneIsWorking/wine-opensu`):
/// `<...>/wine-opensu-<GE-Proton's version>-<revision>/bin/wine`.
[[nodiscard]] bool isOwnBuild(const std::filesystem::path& wine);

/// Where runners may be.
struct Search {
    /// The directories searched for `wine`.
    std::vector<std::filesystem::path> executablePath;
    /// Steam install roots, each with its `compatibilitytools.d`.
    std::vector<std::filesystem::path> steamRoots;
    /// Steam library folders, each with its `steamapps/common`.
    std::vector<std::filesystem::path> steamLibraries;
    /// openSU's own GE-Proton folder (`ge_proton::runnersDir`); empty for none.
    std::filesystem::path managed{};
    /// Lutris's folders (`lutris::foldersOf`); empty for none.
    lutris::Folders lutris{};
};

/// Every runner found in Automatic's order: openSU's GE-Proton builds, the Proton builds in
/// Steam's `compatibilitytools.d` and `steamapps/common`, Lutris's Wine builds, each newest first,
/// then system Wine.
[[nodiscard]] std::vector<Runner> discover(const Search& search);

/// The `umu-run` a Proton build runs through: openSU's `managed` one, else `umu-run` on PATH,
/// else Lutris's; empty when there is none.
[[nodiscard]] std::filesystem::path umuRunOf(const std::filesystem::path& managed,
                                             const Search& search);

/// The runner Lutris uses for a game with no version of its own, among `found`: the newest
/// GE-Proton in a `compatibilitytools.d` for Lutris's "ge-proton", a build by name, or the system
/// Wine it names; nothing when it is not on this machine (Lutris would have umu download it).
[[nodiscard]] std::optional<Runner> lutrisDefault(const lutris::Folders& lutris,
                                                  const std::vector<Runner>& found);

/// The games the player gave a prefix of their own, by game id.
class OwnPrefixes {
  public:
    OwnPrefixes() = default;
    explicit OwnPrefixes(std::set<std::string> ids) : ids_{std::move(ids)} {
    }

    [[nodiscard]] bool contains(const std::string& gameId) const {
        return ids_.contains(gameId);
    }
    void set(const std::string& gameId, bool own);
    [[nodiscard]] const std::set<std::string>& ids() const noexcept {
        return ids_;
    }

    bool operator==(const OwnPrefixes&) const = default;

  private:
    std::set<std::string> ids_;
};

/// The prefix every game without its own shares.
[[nodiscard]] std::filesystem::path sharedPrefix(const std::filesystem::path& dataDir);

/// `game`'s own prefix: `<dataDir>/wine-prefixes/<key(store)>-<id>`, any character outside
/// `[A-Za-z0-9._-]` in the id made `_`.
[[nodiscard]] std::filesystem::path ownPrefix(const std::filesystem::path& dataDir,
                                              const Game& game);

/// The prefix `game` runs in: the one another launcher keeps it in (`Game::winePrefix`), else its
/// own for a game in `own` or one the player added.
[[nodiscard]] std::filesystem::path prefixFor(const std::filesystem::path& dataDir,
                                              const Game& game, const OwnPrefixes& own);

/// Whether the player picks `game`'s prefix, the shared one or its own: a GOG or Epic Windows
/// install. An added `.exe` always has its own, and fumarole picks the prefix of a game it runs.
[[nodiscard]] bool picksPrefix(const Game& game);

/// Where umu-launcher keeps the Steam Linux Runtime it fetches (`UMU_FOLDERS_PATH`), so nothing
/// lands in the player's own Steam or umu folders.
[[nodiscard]] std::filesystem::path umuFolders(const std::filesystem::path& dataDir);

/// What a Windows launch runs with.
struct Choice {
    /// The Wine binary of the runner the player picked; empty for Automatic.
    std::filesystem::path runner;
    /// The games pinned to a runner of their own: its Wine binary, by game id.
    std::map<std::string, std::filesystem::path> pins{};
    /// In Automatic's order (`discover`).
    std::vector<Runner> found;
    /// What Lutris uses (`lutrisDefault`).
    std::optional<Runner> lutris{};
    std::filesystem::path dataDir;
    OwnPrefixes own;
    /// The `umu-run` a Proton build needs (`umuRunOf`); empty when there is none.
    std::filesystem::path umuRun{};
    /// fumarole's own prefix (`fumarole::prefixIn`); empty when it is not known.
    std::filesystem::path fumarolePrefix{};
    /// The umu database a Proton launch takes its GAMEID from; null runs every game as `umu-0`.
    const umu::Database* umu{nullptr};
    /// The per-game fixes a GE-Proton launch gets (`game_fixes::shipped`); empty for none.
    std::filesystem::path protonFixes{};
};

/// Why a game runs under its runner.
enum class Reason : std::uint8_t {
    Pinned,
    Picked,
    OpenSUGeProton,
    SteamProton,
    Lutris,
    SystemWine
};

struct Resolved {
    Runner runner;
    Reason reason{Reason::Picked};
};

/// The runner game `gameId` launches with and why: its pin, else the player's pick (a binary not
/// found is taken as plain Wine), else Automatic's first that can run: openSU's newest
/// GE-Proton, Steam's newest Proton, Lutris's, system Wine, a Proton build only with a `umu-run`.
/// openSU's own Wine build runs only when picked or pinned. Nothing when none can. The one rule the
/// launch, the test and Settings' game counts share.
[[nodiscard]] std::optional<Resolved> resolve(const Choice& choice, const std::string& gameId);

/// `resolve`'s runner.
[[nodiscard]] std::optional<Runner> runnerOf(const Choice& choice, const std::string& gameId);

/// The Wine binary `gameId` is set to run with: its pin, else the player's pick; empty for
/// Automatic.
[[nodiscard]] std::filesystem::path pickOf(const Choice& choice, const std::string& gameId);

/// How a program runs under a runner in a prefix.
struct Invocation {
    /// What goes before the Windows program: `umu-run`, or the Wine binary.
    std::vector<std::string> command;
    /// `NAME=value` pairs the program's environment gets.
    std::vector<std::string> environment;
};

/// What umu-run needs to start a Proton build: `PROTONPATH`, `GAMEID` (`gameId`, which picks the
/// protonfixes), `STORE` (`store`, may be empty), `UMU_FOLDERS_PATH` under `dataDir`, and
/// `PROTON_VERB=run`: Proton's default verb waits for a running wineserver to exit first, so a
/// game would never join its prefix's session.
[[nodiscard]] std::vector<std::string> protonEnvironment(const Runner& runner,
                                                         const std::filesystem::path& dataDir,
                                                         std::string_view store,
                                                         std::string_view gameId);

/// The invocation of `runner` in `prefix`: plain Wine with `WINEPREFIX`; a Proton build through
/// `umuRun` with `WINEPREFIX` and `protonEnvironment`.
[[nodiscard]] Invocation invocationOf(const Runner& runner, const std::filesystem::path& prefix,
                                      const std::filesystem::path& umuRun,
                                      const std::filesystem::path& dataDir, std::string_view store,
                                      std::string_view gameId);

/// Where the saves of a prefix plain Wine made are copied before a Proton build first runs in it.
[[nodiscard]] std::filesystem::path wineSavesCopy(const std::filesystem::path& prefix);

/// Where plain Wine runs for a prefix Proton made: `<prefix>.plain-wine`.
[[nodiscard]] std::filesystem::path plainWinePrefix(const std::filesystem::path& prefix);

/// The prefix `runner` runs in for `prefix`: itself, or its `plainWinePrefix` for plain Wine when
/// Proton made it.
[[nodiscard]] std::filesystem::path prefixUnder(const std::filesystem::path& prefix,
                                                const Runner& runner);

/// The prefix `game` runs in under `choice`, made or not; empty when no runner can run it.
[[nodiscard]] std::filesystem::path prefixInUse(const Choice& choice, const Game& game);

/// The prefix a runner runs in, readied; `refusal` says why it could not be.
struct ReadyPrefix {
    std::filesystem::path prefix;
    std::string refusal;
};

/// Readies `prefix` (a game's or the test's) for `runner`. Proton upgrades a plain-Wine prefix in
/// place and umu links its `steamuser` folder to the player's, so the saves stay where the games
/// look; the first time, `drive_c/users`, `drive_c/ProgramData` and the registry files are copied
/// to `wineSavesCopy` as well. Plain Wine never runs in a prefix Proton made (umu's `pfx` link):
/// Proton links its build's DLLs into `system32`, which plain Wine can neither load once that
/// build is gone nor replace (`wineboot` fails with "file exists"), so it runs in
/// `plainWinePrefix`, which starts from a copy of the Proton prefix's `drive_c/users` and
/// `drive_c/ProgramData`. openSU's own Wine build runs in either: its session takes a Proton prefix
/// over first (`proton_prefix::adopt`).
[[nodiscard]] ReadyPrefix readyPrefix(const std::filesystem::path& prefix, const Runner& runner);

/// A launch prepared for its runner.
struct Prepared {
    /// Why it cannot run, in words for the player; empty when it can.
    std::string refusal;
    /// It cannot run because no runner is installed at all.
    bool noRunner{false};
    /// What the launch's environment gets.
    std::vector<std::string> environment;
};

/// Readies the launch of a GOG or Epic game whose install is a Windows build and makes its prefix:
/// `--wine <binary> --wine-prefix <prefix>` for plain Wine, `--no-wine --wrapper <umu-run>` and
/// umu's environment for a Proton build. An added `.exe` is started by the runner itself
/// (`invocationOf`); a Steam game fumarole installed gets `--wine <binary>`, fumarole keeping its
/// own prefix, and under a Proton build also `--wrapper <umu-run>` with `protonEnvironment`, so
/// Proton's launcher runs the game. A game in openSU's own prefix shares that prefix's session
/// (`LaunchSpec::shared`): plain Wine's wineserver, or a holder, through umu-run under Proton and
/// by itself under openSU's own Wine build. Any other game is left as it is.
[[nodiscard]] Prepared prepare(Game& game, const Choice& choice);

/// A prefix Proton updates when a session next starts in it.
struct PrefixUpdate {
    std::filesystem::path prefix;
    /// The Proton build that last set it up.
    std::filesystem::path from;
    /// The build its games run under now.
    Runner runner;
    /// The session its games share: joining it brings the prefix up to date.
    SharedSession session;
};

/// Which of the shared prefix and fumarole's another Proton build set up last than the one the
/// `games` there run under now (`resolve`; the games pinned to a runner decide only when all are).
/// openSU's own Wine build counts as another. A prefix that does not exist, that no Proton build
/// set up last, or whose games run under any other plain Wine is left out. Writes the session's
/// holder into a prefix it names.
[[nodiscard]] std::vector<PrefixUpdate> prefixUpdates(const std::vector<Game>& games,
                                                      const Choice& choice);

} // namespace opensu::library::wine
