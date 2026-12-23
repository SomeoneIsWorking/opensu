// lan_drive — Play from <host>: a paired openSU's installed game played here, under this device's
// Wine, with its files read from the host as it asks for them (`lan::DriveMount`,
// `docs/plans/lan-game-drive.md`). The host's file list and the mount are made on a thread of their
// own; the game then starts as a games-folder game does, and the folder goes when it ends. What it
// writes beside its files and the blocks read stay here for its next start.
#pragma once

#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "lan/drive_mount.hpp"
#include "lan_door.hpp"
#include "library/game.hpp"
#include "observe/observable.hpp"

namespace opensu::app {

class LanDrive {
  public:
    struct Places {
        /// The blocks read from hosts.
        std::filesystem::path cache;
        /// What games wrote beside their files, and where they are mounted.
        std::filesystem::path data;
        /// The system's `fusermount3`; empty when it has none.
        std::filesystem::path helper;
    };
    struct Hooks {
        /// Tells the player something; `error` marks a refusal.
        std::function<void(const std::string& text, bool error)> say;
        /// Starts a game that is here now; false when it did not, having said why.
        std::function<bool(const library::Game& game)> launch;
        /// Ends the running game `id`, telling the player `why`.
        std::function<void(const std::string& id, const std::string& why)> end;
    };
    /// How each paired game asked for stands, by its id here: "Opening" or "Playing".
    using States = std::map<std::string, std::string, std::less<>>;

    LanDrive(std::shared_ptr<LanDoor> door, Places places, Hooks hooks);
    ~LanDrive();
    LanDrive(const LanDrive&) = delete;
    LanDrive& operator=(const LanDrive&) = delete;
    LanDrive(LanDrive&&) = delete;
    LanDrive& operator=(LanDrive&&) = delete;

    /// Whether `game`, a paired host's, can be played from its files there, and how that stands,
    /// empty while it is not.
    [[nodiscard]] std::optional<std::string> state(const library::Game& game) const;
    [[nodiscard]] const observe::Observable<States>& states() const noexcept {
        return states_;
    }
    /// Opens `game`'s folder on its host and starts it once it is there; one open already is
    /// started again, which goes back to it while it runs.
    void play(const library::Game& game);
    /// Starts what was opened, and ends a game whose host was lost. Every frame, main loop only.
    void service();
    /// `game` ended: its folder goes when it was one of these.
    void ended(const library::Game& game);

  private:
    /// One game's folder here, from being asked for until the game ends.
    struct Drive {
        library::Game remote;
        /// What its places here are named by, the same each time.
        std::string key;
        std::unique_ptr<lan::DriveMount> mount;
        std::optional<library::Game> local;
        /// Why it could not be opened.
        std::string why;
    };
    /// What the threads leave for the loop.
    struct News {
        std::mutex mutex;
        std::unique_ptr<Drive> opened;
        /// Why each lost host was lost, by the drive's key.
        std::map<std::string, std::string> lost;
    };

    /// Lists and mounts `drive`'s folder and finds its program; `why` set when it cannot.
    static void open(Drive& drive, const std::shared_ptr<LanDoor>& door, const Places& places,
                     const std::shared_ptr<News>& news, const std::stop_token& stop);
    void note();

    std::shared_ptr<LanDoor> door_;
    Places places_;
    Hooks hooks_;
    observe::Observable<States> states_;
    std::shared_ptr<News> news_{std::make_shared<News>()};
    /// The one being opened, by its id.
    std::string opening_;
    /// Those playing, by the id their game runs under.
    std::map<std::string, std::unique_ptr<Drive>> playing_;
    /// Last, so it stops before what it reads goes.
    std::jthread opener_;
};

} // namespace opensu::app
