// port: lets openSU show a fan port's options, do its quick saves and start its online games
// (docs/design/port-sdk.md).
// Fill a `Port`, keep a `Link` while the port runs and call `poll` once a frame. Started without
// openSU, on Windows or on Android, the link stays closed and `poll` does nothing.
#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

namespace opensu::port {

/// The contract version this library speaks.
inline constexpr int contractVersion = 1;
/// Names the socket openSU made for this start.
inline constexpr const char* socketVariable = "OPENSU_PORT_SOCKET";

struct Switch {
    bool on{false};
};
struct Choice {
    struct Item {
        std::string id;
        std::string label;
    };
    std::string picked;
    std::vector<Item> items;
};
struct Number {
    double value{0};
    double minimum{0};
    double maximum{0};
    double step{1};
    /// Shown behind the number, as "%"; empty for none.
    std::string unit{};
};

/// A row of the port's own settings.
struct Option {
    /// Never changes between versions, since openSU keeps a change for the next start by it.
    std::string id;
    /// The heading it stands under, in the port's own words; the rows of one follow each other.
    std::string section;
    std::string name;
    std::variant<Switch, Choice, Number> value;
    std::string description{};
    /// The port has to be started again for it.
    bool restart{false};
};

/// What a row is set to: a switch, a choice's id or a number.
using Value = std::variant<bool, std::string, double>;

struct Saves {
    /// What can be done right now.
    bool save{false};
    bool load{false};
    bool undoLoad{false};
    bool suspend{false};
    /// Why not, for the player: "Not during a cutscene."
    std::string reason{};
    /// When the last quick save was made, in seconds since 1970.
    std::optional<std::int64_t> saved{};
};

/// The port's online game. The port owns the connection; openSU shows the code and passes on what
/// the player pastes.
struct Online {
    enum class State : unsigned char {
        Idle,
        /// For a friend; a host may play on meanwhile.
        Waiting,
        Connecting,
        Playing,
        /// Told until the next one.
        Ended,
    };
    State state{State::Idle};
    /// The newest code to give to a friend; empty for none. The side that joins has one when the
    /// host needs its reply.
    std::string code{};
    /// In it now, this one counted.
    int players{0};
    /// Why it ended, for the player: "The friend plays another version."
    std::string failure{};
    /// The same again may work.
    bool retry{false};
};

/// A mod of the port.
struct Mod {
    /// The name of its file or folder where the mods lie (mods.schema.json).
    std::string id;
    bool on{false};
    /// Why it does not load, for the player; empty when it does.
    std::string problem{};
};

/// What a friend invited from openSU may be given for the online game: only files the port's makers
/// may give away, never one taken from a commercial disc, ROM or install.
struct Share {
    struct Files {
        /// The whole path of the folder they are in.
        std::string folder{};
        /// Paths inside it, with `/` between.
        std::vector<std::string> files{};
    };
    /// What this online game needs beside the port: mods, levels, settings.
    Files content{};
    /// The port itself, for a friend without it, where all of it is free; what it still needs from
    /// a disc or ROM is the friend's own to bring.
    Files port{};
    /// The one of `port.files` that starts it, with no arguments.
    std::string program{};
};

/// Thrown by a callback that could not do it; the text is shown to the player.
class Refused : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// What the port can do. Every callback runs inside `poll`; one left empty is a thing it lacks.
struct Port {
    std::string name;
    std::string version;
    std::function<std::vector<Option>()> options{};
    /// Sets the row `id` and keeps it where the port keeps its settings. The value is one the row
    /// allows: a listed choice, or a number within the range.
    std::function<void(const std::string& id, const Value& value)> set{};
    std::function<Saves()> saves{};
    std::function<void()> save{};
    std::function<void()> load{};
    std::function<void()> undoLoad{};
    /// A port that can suspend itself fills both. They only ask, and may throw `Refused`; the port
    /// does it when its game can, and calls `suspendDone` or `resumeDone`. `suspend` asks to write
    /// where the game is to the port's own folder and to close, `resume` to go back there; that one
    /// comes in the first `poll`, before the first frame.
    std::function<void()> suspend{};
    std::function<void()> resume{};
    /// A port with online play fills these four. `host` and `join` go into the online game with no
    /// menu on the way. They may come in the first `poll`, before the first frame, and `join` to a
    /// host with a friend's reply.
    std::function<Online()> online{};
    std::function<void()> host{};
    std::function<void(const std::string& code)> join{};
    std::function<void()> leave{};
    /// Asked whenever there is a code to give.
    std::function<Share()> share{};
    /// Before `join`, on the friend's side: `folder` holds the files the host shared, at the same
    /// paths, and keeps them until the next ones come. Copy what is to stay.
    std::function<void(const std::string& folder)> receive{};
    /// Looks at the folder of the mods again and gives them in the order they load in. openSU puts
    /// mods there while the port runs, and asks after each.
    std::function<std::vector<Mod>()> mods{};
    /// Turns the mod `id` on or off, and keeps that where the port keeps it.
    std::function<void(const std::string& id, bool on)> turnMod{};
    /// Keeps the order the mods load in; only for a port where it matters. One that is not named
    /// loads after them.
    std::function<void(const std::vector<std::string>& ids)> orderMods{};
};

class Link {
  public:
    /// Connects to the openSU that started the port, and waits for its first line, half a second
    /// at most, so that the first `poll` sets what the player changed while the port was closed.
    explicit Link(Port port);
    ~Link();
    Link(const Link&) = delete;
    Link& operator=(const Link&) = delete;
    Link(Link&&) = delete;
    Link& operator=(Link&&) = delete;

    /// Answers what openSU asked since the last call. Once a frame, on the thread that owns the
    /// settings and the saves; costs a lock when nothing was asked.
    void poll();
    /// The port's own menu changed a row.
    void optionsChanged();
    /// What `saves` answers is no longer what it was.
    void savesChanged();
    /// What `online` or `share` answers is no longer what it was: a code, a friend, an end.
    void onlineChanged();
    /// The port's own mod menu changed something.
    void modsChanged();
    /// The end of a `suspend`: where the game is lies on disk, and the port closes now. With
    /// `refused`, why it could not, for the player, and the game goes on.
    void suspendDone(const std::string& refused = {});
    /// The end of a `resume`: the game goes on from there. With `refused`, why it could not, for
    /// the player; it stays suspended for its next start. So does one that tells neither.
    void resumeDone(const std::string& refused = {});

  private:
    class Wire;

    void changed(const char* what);
    void ended(const char* what, const std::string& refused);

    Port port_;
    std::unique_ptr<Wire> wire_;
};

} // namespace opensu::port
