// gog_art — the pictures gamesdb, GOG's public game database, names for a release.
#pragma once

#include <string>
#include <string_view>

namespace opensu::artwork {

struct GogImage {
    /// "vertical_cover", "background" or "logo".
    std::string_view picture;
    /// The size; empty for the whole picture.
    std::string_view formatter;
    std::string_view extension;
};

/// The URL of `image` in the release answer `body`; empty when the answer has none.
[[nodiscard]] std::string gogImageUrl(std::string_view body, const GogImage& image);

} // namespace opensu::artwork
