// port: lets openSU show a fan port's options and do its quick saves (docs/design/port-sdk.md).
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
    /// Why not, for the player: "Not during a cutscene."
    std::string reason{};
    /// When the last quick save was made, in seconds since 1970.
    std::optional<std::int64_t> saved{};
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

  private:
    class Wire;

    void changed(const char* what);

    Port port_;
    std::unique_ptr<Wire> wire_;
};

} // namespace opensu::port
