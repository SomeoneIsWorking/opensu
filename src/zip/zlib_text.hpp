// zlib_text — a zlib stream (RFC 1950) of unknown length turned back into its bytes.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::zip {

/// Nothing when `data` is no whole zlib stream or inflates to more than `maxSize` bytes.
[[nodiscard]] std::optional<std::string> inflateZlib(std::string_view data, std::size_t maxSize);

} // namespace opensu::zip
