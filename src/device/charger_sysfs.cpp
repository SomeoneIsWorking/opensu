#include <algorithm>
#include <fstream>
#include <string>
#include <system_error>

#include "battery.hpp"

namespace opensu::device {
namespace {

std::string attribute(const std::filesystem::path& supply, const char* name) {
    std::ifstream in{supply / name};
    std::string line;
    std::getline(in, line);
    return line;
}

} // namespace

bool chargerConnected(const std::filesystem::path& root) {
    std::error_code error;
    const std::filesystem::directory_iterator supplies{root, error};
    return std::any_of(begin(supplies), end(supplies),
                       [](const std::filesystem::directory_entry& entry) {
                           const std::string type = attribute(entry.path(), "type");
                           return (type == "Mains" || type == "USB") &&
                                  attribute(entry.path(), "scope") != "Device" &&
                                  attribute(entry.path(), "online") == "1";
                       });
}

} // namespace opensu::device
