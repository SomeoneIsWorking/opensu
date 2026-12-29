// source — where a game comes from, as a small value: it compares like a constant and reads what
// the source is and what openSU can do with its games from one descriptor (`SourceInfo`). The
// ones openSU knows are constants here, Epic among them though a plugin serves it; any other
// program plugin's is made by its host, which keeps the descriptor.
#pragma once

#include <array>
#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::library {

/// Where a game's cover is looked up when it is matched to no Steam app.
enum class CoverFrom : std::uint8_t {
    /// `sourceId` is a Steam app id.
    SteamApp,
    /// `artworkUrl` is the picture.
    Address,
    /// GOG's own service.
    Gog,
    /// libretro's box art, by the ROM's system and name.
    BoxArt,
    /// The player's pick, else a search by title.
    Added,
    /// The openSU it is on sends it.
    Host,
};

/// What a source is and what openSU does with its games.
struct SourceInfo {
    /// As settings, ids, folders and the LAN spell it; never changes.
    std::string_view key;
    /// The display name.
    std::string_view label;
    /// The icon's file under the assets folder; empty for a source shown by what runs its games.
    std::string_view icon{};
    /// Its place among the sources, and among one game's versions when nothing else orders them.
    int place{0};
    int versionPlace{0};
    CoverFrom cover{CoverFrom::Address};
    /// A store: it has each game once and lists the ones not installed too.
    bool store{false};
    /// openSU installs, updates and uninstalls its games.
    bool installs{false};
    /// An installed game's files can be checked and mended.
    bool verifies{false};
    /// A program plugin's games (`plugin::program::Programs`).
    bool plugin{false};
    /// What openSU does not know of its installs: they may ask the player anything.
    bool asks{false};
    /// A switch of its own in Integrations, under `key`.
    bool integration{false};
    /// For a plugin's that is not the store's own source: the key of the store its games are from;
    /// empty for every other source.
    std::string_view gamesOf{};
};

class Source {
  public:
    static const Source Steam;
    static const Source Epic;
    static const Source Gog;
    static const Source Rom;
    /// A game the player added from a file, or imported from Steam's shortcuts or Lutris.
    static const Source Own;
    /// A game on another openSU on the LAN that this one paired with.
    static const Source Remote;

    /// `info` has to outlive every copy, and be the only one of its key.
    constexpr explicit Source(const SourceInfo& info) noexcept : info_{&info} {
    }
    explicit Source(SourceInfo&&) = delete;

    [[nodiscard]] constexpr const SourceInfo& info() const noexcept {
        return *info_;
    }

    friend constexpr bool operator==(Source a, Source b) noexcept {
        return a.info_ == b.info_;
    }
    friend constexpr std::strong_ordering operator<=>(Source a, Source b) noexcept {
        const auto place = a.info_->place <=> b.info_->place;
        return place != 0 ? place : a.info_->key <=> b.info_->key;
    }

  private:
    const SourceInfo* info_;
};

inline constexpr SourceInfo steamInfo{.key = "steam",
                                      .label = "Steam",
                                      .icon = "icons/steam.svg",
                                      .place = 0,
                                      .versionPlace = 0,
                                      .cover = CoverFrom::SteamApp,
                                      .store = true,
                                      .installs = true,
                                      .verifies = true,
                                      .integration = true};
/// The plugin `epic`'s, which lists its games and does everything with them.
inline constexpr SourceInfo epicInfo{.key = "epic",
                                     .label = "Epic",
                                     .icon = "icons/epicgames.svg",
                                     .place = 1,
                                     .versionPlace = 2,
                                     .cover = CoverFrom::Address,
                                     .store = true,
                                     .installs = true,
                                     .plugin = true,
                                     .integration = true};
inline constexpr SourceInfo gogInfo{.key = "gog",
                                    .label = "GOG",
                                    .icon = "icons/gogdotcom.svg",
                                    .place = 2,
                                    .versionPlace = 1,
                                    .cover = CoverFrom::Gog,
                                    .store = true,
                                    .installs = true,
                                    .integration = true};
/// Where a plugin's source sits: after the stores, before the player's own.
inline constexpr int pluginPlace = 3;
inline constexpr SourceInfo romInfo{.key = "emulator",
                                    .label = "Emulator",
                                    .place = 4,
                                    .versionPlace = 5,
                                    .cover = CoverFrom::BoxArt};
inline constexpr SourceInfo ownInfo{
    .key = "own", .label = "Your games", .place = 5, .versionPlace = 4, .cover = CoverFrom::Added};
inline constexpr SourceInfo remoteInfo{.key = "lan",
                                       .label = "LAN",
                                       .place = 6,
                                       .versionPlace = 6,
                                       .cover = CoverFrom::Host,
                                       .integration = true};

inline constexpr Source Source::Steam{steamInfo};
inline constexpr Source Source::Epic{epicInfo};
inline constexpr Source Source::Gog{gogInfo};
inline constexpr Source Source::Rom{romInfo};
inline constexpr Source Source::Own{ownInfo};
inline constexpr Source Source::Remote{remoteInfo};

/// The sources openSU knows by itself, in their order.
inline constexpr std::array builtInSources{Source::Steam, Source::Epic, Source::Gog,
                                           Source::Rom,   Source::Own,  Source::Remote};

/// The source's display name.
[[nodiscard]] constexpr std::string_view label(Source source) noexcept {
    return source.info().label;
}
/// The source's name as keys spell it: "steam", "epic", "gog", "emulator", "own", "lan".
[[nodiscard]] inline std::string key(Source source) {
    return std::string{source.info().key};
}
/// The built-in source `text` spells; nothing for another text.
[[nodiscard]] constexpr std::optional<Source> sourceOfKey(std::string_view text) noexcept {
    for (const Source source : builtInSources) {
        if (source.info().key == text) {
            return source;
        }
    }
    return std::nullopt;
}

} // namespace opensu::library
