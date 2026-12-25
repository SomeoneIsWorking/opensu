// wide_art — where a store has a game's wide art, its logo and its wide cover: Steam's library hero
// and logo for a game known as a Steam app, gamesdb's background and logo for a GOG game, the key
// images an Epic game's metadata names.
#pragma once

#include <cstdint>
#include <optional>
#include <stop_token>
#include <string>
#include <vector>

#include "library/game.hpp"
#include "net/web_client.hpp"

namespace opensu::artwork {

struct RemoteSources;

/// A picture behind the shelf's words, or the words themselves.
enum class WidePicture : std::uint8_t {
    Hero,
    Logo,
};

/// Whether a home style shows wide art, and how large the screen it fills is.
enum class WideArt : std::uint8_t {
    None,
    Standard,
    /// The screen is taller than Steam's plain hero reaches.
    Large,
};

/// Where each picture is tried, the best first.
struct WideArtUrls {
    std::vector<std::string> hero;
    std::vector<std::string> logo;

    [[nodiscard]] const std::vector<std::string>& of(WidePicture picture) const noexcept {
        return picture == WidePicture::Hero ? hero : logo;
    }
};

/// The Steam app whose art `game` takes: the one it is matched to, else the one it is.
[[nodiscard]] std::optional<std::uint32_t> wideArtApp(const library::Game& game);

/// Whether a store can have `game`'s wide art, without a key.
[[nodiscard]] bool storeHasWideArt(const library::Game& game);

/// What `game`'s store has, asking it; empty for a game of no store. Fails when it cannot be
/// reached.
[[nodiscard]] net::Result<WideArtUrls> storeWideArt(const std::stop_token& stop,
                                                    const net::WebClient& web,
                                                    const RemoteSources& sources,
                                                    const library::Game& game, WideArt size);

/// Whether a store can have a wide cover of `game`, a picture with its name on it.
[[nodiscard]] bool storeHasWideCover(const library::Game& game);

/// Where the wide cover of `game` is tried, the best first, asking its store; fails when it cannot
/// be reached.
[[nodiscard]] net::Result<std::vector<std::string>> storeWideCover(const std::stop_token& stop,
                                                                   const net::WebClient& web,
                                                                   const RemoteSources& sources,
                                                                   const library::Game& game);

} // namespace opensu::artwork
