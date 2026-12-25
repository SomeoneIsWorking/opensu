#include "file_names.hpp"

#include <filesystem>

#include <fnmatch.h>

namespace opensu::host {

bool fitsPattern(const std::string& name, const std::string& pattern) {
    return fnmatch(pattern.c_str(), name.c_str(), FNM_CASEFOLD) == 0;
}

std::string nameAlone(const std::string& given) {
    const std::string name = std::filesystem::path{given}.filename();
    return name == "." || name == ".." ? std::string{} : name;
}

} // namespace opensu::host
