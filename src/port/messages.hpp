// messages — what openSU and a fan port with the SDK (sdk/port) tell each other as plain values,
// read from the lines of sdk/port/contract.schema.json. A field that is missing or of another kind
// makes the line `Broken`; one that is unknown is left out of account.
#pragma once

#include <cstdint>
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
    /// Why not, in the port's words; empty for none given.
    std::string reason;
    /// When the last one was made, in seconds since 1970.
    std::optional<std::int64_t> saved;

    bool operator==(const Saves&) const = default;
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
[[nodiscard]] nlohmann::json changeJson(const Change& change);
[[nodiscard]] Change readChange(const nlohmann::json& change);

} // namespace opensu::port
