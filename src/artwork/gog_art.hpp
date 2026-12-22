// gog_art — the pictures gamesdb, GOG's public game database, names for a release.
#pragma once

#include <string>
#include <string_view>

namespace opensu::artwork {

/// The URL of `picture` ("vertical_cover", "background", "logo") in the release answer `body`, in
/// the size `formatter` names (empty for the whole picture) as `extension`; empty when the answer
/// has none.
[[nodiscard]] std::string gogImageUrl(std::string_view body, std::string_view picture,
                                      std::string_view formatter, std::string_view extension);

} // namespace opensu::artwork
