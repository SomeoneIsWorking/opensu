#include "handheld.hpp"

#include <fstream>
#include <string>
#include <system_error>

namespace opensu::device {
namespace {

std::string firstLine(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

} // namespace

bool rogAlly(const std::filesystem::path& dmi) {
    return firstLine(dmi / "product_name").starts_with("ROG Ally");
}

std::string family(const std::filesystem::path& dmi) {
    return firstLine(dmi / "product_family");
}

bool wholeHandheldPad(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return false;
    }
    // The driver bound to the pad's USB interface.
    const std::filesystem::path driver =
        std::filesystem::read_symlink(std::filesystem::path{"/sys/class/input"} / real.filename() /
                                          "device" / "device" / "driver",
                                      failed);
    return !failed && driver.filename() == "asus-ally-pad";
}

} // namespace opensu::device
