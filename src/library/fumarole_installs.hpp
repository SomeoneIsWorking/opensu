// fumarole_installs — Steam games fumarole installed (`fumarole install`), one per build kept side
// by side, as `fumarole installed --json` lists them offline (app id, name, os, path, state). A
// complete install is a Steam game openSU starts with
// `fumarole launch <appid> --os <os>`, which signs in, syncs the app's cloud
// and runs it with fumarole's own steamclient, no Steam client running: a Windows build under Wine,
// a macOS one as it is (`fumaroleOwnOs`). Also the account's owned games (`fumarole list --json`),
// which `fumarole install` puts here, and what its install prints.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "game.hpp"

namespace opensu::library::fumarole {

/// Whether one install, fumarole's or the Steam client's, is behind Steam's public branch.
struct InstallUpdate {
    std::string appId;
    std::filesystem::path folder;
    bool behind = false;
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
/// What the player is told then: the sign-in kept is good, so a new one would not help.
inline constexpr const char* signInsRefusedWords{
    "Steam is refusing sign-ins for now. Try again later."};

/// Steam refuses the sign-in fumarole keeps for now (`signInsRefusedStatus`).
class SignInsRefused : public std::runtime_error {
  public:
    SignInsRefused() : std::runtime_error{signInsRefusedWords} {
    }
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

    /// `fumarole` on `executablePath`, with its data in `dataDir` (`Config::fumaroleDataDir`).
    [[nodiscard]] static Installs find(const std::vector<std::filesystem::path>& executablePath,
                                       const std::filesystem::path& dataDir);

    /// Each game with a complete install of a build that runs here (`parseInstalled`); nothing,
    /// logged, when fumarole cannot list them. `listing`, when given, gets fumarole's list as it
    /// printed it, which changes whenever an install or update finishes.
    [[nodiscard]] std::vector<Game> games(std::string* listing = nullptr) const;

    /// Each install fumarole and the Steam client made here, checked against Steam's servers
    /// (`fumarole updates --json`, `parseUpdates`); nothing, logged, when fumarole cannot check.
    /// Throws `SignInsRefused`.
    [[nodiscard]] std::optional<std::vector<InstallUpdate>> updates() const;

    /// The account's owned games fumarole can install here (`parseOwned`), as Steam games not
    /// installed here that `fumarole install` installs; `listing`, when given, gets the list as
    /// fumarole printed it. Throws `SignInsRefused`, `SignedOut` when fumarole keeps no account,
    /// else std::runtime_error with fumarole's own error when it cannot list or prints an
    /// unreadable list.
    [[nodiscard]] std::vector<Game> owned(std::string* listing = nullptr) const;

    /// The Steam account fumarole keeps (`fumarole auth --status`, offline): its name, else
    /// nothing, also when fumarole is not installed.
    [[nodiscard]] std::optional<std::string> account() const;

    /// The account's Steam web login, the `steamLoginSecure` cookie `fumarole web-session`
    /// prints; a secret, never logged. Nothing when fumarole is not signed in or cannot be reached.
    /// Throws `SignInsRefused`.
    [[nodiscard]] std::optional<std::string> webLogin() const;

    /// The Steam sign-in fumarole keeps, else the one this PC's Steam client saved, as one line
    /// of JSON (`fumarole auth --export`) another fumarole's `auth --import` takes; a secret, never
    /// logged. Nothing with why when there is none.
    [[nodiscard]] std::optional<std::string> exportedLogin(std::string& why) const;
};

/// The owned games with a Windows build, or this OS's own where fumarole installs it, in
/// `fumarole list --json`'s array, as `Installs::owned`
/// lists them; throws std::runtime_error when `text` is not that array.
[[nodiscard]] std::vector<Game> parseOwned(std::string_view text);

/// How far an install is, from one line `fumarole install --json` prints: its progress event.
[[nodiscard]] std::optional<double> installProgress(std::string_view line);

/// Why an install failed, from one line fumarole logs: its error.
[[nodiscard]] std::optional<std::string> installFailure(std::string_view line);

/// `game`, installed in its `installFolder`, launched by `fumarole launch` from `program`: a
/// `windows` install under the player's Wine, whose processes are named by their Windows path. The
/// launch knows fumarole's `signInsRefusedStatus`.
void launchThrough(Game& game, const std::filesystem::path& program, bool windows);

/// Steam's shared redistributables, which fumarole installs as an app but is no game.
inline constexpr std::uint64_t redistributablesAppId = 228980;

/// The games in `fumarole installed --json`'s array whose folder is there. A complete install of a
/// Windows build or this OS's own where fumarole runs it (`fumaroleOwnOs`) is a Steam game
/// `program` launches with the build's `--os` (`fromFumarole`), this OS's own where both are kept;
/// any other build, which fumarole cannot run here, is only installed, for a Steam install it
/// updated in place. Throws std::runtime_error when `text` is not that array.
[[nodiscard]] std::vector<Game> parseInstalled(std::string_view text,
                                               const std::filesystem::path& program);

} // namespace opensu::library::fumarole
