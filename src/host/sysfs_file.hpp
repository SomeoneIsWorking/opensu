// sysfs_file — reading one value from a kernel attribute file (sysfs, procfs): its first line, or
// that line as a whole number.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace paintedwall::host {

/// The file's first line without its newline; empty when it cannot be read.
[[nodiscard]] std::string firstLineOf(const std::filesystem::path& file);

/// The file's first line as a whole number, or nothing when it cannot be read or is not one.
[[nodiscard]] std::optional<std::int64_t> numberIn(const std::filesystem::path& file);

} // namespace paintedwall::host
