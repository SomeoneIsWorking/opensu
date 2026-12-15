#include "xbox_dongles.hpp"

#include <fstream>
#include <string>

namespace opensu::device {
namespace {

/// Writes `value` to a sysfs attribute; false when the kernel or the file refused it.
bool writeAttribute(const std::filesystem::path& file, const char* value) {
    std::ofstream out{file};
    out << value;
    out.flush();
    return out.good();
}

} // namespace

std::string setPairing(const XboxDongle& dongle, bool on) {
    if (dongle.interface.empty()) {
        return "The Xbox wireless adapter has no driver";
    }
    if (!writeAttribute(dongle.interface / "pairing", on ? "1" : "0")) {
        return "The Xbox wireless adapter refused: install xone's udev rule (setup.sh install)";
    }
    return {};
}

std::string disconnect(const XboxController& controller) {
    if (!writeAttribute(controller.adapter / "power_off", "1")) {
        return "Could not turn " + controller.name + " off";
    }
    return {};
}

} // namespace opensu::device
