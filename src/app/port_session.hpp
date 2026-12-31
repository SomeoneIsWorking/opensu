// port_session — openSU's side of the options and quick saves a fan port with the SDK (sdk/port)
// shows: a socket for each game started here (`port::PortLink`), what a running port says of
// itself, and, for one that is closed, the options it last gave with the changes made since, which
// it gets as it starts again (`<data>/ports/<game>.json`). The port keeps its options and its saves
// itself.
#pragma once

#include <chrono>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "library/game.hpp"
#include "port/port_link.hpp"
#include "ui/setting_row.hpp"

namespace opensu::app {

class PortSession {
  public:
    using Act = port::PortLink::Act;
    /// Tells the player something; `error` marks a refusal.
    using Say = std::function<void(const std::string& text, bool error)>;

    /// The sockets go in `sockets`, what is kept of each port in `folder`.
    PortSession(std::filesystem::path sockets, std::filesystem::path folder, Say say);

    /// Makes the socket for `game`'s launch, which goes straight into the online game `start`: the
    /// `NAME=value` for its environment, or nothing where there is none to make.
    [[nodiscard]] std::optional<std::string> begin(const library::Game& game,
                                                   std::optional<port::Go> start = {});
    void ended(const library::Game& game);
    /// Once a loop pass: keeps the options the running ports give, and says how requests came out
    /// and what changed in their online games.
    void service();

    /// What can be saved and loaded in `game` now; nothing unless it runs with the SDK.
    [[nodiscard]] std::optional<port::Saves> saves(const library::Game& game) const;
    /// Asks `game` to save or load; false when it does not run with the SDK.
    bool act(const library::Game& game, Act act);

    /// How a `Suspend` came out.
    struct Suspension {
        std::string gameId;
        std::string title;
        /// Why it was not done; empty when the port wrote down where the game is.
        std::string refused{};
        /// It was done a while ago, and the port still runs.
        bool stillOpen{false};
    };
    /// Those since the last call.
    [[nodiscard]] std::vector<Suspension> takeSuspensions();
    /// When `game`, closed since, suspended itself; its next start goes on from there.
    [[nodiscard]] std::optional<std::chrono::system_clock::time_point>
    suspendedAt(const library::Game& game) const;
    /// Every game that is suspended and does not run, by id, with when.
    [[nodiscard]] std::map<std::string, std::chrono::system_clock::time_point> suspended() const;
    /// Has the next start of `game` begin as always.
    void startFresh(const library::Game& game);

    /// How `game`'s online game stands; nothing unless it runs and has online play.
    [[nodiscard]] std::optional<port::Online> online(const library::Game& game) const;
    /// The files a friend invited to `game`'s online game may be given; none but while it has a
    /// code.
    [[nodiscard]] port::Share share(const library::Game& game) const;
    /// Where files a host gave under `name`, a game's id or another, are kept: a folder, and theirs
    /// in it.
    [[nodiscard]] std::pair<std::filesystem::path, std::string>
    givenPlace(const std::string& name) const;
    /// Has `game` host, join or leave; false when it does not run or has no online play.
    bool go(const library::Game& game, port::Go go);

    /// `game`'s mods as it sees them, in the order they load in: the running port's, else those it
    /// last told of with what was changed since. Nothing for a game that never told of any.
    [[nodiscard]] std::optional<std::vector<port::ModState>> mods(const library::Game& game) const;
    /// Changes them now, or at the next start of a game that is closed; for one that tells of
    /// its mods.
    void setMods(const library::Game& game, port::ModChanges changes);
    /// openSU put mods in the folder of `game` or took some away.
    void modsPlaced(const library::Game& game);

    /// `game`'s options under its name, with the sections as headings; nothing for a game that
    /// never gave any. The rows are `ui::copyRowId`'s.
    [[nodiscard]] std::optional<ui::SettingsCategory> rowsOf(const library::Game& game) const;
    /// Whether the row `id` (without its game) is one of these.
    [[nodiscard]] static bool owns(std::string_view id);
    /// Moves the option of row `id` `step` places on, a press being 0.
    void step(const library::Game& game, std::string_view id, int step);
    /// Puts the slider of row `id` at `level`.
    void setLevel(const library::Game& game, std::string_view id, int level);

  private:
    /// What is kept of a port.
    struct Kept {
        std::string name;
        std::vector<port::Option> options;
        /// Made while it was closed.
        std::vector<port::Change> changes;
        std::optional<std::vector<port::ModState>> mods{};
        port::ModChanges modChanges{};
        /// When it suspended itself, in seconds since 1970; nothing once it went on.
        std::optional<std::int64_t> suspended{};

        bool operator==(const Kept&) const = default;
    };
    struct Running {
        std::unique_ptr<port::PortLink> link;
        /// The changes it gets as it connects; nothing once it did.
        std::optional<std::vector<port::Change>> waiting;
        port::ModChanges modsWaiting{};
        std::string title;
        /// It was started to go on from where it suspended itself, and has not told that it does.
        bool resumes{false};
        /// When one asked to suspend itself should have told how that ended.
        std::optional<std::chrono::steady_clock::time_point> suspendBy{};
        /// When one that suspended itself should have closed.
        std::optional<std::chrono::steady_clock::time_point> closeBy{};
        /// When a port started into an online game should have connected; nothing once it did.
        std::optional<std::chrono::steady_clock::time_point> startBy;
        /// Its online game as the player was last told of it.
        port::Online told;
    };

    [[nodiscard]] std::filesystem::path fileOf(const std::string& gameId) const;
    [[nodiscard]] const Kept& keptOf(const std::string& gameId) const;
    void keep(const std::string& gameId, Kept kept);
    /// The options as they are now: the running port's, else those kept.
    [[nodiscard]] std::vector<port::Option> optionsOf(const std::string& gameId) const;
    void set(const library::Game& game, const port::Option& option, port::Value value);
    void tell(const std::string& gameId, Running& running);
    void tellOnline(Running& running, const std::optional<port::PortLink::State>& state) const;

    std::filesystem::path sockets_;
    std::filesystem::path folder_;
    Say say_;
    std::map<std::string, Running, std::less<>> running_;
    /// Each port's file as last read or written.
    mutable std::map<std::string, Kept, std::less<>> kept_;
    std::vector<Suspension> suspensions_;
    unsigned launches_{0};
};

} // namespace opensu::app
