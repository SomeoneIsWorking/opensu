// steam — reads a local Steam installation: which apps exist, whether they are
// installed, what artwork exists, and when they were last played.
//
// It never talks to the Steam client and never writes.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "fumarole_installs.hpp"
#include "game.hpp"
#include "steam_copy_picks.hpp"

namespace opensu::library::steam {

/// How long after a failed listing of fumarole's owned games it is asked again.
inline constexpr std::chrono::seconds ownedRetryAfter{std::chrono::minutes{2}};

/// How long fumarole is not asked again after Steam refused its sign-in: each try is one more
/// sign-in, and the refusal seen lasted between 20 and 100 minutes.
inline constexpr std::chrono::seconds refusedRetryAfter{std::chrono::minutes{30}};

/// One place Steam keeps games.
struct LibraryFolder {
    std::filesystem::path path;
    /// Identifies the physical library. Steam assigns the same value to two
    /// mount points of one drive, which would otherwise duplicate every game.
    std::string contentId;
    /// The apps Steam records in it, app id to bytes on disk; empty in the legacy layout.
    std::map<std::string, std::uint64_t> apps;

    bool operator==(const LibraryFolder&) const = default;
};

/// Where an installed app's update stands, by its manifest.
struct AppUpdate {
    /// Steam has a newer build to apply before the app counts as up to date.
    bool pending{false};
    /// How Steam's last update of it ended (EAppUpdateError); 0 when it went well.
    long long result{0};
};

/// Reads a local Steam installation.
class Library {
  public:
    /// Finds the usable install roots. When `explicit` is non-empty it is
    /// authoritative — the caller asked for exactly those — otherwise the
    /// standard locations are probed.
    [[nodiscard]] static Library discover(const std::filesystem::path& home,
                                          const std::vector<std::filesystem::path>& explicitRoots);

    /// The install roots in use.
    [[nodiscard]] const std::vector<std::filesystem::path>& roots() const noexcept {
        return roots_;
    }

    /// Every library folder, across all roots.
    [[nodiscard]] std::vector<LibraryFolder> libraryFolders() const;

    /// Lists every app the installation knows about, installed or not.
    [[nodiscard]] std::vector<Game> list() const;

    /// True when the app's manifest says it is fully installed with no update pending.
    [[nodiscard]] bool installed(std::string_view appId) const;

    /// The update of `appId`; nothing without a readable manifest.
    [[nodiscard]] std::optional<AppUpdate> update(std::string_view appId) const;

    /// The app's manifest in whichever library holds it; nothing once Steam has removed the app.
    [[nodiscard]] std::optional<std::filesystem::path> manifestOf(std::string_view appId) const;

  private:
    std::vector<std::filesystem::path> roots_;
};

/// A Provider over a discovered installation and fumarole's installs: a game Steam has installed
/// stays Steam's, one only fumarole installed starts through fumarole. With no Steam here, or
/// with Steam added through fumarole, the account's other owned games fumarole can install are
/// listed too, not installed (asked once, and again on `askAnew`). Throws when there is neither
/// Steam nor fumarole, which the catalog reports as a problem rather than a failure, and when
/// fumarole is to list the account's games and cannot (not signed in), which the catalog reports as
/// needing the player.
class Provider final : public library::Provider {
  public:
    /// Without `steamClient` (a run that starts and attaches to no Steam), the games Steam
    /// installed launch through fumarole when it is here. `throughFumarole`: Steam is added
    /// through fumarole, so its owned games are listed beside Steam's. `ownedKept`: where the
    /// last good list of the owned games is kept, for a listing that fails; empty keeps none.
    /// `picks`: the games whose fumarole copy is taken where Steam has its own too; it outlives
    /// the provider, and without it Steam's is.
    Provider(Library library, fumarole::Installs fumarole, bool steamClient,
             bool throughFumarole = false, std::filesystem::path ownedKept = {},
             const CopyPicks* picks = nullptr);

    [[nodiscard]] Source source() const override {
        return Source::Steam;
    }
    [[nodiscard]] std::vector<Game> list(const std::stop_token& stop) override;
    /// `ownedRetryAfter` while the owned games are the last good list kept for a failed listing;
    /// what is left of `refusedRetryAfter` while Steam refuses sign-ins.
    [[nodiscard]] std::optional<std::chrono::seconds> listAgainIn() const override;
    /// That Steam refuses the sign-in, or that fumarole is too old, while it is so.
    [[nodiscard]] std::optional<Notice> notice() const override;
    /// With Steam added through fumarole, whose session lists them.
    [[nodiscard]] bool hasFriends() const override;
    /// The next listing asks fumarole again for the owned games and for the updates.
    void askAnew() override;

  private:
    Library library_;
    fumarole::Installs fumarole_;
    bool steamClient_;
    bool throughFumarole_;
    std::filesystem::path ownedKept_;
    const CopyPicks* picks_;
    /// fumarole's owned games, asked on the first listing that lists them, again while the last
    /// ask failed (`ownedStale_`) and when the player refreshes the library (`ownedAnew_`).
    std::optional<std::vector<Game>> owned_;
    bool ownedStale_{false};
    bool ownedAnew_{false};
    /// fumarole's last update check, the install list it was asked for and when.
    std::optional<std::vector<fumarole::InstallUpdate>> updates_;
    std::string updatesListing_;
    std::chrono::steady_clock::time_point updatesAsked_;
    bool updatesAnew_{false};
    /// Until when fumarole is not asked what needs a sign-in, after Steam refused one; only the
    /// player's refresh or new sign-in asks sooner.
    std::optional<std::chrono::steady_clock::time_point> refusedUntil_;
    std::optional<Notice> notice_;

    /// Whether Steam refused a sign-in and `refusedUntil_` is still to come.
    [[nodiscard]] bool refusing() const;
    /// Tells the player of `refused` and waits `refusedRetryAfter`.
    void waitAfter(const fumarole::SignInRefused& refused);

    /// Marks each installed game behind as fumarole's update check says, asking it again when
    /// fumarole's install list (`listing`) changed, the last check is old or the player refreshes.
    void markUpdates(std::vector<Game>& games, const std::string& listing);
    /// Asks fumarole for the owned games and the update check of the installs in `listing`, in one
    /// sign-in; a failed ask keeps the last good list (this run's, else the one kept on disk) and
    /// is asked again, a sign-out forgets it.
    void askLibrary(const std::string& listing);
};

} // namespace opensu::library::steam