// zlib_text — text and saves compressed as a zlib (RFC 1950) or a gzip (RFC 1952) stream, and
// turned back into their bytes.
#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::zip {

/// Nothing when `data` is no whole zlib stream or inflates to more than `maxSize` bytes.
[[nodiscard]] std::optional<std::string> inflateZlib(std::string_view data, std::size_t maxSize);

/// The same for a gzip stream.
[[nodiscard]] std::optional<std::string> inflateGzip(std::string_view data, std::size_t maxSize);

/// `data` as a zlib stream; nothing when zlib cannot run.
[[nodiscard]] std::optional<std::string> deflateZlib(std::string_view data);

/// `data` as a gzip stream that names no time, so the same bytes always give the same stream.
/// Nothing when zlib cannot run.
[[nodiscard]] std::optional<std::string> gzip(std::string_view data);

} // namespace opensu::zip
