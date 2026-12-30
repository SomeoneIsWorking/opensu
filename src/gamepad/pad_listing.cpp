#include "pad_listing.hpp"

#include <charconv>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace opensu::gamepad {
namespace {

std::optional<int> numberAfter(std::string_view name, std::string_view prefix) {
    int number = 0;
    if (!name.starts_with(prefix)) {
        return std::nullopt;
    }
    name.remove_prefix(prefix.size());
    const auto [end, error] = std::from_chars(name.data(), name.data() + name.size(), number);
    return error == std::errc{} && end == name.data() + name.size() ? std::optional{number}
                                                                    : std::nullopt;
}

} // namespace

PadListing listingOf(const std::filesystem::path& node, const std::filesystem::path& classes) {
    const std::string name = node.filename().string();
    std::error_code gone;
    std::filesystem::directory_iterator beside{classes / name / "device", gone};
    for (; !gone && beside != std::filesystem::directory_iterator{}; beside.increment(gone)) {
        if (const auto number = numberAfter(beside->path().filename().string(), "js")) {
            return {.noJoystick = false, .number = *number};
        }
    }
    return {.noJoystick = true, .number = numberAfter(name, "event").value_or(0)};
}

} // namespace opensu::gamepad
