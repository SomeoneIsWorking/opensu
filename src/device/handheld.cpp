#include "handheld.hpp"

#include <fstream>
#include <string>
#include <system_error>
#include <utility>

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
    return (name == "ASUS ROG Ally Config" || name == "ASUSTeK Computer Inc. N-KEY Device") &&
           vendor == asus && product == allyNkey;
}

std::string mapBackButtons(const std::filesystem::path& node) {
    std::error_code failed;
    const std::filesystem::path real = std::filesystem::canonical(node, failed);
    if (failed) {
        return "cannot find " + node.string() + ": " + failed.message();
    }
    const std::filesystem::path hid = std::filesystem::canonical(
        std::filesystem::path{"/sys/class/input"} / real.filename() / "device" / "device", failed);
    if (failed || !std::filesystem::exists(hid / "btn_m1", failed)) {
        // A virtual device, or another of the MCU's, whose driver maps no buttons.
        return {};
    }
    // hid_asus_ally's button names; `apply_all` sends the mapping to the MCU.
    for (const auto& [file, value] :
         {std::pair{"btn_m1/remap", "KB_F14"}, std::pair{"btn_m2/remap", "KB_F15"},
          std::pair{"apply_all", "1"}}) {
        std::ofstream out{hid / file};
        out << value;
        out.flush();
        if (!out) {
            return "cannot write " + (hid / file).string();
        }
    }
    return {};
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
