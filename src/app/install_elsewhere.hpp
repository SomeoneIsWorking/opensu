// install_elsewhere — installing a game on a paired device from this one, as the player sees it:
// which devices in reach could install a game (`lan::RemoteInstalls`), the question before it is
// asked for, the rows a game's page and Downloads show of it, the licence agreement a device passes
// on to be answered here, and how each install ended. Main loop only.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "gpu2d/ui/navigator.hpp"

#include "audio/sdl_sound_player.hpp"
#include "downloads_board.hpp"
#include "lan/remote_installs.hpp"
#include "library/game.hpp"
#include "peer_question.hpp"
#include "ui/game_details.hpp"

namespace opensu::app {

class InstallElsewhere {
  public:
    using Host = lan::RemoteInstalls::Host;
    using Job = lan::RemoteInstalls::Job;

    struct Hooks {
        /// The paired devices' side; null while LAN is off.
        std::function<lan::RemoteInstalls*()> remote;
        /// Every version of `game` the library lists.
        std::function<std::vector<library::Game>(const library::Game& game)> versions;
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Shows row `key` in Downloads.
        std::function<void(const std::string& key)> openDownloads;
        /// Whether a game has the screen, over which no question goes.
        std::function<bool()> gameRunning;
        /// What a game's page or a device's list shows of these installs changed.
        std::function<void()> changed;
    };

    InstallElsewhere(gpu2d::ui::Navigator& navigator, audio::SdlSoundPlayer& sounds, Hooks hooks)
        : navigator_{navigator}, sounds_{sounds}, question_{navigator, sounds},
          hooks_{std::move(hooks)} {
    }

    /// The rows of `game`'s page: each install of it under way on a paired device, then the device
    /// that could install it, or one row for a choice of several.
    [[nodiscard]] std::vector<ui::ElsewhereInstall> rowsFor(const library::Game& game);
    /// One of those rows was picked: asks before installing on `deviceId`, which one when it is
    /// empty, or shows an install under way in Downloads.
    void pick(const library::Game& game, const std::string& deviceId);

    /// Asks the player whether to install `title`, `gameId` on `host`, there.
    void confirm(const Host& host, const std::string& gameId, const std::string& title);
    /// Asks `host` to install its game `gameId`.
    void install(const Host& host, const std::string& gameId, const std::string& title);
    /// Shows how the install of `gameId` on `hostId` goes: its licence question, else its row in
    /// Downloads.
    void show(const std::string& hostId, const std::string& gameId);

    /// A game on a paired device.
    struct Target {
        Host host;
        std::string gameId;
        std::string title;
    };
    /// `game`, by id or title, among what the device `device`, by id or name, could install;
    /// nothing with `why`.
    [[nodiscard]] std::optional<Target> named(const std::string& device, const std::string& game,
                                              std::string& why) const;

    /// A device in reach that lets this one install games there.
    struct Device {
        Host host;
        /// How many games it could install; nothing until it answered.
        std::optional<std::size_t> games;
    };
    [[nodiscard]] std::vector<Device> devices() const;

    /// The installs as Downloads lists them, and Cancel on one by its row's id.
    [[nodiscard]] std::vector<CopyLook> downloads() const;
    void cancel(const std::string& id);
    /// The installs asked for, as last read.
    [[nodiscard]] const std::vector<Job>& jobs() const noexcept {
        return jobs_;
    }
    /// The install of `gameId` on `hostId`, or null.
    [[nodiscard]] const Job* jobOf(const std::string& hostId, const std::string& gameId) const;

    /// Reads what changed, tells how installs ended and asks the licence questions passed on.
    void service();

  private:
    /// A host's list as library games, made again when the list is.
    struct Shelf {
        lan::RemoteInstalls::Games from;
        std::vector<library::Game> games;
    };

    /// `game` on a paired device that has not installed it: the install under way there, or none.
    struct There {
        Target target;
        const Job* job{};
    };
    /// Every device with an install of `game` under way or that could install it, by name.
    [[nodiscard]] std::vector<There> thereOf(const library::Game& game);
    /// `hostId`'s list as library games.
    [[nodiscard]] const std::vector<library::Game>&
    shelfOf(const lan::RemoteInstalls::Offer& offer);
    void tell(const Job& job) const;
    void askLicence();

    gpu2d::ui::Navigator& navigator_;
    audio::SdlSoundPlayer& sounds_;
    PeerQuestion question_;
    Hooks hooks_;
    std::vector<Job> jobs_;
    std::uint64_t seen_{0};
    std::map<std::string, Shelf> shelves_;
    /// The install whose licence is asked about now, and the one answered last while its device
    /// still shows it waiting.
    std::string asking_;
    std::string answered_;
};

/// The id of the install of `gameId` on `hostId`, as Downloads' rows carry it.
[[nodiscard]] std::string elsewhereId(const std::string& hostId, const std::string& gameId);
/// "Installing on Fedora · 42%".
[[nodiscard]] std::string installingText(const InstallElsewhere::Job& job);

} // namespace opensu::app
