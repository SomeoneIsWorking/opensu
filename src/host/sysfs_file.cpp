#include "sysfs_file.hpp"

#include <charconv>
#include <fstream>
#include <system_error>

namespace paintedwall::host {

std::string firstLineOf(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

std::optional<std::int64_t> numberIn(const std::filesystem::path& file) {
    const std::string line = firstLineOf(file);
    std::int64_t value = 0;
    const auto [end, error] = std::from_chars(line.data(), line.data() + line.size(), value);
    return error == std::errc{} && !line.empty() && end == line.data() + line.size()
               ? std::optional<std::int64_t>{value}
               : std::nullopt;
}

} // namespace paintedwall::host
