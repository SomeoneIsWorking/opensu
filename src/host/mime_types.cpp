#include "mime_types.hpp"

#include <fstream>

#include <fnmatch.h>

namespace opensu::host {

void MimeTypes::read() {
    read_ = true;
    for (const std::filesystem::path& dir : dataDirs_) {
        std::ifstream file{dir / "mime" / "globs2"};
        // weight:type:pattern[:flags]
        for (std::string line; std::getline(file, line);) {
            const std::size_t type = line.find(':');
            const std::size_t pattern = type == std::string::npos ? type : line.find(':', type + 1);
            if (line.starts_with('#') || pattern == std::string::npos) {
                continue;
            }
            const std::size_t end = line.find(':', pattern + 1);
            entries_.push_back({.type = line.substr(type + 1, pattern - type - 1),
                                .pattern = line.substr(pattern + 1, end == std::string::npos
                                                                        ? std::string::npos
                                                                        : end - pattern - 1)});
        }
    }
}

std::vector<std::string> MimeTypes::patternsOf(std::string_view type) {
    if (!read_) {
        read();
    }
    const bool family = type.ends_with("/*");
    const std::string_view wanted = family ? type.substr(0, type.size() - 1) : type;
    std::vector<std::string> out;
    for (const Entry& entry : entries_) {
        if (family ? entry.type.starts_with(wanted) : entry.type == wanted) {
            out.push_back(entry.pattern);
        }
    }
    return out;
}

bool fitsPattern(const std::string& name, const std::string& pattern) {
    return fnmatch(pattern.c_str(), name.c_str(), FNM_CASEFOLD) == 0;
}

} // namespace opensu::host
