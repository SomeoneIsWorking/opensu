// messages — what openSU and a program plugin tell each other, as plain values
// (sdk/plugin/contract.schema.json). `messages.cpp` reads them from the contract's JSON and refuses
// what the contract does not allow.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json_fwd.hpp>

namespace opensu::plugin::program {

/// The contract version openSU speaks.
inline constexpr int contractVersion = 1;

/// The plugin did not hold to the contract: it did not start, died, fell silent or wrote something
/// that is not in it.
class Broken : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// The plugin says why it did not do what was asked, in words for the player.
class Refused : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

/// The request ended early: openSU or the player stopped it.
class Cancelled : public std::runtime_error {
  public:
    using std::runtime_error::runtime_error;
};

struct Hello {
    int contract{0};
    std::string id;
    std::string version;
    std::vector<std::string> capabilities;
};

/// A game as the plugin lists it.
struct ListedGame {
    std::string id;
    std::string title;
    bool installed{false};
    std::string version{};
    /// The version an update brings; empty without one.
    std::string update{};
    /// An https address; empty for none.
    std::string cover{};
    /// The game it is another version of; empty for none.
    std::string versionOf{};
};

struct Listing {
    std::vector<ListedGame> games;
    /// When the plugin says it is worth reading again; nothing when it does not say.
    std::optional<std::chrono::seconds> againAfter{};
};

/// What starts a game.
struct StartCommand {
    std::string program;
    std::vector<std::string> args;
    std::filesystem::path folder;
    /// "NAME=value".
    std::vector<std::string> environment;
};

struct Progress {
    std::string text;
    std::uint64_t done{0};
    /// 0 while unknown.
    std::uint64_t total{0};
};

struct Question {
    enum class Kind : std::uint8_t { Choice, File };
    struct Choice {
        std::string id;
        std::string label;
        bool operator==(const Choice&) const = default;
    };

    Kind kind{Kind::Choice};
    std::string text;
    std::vector<Choice> choices{};
    /// Lower case, without the dot; none for any file.
    std::vector<std::string> extensions{};
    /// Files known to be right.
    std::vector<std::string> sha256{};
    /// The game whose file is wanted; empty for none.
    std::string game{};
    /// The system it is for, as its ROM folder is named; empty for any.
    std::string system{};

    bool operator==(const Question&) const = default;
};

// Each throws `Broken` for what the contract does not allow.
[[nodiscard]] Hello readHello(const nlohmann::json& result);
[[nodiscard]] Listing readList(const nlohmann::json& result);
/// The game an install, update or uninstall left.
[[nodiscard]] ListedGame readChanged(const nlohmann::json& result);
[[nodiscard]] StartCommand readStart(const nlohmann::json& result);
[[nodiscard]] Progress readProgress(const nlohmann::json& progress);
[[nodiscard]] Question readQuestion(const nlohmann::json& question);
/// Throws the error `error` describes.
[[noreturn]] void throwError(const nlohmann::json& error);

} // namespace opensu::plugin::program
