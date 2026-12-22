#include "fileio/folder_size.hpp"

#include <system_error>

namespace opensu::fileio {

namespace fs = std::filesystem;

std::optional<std::uint64_t> folderSize(const fs::path& folder, const std::stop_token& stop) {
    std::uint64_t bytes = 0;
    std::error_code ec;
    for (fs::recursive_directory_iterator at{folder, ec}, end; !ec && at != end; at.increment(ec)) {
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        std::error_code entry;
        if (at->is_regular_file(entry) && !at->is_symlink(entry)) {
            bytes += at->file_size(entry);
        }
    }
    return bytes;
}

} // namespace opensu::fileio
