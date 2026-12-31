// messages — what openSU and a fan port with the SDK (sdk/port) tell each other as plain values,
// read from the lines of sdk/port/contract.schema.json. A field that is missing or of another kind
// makes the line `Broken`; one that is unknown is left out of account.
#pragma once

#include <cstdint>
#include <filesystem>
#include <map>
#include <optional>
#include <stdexcept>
#include <string>
#include <variant>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace opensu::port {

/// The contract version openSU speaks.
inline constexpr int contractVersion = 1;

/// A line that does not hold to the contract.
class Broken : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

struct Switch {
    bool on{false};

    bool operator==(const Switch&) const = default;
};
struct Choice {
    struct Item {
        std::string id;
        std::string label;

        bool operator==(const Item&) const = default;
    };
    std::string picked;
    std::vector<Item> items;

    bool operator==(const Choice&) const = default;
};
struct Number {
    double value{0};
    double minimum{0};
    double maximum{0};
    double step{1};
    std::string unit;

    bool operator==(const Number&) const = default;
};

/// One row of a port's own settings.
struct Option {
    std::string id;
    std::string section;
    std::string name;
    std::string description;
    bool restart{false};
    std::variant<Switch, Choice, Number> value;

    bool operator==(const Option&) const = default;
};

/// What a row is set to: a switch, a choice's id or a number.
using Value = std::variant<bool, std::string, double>;

struct Change {
    std::string id;
    Value value;

    bool operator==(const Change&) const = default;
};

/// What of a port's quick saves can be done now.
struct Saves {
    bool save{false};
    bool load{false};
    bool undoLoad{false};
    /// It can write down where the game is and close.
    bool suspend{false};
    /// Why not, in the port's words; empty for none given.
    std::string reason{};
    /// When the last one was made, in seconds since 1970.
    std::optional<std::int64_t> saved{};

    bool operator==(const Saves&) const = default;
};

/// A port's online game. The port owns the connection: its code is shown and passed on, never read,
/// and never logged.
struct Online {
    enum class State : unsigned char { Idle, Waiting, Connecting, Playing, Ended };
    State state{State::Idle};
    /// The newest code to give to a friend; empty for none.
    std::string code;
    /// In it now, this one counted.
    int players{0};
    /// Why it ended, in the port's words; empty for no fault.
    std::string failure;
    /// The same again may work.
    bool retry{false};

    bool operator==(const Online&) const = default;
};

/// The files a port's makers let its players give to a friend in the online game.
struct Share {
    struct Files {
        /// Whole, with the files' paths inside it.
        std::filesystem::path folder;
        std::vector<std::string> files;

        bool operator==(const Files&) const = default;
    };
    /// What the online game needs beside the port.
    Files content;
    /// The port itself, with the one of its files that starts it.
    Files port;
    std::string program;

    bool operator==(const Share&) const = default;
};

/// What is asked of a port's online play, or where it starts.
struct Go {
    /// Resume only as a start: where the port was when it suspended itself.
    enum class Way : unsigned char { Host, Join, Leave, Resume };
    Way way{Way::Host};
    /// To join with.
    std::string code;
    /// The folder with the files the host gave for it; empty for none.
    std::filesystem::path given{};

    bool operator==(const Go&) const = default;
};

/// A mod as its game sees it. The game keeps which are on.
struct ModState {
    /// The name of its file or folder where the mods lie.
    std::string id;
    bool on{false};
    /// Why it does not load, in the game's words; empty when it does.
    std::string problem{};

    bool operator==(const ModState&) const = default;
};

/// What a game is asked to change of its mods.
struct ModChanges {
    /// By id; the others stay as they are.
    std::map<std::string, bool> on{};
    /// Every mod in the order they load in; empty to leave it.
    std::vector<std::string> order{};

    [[nodiscard]] bool empty() const {
        return on.empty() && order.empty();
    }
    bool operator==(const ModChanges&) const = default;
};

/// What openSU tells a port as it greets it.
struct Greeting {
    /// The options changed while it was closed, and its mods.
    std::vector<Change> options{};
    ModChanges mods{};
    /// The online game it goes straight into, or where it was suspended.
    std::optional<Go> start{};
};

struct Hello {
    std::string name;
    std::string version;

    bool operator==(const Hello&) const = default;
};

/// The value `option` has.
[[nodiscard]] Value valueOf(const Option& option);
/// Gives `option` the value `value`; false when it does not take it.
bool assign(Option& option, const Value& value);

[[nodiscard]] Hello readHello(const nlohmann::json& result);
/// The rows of an `options` or `set` result, or of `optionsJson`.
[[nodiscard]] std::vector<Option> readOptions(const nlohmann::json& result);
[[nodiscard]] nlohmann::json optionsJson(const std::vector<Option>& options);
[[nodiscard]] Saves readSaves(const nlohmann::json& result);
[[nodiscard]] Online readOnline(const nlohmann::json& result);
[[nodiscard]] Share readShare(const nlohmann::json& result);
/// The mods of a `mods` or `set_mods` result, in the order they load in.
[[nodiscard]] std::vector<ModState> readMods(const nlohmann::json& result);
[[nodiscard]] nlohmann::json modsJson(const std::vector<ModState>& mods);
[[nodiscard]] nlohmann::json modChangesJson(const ModChanges& changes);
[[nodiscard]] ModChanges readModChanges(const nlohmann::json& changes);
/// Gives `mods` what `changes` say, as a game does.
void apply(std::vector<ModState>& mods, const ModChanges& changes);
/// The parameters of a `join`.
[[nodiscard]] nlohmann::json joinJson(const Go& go);
/// `go` as `hello` carries it, for a port to start into.
[[nodiscard]] nlohmann::json startJson(const Go& go);
/// Why a port did not do the start its `hello` carried; empty when it did.
[[nodiscard]] std::string readStartRefusal(const nlohmann::json& result);
[[nodiscard]] nlohmann::json changeJson(const Change& change);
[[nodiscard]] Change readChange(const nlohmann::json& change);

} // namespace opensu::port
