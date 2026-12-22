// folder_size — how much the files under a folder take.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>

namespace opensu::fileio {

/// The bytes of every file under `folder`, links left out; what could be read of it, and nothing
/// once `stop` is asked for.
[[nodiscard]] std::optional<std::uint64_t> folderSize(const std::filesystem::path& folder,
                                                      const std::stop_token& stop = {});

} // namespace opensu::fileio
