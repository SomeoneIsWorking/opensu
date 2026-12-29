// steamgriddb — SteamGridDB's v2 API: a game's covers (grids) of a shape, and its wide art (heroes)
// and logos, found by its Steam app id or else by the search answer that is its title
// (`library::matchingTitle`), with the player's API key as a bearer token. The key goes only to the
// API's own origin; images come from where the API points, without it.
#pragma once

#include <cstdint>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "library/game.hpp"
#include "net/web_client.hpp"
#include "wide_art.hpp"

namespace opensu::artwork {

/// SteamGridDB's API root.
inline constexpr std::string_view steamGridDbApi = "https://www.steamgriddb.com/api/v2";

/// The shapes SteamGridDB's covers come in.
enum class CoverShape : std::uint8_t {
    /// 2:3, Steam's library portrait.
    Portrait,
    /// Steam's store capsule, about 2.1:1.
    Landscape,
    Square,
};

/// The shape a picture of `width` by `height` is nearest.
[[nodiscard]] CoverShape coverShapeOf(int width, int height) noexcept;

/// How a game is looked up: the game its shortcut names there, else its Steam app id when it has
/// one, else its title.
struct SteamGridDbGame {
    std::string steamAppId;
    std::string title;
    /// The game's own title, for a port whose name finds nothing; empty for any other game.
    std::string portOf{};
    /// SteamGridDB's own number for the game, asked first; empty when none is named.
    std::string gameId{};
};

/// How `game` is looked up: by the Steam app a store game is matched to, by the title of the
/// libretro name a ROM is matched to, otherwise by title.
[[nodiscard]] SteamGridDbGame steamGridDbGameOf(const library::Game& game);

/// The lookup as one line of text, which a fitted cover is kept with: a cover fitted for another
/// lookup is for another game.
[[nodiscard]] std::string lookupKey(const SteamGridDbGame& game);

/// One cover SteamGridDB offers.
struct SteamGridDbCover {
    /// SteamGridDB's id for the picture, which a choice is kept by.
    std::int64_t id{0};
    std::string url;
    /// A smaller copy, for a picker.
    std::string thumb;
    int width{0};
    int height{0};
};

class SteamGridDb {
  public:
    explicit SteamGridDb(std::string api = std::string{steamGridDbApi});

    /// The player's key; empty disconnects. Callable from any thread.
    void setKey(std::string key);
    [[nodiscard]] bool connected() const;
    /// Whether SteamGridDB refused the key set now.
    [[nodiscard]] bool refused() const;

    /// What a lookup came to.
    struct Covers {
        enum class Status : std::uint8_t {
            /// `covers` holds what SteamGridDB has, best first; empty when it has none.
            Listed,
            /// No key is set.
            Disconnected,
            /// The key was refused (401 or 403).
            Refused,
            /// The API could not be reached; `error` says why.
            Unreachable,
        };
        Status status{Status::Listed};
        std::vector<SteamGridDbCover> covers;
        std::string error;
    };

    /// `game`'s covers of `shape`, or of every shape: by Steam app id first, then by its
    /// title; none when SteamGridDB has other games alone. A requested `stop` ends the lookup as
    /// Unreachable.
    [[nodiscard]] Covers covers(const std::stop_token& stop, const net::WebClient& web,
                                const SteamGridDbGame& game, std::optional<CoverShape> shape) const;
    /// `game`'s wide art or logos, looked up as its covers are.
    [[nodiscard]] Covers wide(const std::stop_token& stop, const net::WebClient& web,
                              const SteamGridDbGame& game, WidePicture picture) const;

  private:
    /// The SteamGridDB game called `title`: `id` empty when none is.
    struct Found;
    [[nodiscard]] Found gameCalled(const net::WebClient& web, const std::string& title,
                                   const std::string& key, const std::stop_token& stop) const;
    /// The `data` of the API's answer to `path`, or the status it came to.
    struct Data;
    [[nodiscard]] Data call(const net::WebClient& web, const std::string& path,
                            const std::string& key, const std::stop_token& stop) const;
    /// One of the API's listings and what it is narrowed by: "/grids", "?dimensions=600x900".
    struct Listing {
        std::string path;
        std::string query;
    };
    [[nodiscard]] Covers lookUp(const std::stop_token& stop, const net::WebClient& web,
                                const SteamGridDbGame& game, const Listing& listing) const;
    [[nodiscard]] Covers listed(const net::WebClient& web, const std::string& by,
                                const Listing& listing, const std::string& key,
                                const std::stop_token& stop) const;

    std::string api_;
    mutable std::mutex mutex_;
    std::string key_;
    mutable bool refused_{false};
};

} // namespace opensu::artwork
