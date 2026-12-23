#include "foreign_pads.hpp"

#include <algorithm>
#include <charconv>
#include <cstdint>
#include <fstream>
#include <string>
#include <system_error>

#include "evdev_device.hpp"

namespace opensu::gamepad {

namespace {

std::string lineOf(const std::filesystem::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// The four hexadecimal digits sysfs writes an id with; 0 for none.
std::uint16_t idIn(const std::filesystem::path& file) {
    const std::string text = lineOf(file);
    std::uint16_t id = 0;
    std::from_chars(text.data(), text.data() + text.size(), id, 16);
    return id;
}

} // namespace

std::vector<VirtualPad::UsbId> foreignUsbIds(const std::filesystem::path& inputClass) {
    std::vector<VirtualPad::UsbId> ids;
    std::error_code error;
    for (const auto& entry : std::filesystem::directory_iterator{inputClass, error}) {
        const std::filesystem::path device = entry.path() / "device";
        if (!entry.path().filename().string().starts_with("event") ||
            lineOf(device / "phys").starts_with(EvdevDevice::leftAlonePhys)) {
            continue;
        }
        const VirtualPad::UsbId id{.vendor = idIn(device / "id" / "vendor"),
                                   .product = idIn(device / "id" / "product")};
        if (id.vendor != 0 && std::ranges::find(ids, id) == ids.end()) {
            ids.push_back(id);
        }
    }
    return ids;
}

} // namespace opensu::gamepad
