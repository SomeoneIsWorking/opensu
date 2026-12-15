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

bool companionKeys(std::string_view name, std::uint16_t vendor, std::uint16_t product) {
    constexpr std::uint16_t asus = 0x0b05;
    constexpr std::uint16_t allyNkey = 0x1abe;
    return name == "ASUS ROG Ally Config" && vendor == asus && product == allyNkey;
}

bool fixedPort(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return false;
    }
    std::filesystem::path device = std::filesystem::canonical(
        std::filesystem::path{"/sys/class/input"} / real.filename() / "device", failed);
    if (failed) {
        return false;
    }
    // The nearest device that says: the USB device, past its interface.
    for (; device.has_relative_path() && device != device.parent_path();
         device = device.parent_path()) {
        if (std::filesystem::exists(device / "removable", failed)) {
            return firstLine(device / "removable") == "fixed";
        }
    }
    return false;
}

} // namespace opensu::device
