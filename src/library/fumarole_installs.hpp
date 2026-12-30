// fumarole_installs — Steam games fumarole installed (`fumarole install`), one per build kept side
// by side, as `fumarole installed --json` lists them offline (app id, name, os, path, state). A
// complete install is a Steam game openSU starts with
// `fumarole launch <appid> --os <os>`, which signs in, syncs the app's cloud
// and runs it with fumarole's own steamclient, no Steam client running: a Windows build under Wine,
// this OS's own as it is (`fumaroleHostOs`). Also the account's owned games (`fumarole library
// --json`), which `fumarole install` puts here, and what its install prints.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "config/config.hpp"
#include "game.hpp"
#include "transfer.hpp"

namespace opensu::library::fumarole {

/// Whether one install, fumarole's or the Steam client's, is behind Steam's public branch.
struct InstallUpdate {
    std::string appId;
    std::filesystem::path folder;
    bool behind = false;
    /// The launch options Steam lets the player pick between; empty for fewer than two.
    std::vector<StartRoute> routes;
};

/// The installs in `fumarole updates --json`'s array; throws std::runtime_error when `text` is not
/// that array.
[[nodiscard]] std::vector<InstallUpdate> parseUpdates(std::string_view text);

/// fumarole has no Steam account kept: the player signed out, or never signed in.
class SignedOut : public std::runtime_error {
  public:
    SignedOut() : std::runtime_error{"fumarole is not signed in to Steam"} {
    }
};

/// The status fumarole exits with when Steam refuses, for now, a sign-in it accepted before.
inline constexpr int signInsRefusedStatus{75};
/// The status fumarole exits with when its sign-in ran out or was refused for a day.
inline constexpr int signInEndedStatus{77};
/// What the player is told then: the sign-in kept is good, so a new one would not help.
inline constexpr const char* signInsRefusedWords{
    "Steam is refusing sign-ins for now. Try again later."};

/// The status `fumarole launch` exits with when Steam did not make the game's program.
inline constexpr int programNotMadeStatus{76};
inline constexpr const char* programNotMadeWords{
    "Steam didn't make this game's program for this device. Try again later."};
/// The status it exits with when the player has yet to agree to that making.
inline constexpr int makeConsentStatus{78};

/// What the player reads for a line `fumarole launch` writes of a program Steam makes, empty once
/// it is made, or `WindowsGame` of Windows being set up; nothing for any other line.
[[nodiscard]] std::optional<std::string> parseLaunchStep(std::string_view line);

/// What the player is told when a launch finds the sign-in ended.
inline constexpr const char* signInEndedWords{
    "The Steam sign-in no longer works. Sign in to Steam again in Library › Add."};

/// The sign-in fumarole keeps is of no use now: Steam refuses it for a while
/// (`signInsRefusedStatus`), or it ended and only signing in again helps (`signInEndedStatus`).
class SignInRefused : public std::runtime_error {
  public:
    SignInRefused(const std::string& words, bool signInAgain)
        : std::runtime_error{words}, signInAgain_{signInAgain} {
    }
    [[nodiscard]] bool signInAgain() const noexcept {
        return signInAgain_;
    }

  private:
    bool signInAgain_;
};

/// The status fumarole exits with for a command it does not know.
inline constexpr int unknownCommandStatus = 2;

/// What to say when the fumarole at `program` lacks a command openSU needs.
[[nodiscard]] std::string olderWords(const std::filesystem::path& program);

/// The fumarole at `program` is from before `fumarole library`.
class TooOld : public std::runtime_error {
  public:
    explicit TooOld(const std::filesystem::path& program)
        : std::runtime_error{olderWords(program)} {
    }
};

/// What `fumarole library --json` says of the account in one sign-in.
struct AccountLibrary {
    /// The owned games fumarole can install here (`parseOwned`), and their list as JSON.
    std::vector<Game> owned;
    std::string ownedList;
    std::vector<InstallUpdate> updates;
};

/// The one Wine prefix fumarole keeps for its games in its data directory `dataDir`; empty for an
/// empty one.
[[nodiscard]] std::filesystem::path prefixIn(const std::filesystem::path& dataDir);

/// Where fumarole is on this machine.
struct Installs {
    /// The `fumarole` program; empty when there is none, and then nothing is read.
    std::filesystem::path program;
    /// fumarole's data directory (`$XDG_DATA_HOME/fumarole`).
    std::filesystem::path dataDir;

    /// openSU's own (`Config::fumarole`), else `fumarole` on the executable path, with its data in
    /// `Config::fumaroleDataDir`.
    [[nodiscard]] static Installs find(const config::Config& config);

    /// Each game with a complete install of a build that runs here (`parseInstalled`); nothing,
    /// logged, when fumarole cannot list them. `listing`, when given, gets fumarole's list as it
    /// printed it, which changes whenever an install or update finishes.
    [[nodiscard]] std::vector<Game> games(std::string* listing = nullptr) const;

    /// Each install fumarole and the Steam client made here, checked against Steam's servers
    /// (`fumarole updates --json`, `parseUpdates`); nothing, logged, when fumarole cannot check.
    /// Throws `SignInRefused`.
    [[nodiscard]] std::optional<std::vector<InstallUpdate>> updates() const;

    /// The account's owned games, as Steam games not installed here that `fumarole install`
    /// installs, and the update check of `updates`, in one sign-in. Throws `SignInRefused`,
    /// `SignedOut` when fumarole keeps no account, `TooOld`, else std::runtime_error with
    /// fumarole's own error when it cannot list or prints something unreadable.
    [[nodiscard]] AccountLibrary library() const;

    /// The Steam account fumarole keeps (`fumarole auth --status`, offline): its name, else
    /// nothing, also when fumarole is not installed.
    [[nodiscard]] std::optional<std::string> account() const;

    /// The account's Steam web login, the `steamLoginSecure` cookie `fumarole web-session`
    /// prints; a secret, never logged. Nothing when fumarole is not signed in or cannot be reached.
    /// Throws `SignInRefused`.
    [[nodiscard]] std::optional<std::string> webLogin() const;

    /// The Steam sign-in fumarole keeps, else the one this PC's Steam client saved, as one line
    /// of JSON (`fumarole auth --export`) another fumarole's `auth --import` takes; a secret, never
    /// logged. Nothing with why when there is none.
    [[nodiscard]] std::optional<std::string> exportedLogin(std::string& why) const;
};

/// The owned games with a Windows build, or this OS's own where fumarole installs it, in
/// `fumarole library --json`'s `owned` array, as `Installs::library`
/// lists them; throws std::runtime_error when `text` is not that array.
[[nodiscard]] std::vector<Game> parseOwned(std::string_view text);

/// How far an install is, from one line `fumarole install --json` prints: its progress event.
[[nodiscard]] std::optional<InstallProgress> installProgress(std::string_view line);

/// Why an install failed, from one line fumarole logs: its error.
[[nodiscard]] std::optional<std::string> installFailure(std::string_view line);

/// `game`, installed in its `installFolder`, launched by `fumarole launch` from `program`: a
/// `windows` install under the player's Wine, whose processes are named by their Windows path. The
/// launch knows the statuses above, and asks before Steam first makes a game's program.
void launchThrough(Game& game, const std::filesystem::path& program, bool windows);

/// Has the launch of `game`, one of `launchThrough`'s, leave Steam Cloud's copies as they are: a
/// tool's run must not replace the player's saves there.
void keepSavesHere(Game& game);

/// Steam's shared redistributables, which fumarole installs as an app but is no game.
inline constexpr std::uint64_t redistributablesAppId = 228980;

/// The games in `fumarole installed --json`'s array whose folder is there. A complete install of a
/// Windows build or this OS's own (`fumaroleHostOs`) is a Steam game
/// `program` launches with the build's `--os` (`fromFumarole`), once where both are kept, the
/// Windows one as this OS's own's `Game::otherBuild`; any other build, which fumarole cannot run
/// here, is only installed, for a Steam install it updated in place. Throws std::runtime_error when
/// `text` is not that array.
[[nodiscard]] std::vector<Game> parseInstalled(std::string_view text,
                                               const std::filesystem::path& program);

} // namespace opensu::library::fumarole
