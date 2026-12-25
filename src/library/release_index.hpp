// release_index — the newest releases of everything openSU downloads from GitHub, in one file that
// `tools.release_index` makes and publishes. GitHub's API answers 60 requests an hour for a whole
// network; the file is no API request, and openSU needs only the one.
#pragma once

#include <chrono>
#include <cstdint>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "net/kept_listings.hpp"

namespace opensu::library::roms {

/// Where the index is published.
inline constexpr std::string_view releaseIndexAddress =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu/release-index/releases.json";

/// An older index is not believed: whatever makes it has stopped.
inline constexpr std::chrono::days indexLasts{3};

/// The API's answer for `api`, as the index `text` holds it; nothing when it has none, is no index
/// or was made more than `indexLasts` before `now` (Unix time).
[[nodiscard]] std::optional<std::string> indexedRelease(std::string_view text,
                                                        const std::string& api, std::int64_t now);

/// The published index's answer for the API address `api`; nothing when the index cannot answer.
[[nodiscard]] std::optional<std::string> publishedRelease(const std::stop_token& stop,
                                                          const net::KeptListings& listings,
                                                          const std::string& address,
                                                          const std::string& api);

} // namespace opensu::library::roms
