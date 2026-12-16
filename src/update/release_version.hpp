// release_version — a version as openSU's builds and releases spell it, `v0.7.2` or
// `0.7.2-15-gabc1234-dirty`, in the order releases come.
#pragma once

#include <compare>
#include <optional>
#include <string_view>

namespace opensu::update {

struct ReleaseVersion {
    int major{0};
    int minor{0};
    int patch{0};
    /// Commits after the tag (`git describe`'s count); 0 for the tag itself.
    int after{0};

    auto operator<=>(const ReleaseVersion&) const = default;
};

/// `text` as a version: an optional `v`, MAJOR.MINOR.PATCH, then optionally `-N` and whatever
/// follows it; nothing for another spelling.
[[nodiscard]] std::optional<ReleaseVersion> releaseVersionOf(std::string_view text);

} // namespace opensu::update
