#include "ignoring_case.hpp"

#include <algorithm>
#include <string>
#include <system_error>

namespace opensu::fileio {
namespace {

namespace fs = std::filesystem;

char lower(char c) {
    return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
}

bool sameIgnoringCase(std::string_view a, std::string_view b) {
    return std::ranges::equal(a, b, {}, lower, lower);
}

fs::path entryOf(const fs::path& folder, const std::string& name) {
    std::error_code ec;
    if (fs::exists(folder / name, ec)) {
        return folder / name;
    }
    for (fs::directory_iterator entry{folder, ec}, end; !ec && entry != end; entry.increment(ec)) {
        if (sameIgnoringCase(entry->path().filename().string(), name)) {
            return entry->path();
        }
    }
    return folder / name;
}

} // namespace

fs::path underIgnoringCase(const fs::path& folder, std::string_view path) {
    fs::path found = folder;
    while (!path.empty()) {
        const std::size_t end = std::min(path.find_first_of("/\\"), path.size());
        const std::string step{path.substr(0, end)};
        path.remove_prefix(std::min(end + 1, path.size()));
        if (!step.empty() && step != ".") {
            found = entryOf(found, step);
        }
    }
    return found;
}

} // namespace opensu::fileio
