// named_art — the art an added game's shortcut names (`Game::boxArt`): the box art of a console
// game, `<system>/<title>` in libretro-thumbnails, or every picture of a store's game,
// `steam/<app id>/<title>` or `steamgriddb/<game id>/<title>`. The title, which says which game a
// port is, may be left out of the store forms.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::library {

struct NamedArt {
    enum class Kind : std::uint8_t { BoxArt, Steam, SteamGridDb };
    Kind kind{Kind::BoxArt};
    /// The system as a ROM folder of it is named, or the store's number for the game.
    std::string of;
    /// As written, a dump's tags and all; empty for a store's game with none.
    std::string title;
};

/// What `text` names; nothing when it is in none of the three forms.
[[nodiscard]] std::optional<NamedArt> namedArt(std::string_view text);

/// The game `text` names, without a dump's tags; empty when it names none.
[[nodiscard]] std::string namedArtTitle(std::string_view text);

} // namespace opensu::library
