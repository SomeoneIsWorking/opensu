// fumarole_workshop — what `fumarole workshop` is asked and answers: a game's Steam Workshop items
// as it lists them, how far a download is and how it ended, one JSON object a line, and the lines
// its `session` takes. The contract is fumarole's docs/workshop.md. Pure.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

namespace opensu::library::fumarole::workshop {

/// An item's files on this device; `Nothing` for a collection, which has none.
enum class ItemState : std::uint8_t { Nothing, Missing, Outdated, Installed };

struct Item {
    std::string id;
    std::string title;
    std::string description;
    std::string previewUrl;
    /// Further pictures.
    std::vector<std::string> previews;
    /// Steam's EResult for it: 1 is fine, anything else leaves the rest empty.
    int result{1};
    bool subscribed{false};
    bool collection{false};
    /// The items a collection holds, or the ones this item requires.
    std::vector<std::string> children;
    std::vector<std::string> tags;
    ItemState state{ItemState::Nothing};
    std::uint64_t size{0};
    /// Seconds since the epoch.
    std::int64_t created{0};
    std::int64_t updated{0};
    std::uint64_t subscribers{0};
    std::uint64_t votesUp{0};
    std::uint64_t votesDown{0};

    bool operator==(const Item&) const = default;
};

/// One page of items: `total` counts every match.
struct Items {
    std::uint32_t app{0};
    std::uint32_t page{1};
    std::uint64_t total{0};
    std::vector<Item> items;

    bool operator==(const Items&) const = default;
};

/// Steam took a change; the app's folder follows with `Progress` and `Synced`.
struct Changed {
    std::uint32_t app{0};
    std::vector<std::string> subscribed;
    std::vector<std::string> unsubscribed;
};

struct Progress {
    std::uint32_t app{0};
    std::string item;
    std::string title;
    std::uint64_t done{0};
    std::uint64_t total{0};
    std::uint64_t bytesPerSecond{0};

    bool operator==(const Progress&) const = default;
};

/// A round of downloads ended.
struct Synced {
    std::uint32_t app{0};
    std::size_t downloaded{0};
    struct Failed {
        std::string title;
        std::string reason;
        bool operator==(const Failed&) const = default;
    };
    std::vector<Failed> failed;
    /// Ended before its last item.
    bool stopped{false};
    /// Another round for the app follows.
    bool again{false};
    /// Why it could not be done at all; empty when it was.
    std::string error;

    bool operator==(const Synced&) const = default;
};

/// A command failed.
struct Error {
    std::string message;
};

using Event = std::variant<Items, Changed, Progress, Synced, Error>;

/// What one line of `fumarole workshop` says; nothing for a line that is none of its events.
[[nodiscard]] std::optional<Event> parseEvent(std::string_view line);

enum class Sort : std::uint8_t { Trend, Top, New, Updated, Subscribed, Match };

struct SortName {
    Sort sort;
    /// What `--sort` takes, and what the player reads.
    std::string_view key;
    std::string_view label;
};
/// `Match`, last, only makes sense with a text.
inline constexpr std::array sortNames{SortName{Sort::Trend, "trend", "Popular this week"},
                                      SortName{Sort::Top, "top", "Top rated"},
                                      SortName{Sort::New, "new", "Newest"},
                                      SortName{Sort::Updated, "updated", "Recently updated"},
                                      SortName{Sort::Subscribed, "subscribed", "Most subscribed"},
                                      SortName{Sort::Match, "text", "Best match"}};

/// How many items a page of a search holds.
inline constexpr std::uint32_t pageSize = 30;

struct Search {
    std::uint32_t app{0};
    std::string text;
    /// Empty for every tag.
    std::string tag;
    Sort sort{Sort::Trend};
    std::uint32_t page{1};

    bool operator==(const Search&) const = default;
};
[[nodiscard]] std::vector<std::string> wordsOf(const Search& search);

/// Whether fumarole has recorded Workshop items of `app` in its data directory.
[[nodiscard]] bool hasRecord(const std::filesystem::path& dataDir, std::uint32_t app);

/// How long ago fumarole wrote that record, which each sync does; nothing without one.
[[nodiscard]] std::optional<std::chrono::seconds> recordAge(const std::filesystem::path& dataDir,
                                                            std::uint32_t app);

} // namespace opensu::library::fumarole::workshop
