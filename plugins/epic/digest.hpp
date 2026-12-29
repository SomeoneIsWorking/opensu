// digest — SHA-1, which Epic names its files and pieces by.
#pragma once

#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

namespace opensu::epic {

/// A SHA-1 as its 20 bytes.
[[nodiscard]] std::string sha1(std::string_view bytes);
/// A file's; nothing when it cannot be read whole or `stop` is requested.
[[nodiscard]] std::optional<std::string> sha1Of(const std::filesystem::path& file,
                                                const std::stop_token& stop);

/// Bytes as upper-case hexadecimal.
[[nodiscard]] std::string hexOf(std::string_view bytes);

} // namespace opensu::epic
