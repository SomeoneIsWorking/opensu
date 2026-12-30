#include "screen_mode.hpp"

#include <charconv>
#include <format>

namespace opensu::host {
namespace {

/// The number `text` starts with, taken off it with the `end` after it; nothing when it is none.
std::optional<int> taken(std::string_view& text, std::string_view end) {
    int number = 0;
    const auto [rest, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || number <= 0) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(rest - text.data()));
    if (!text.starts_with(end)) {
        return std::nullopt;
    }
    text.remove_prefix(end.size());
    return number;
}

} // namespace

std::string label(const ScreenMode& mode) {
    return std::format("{} x {} at {} Hz", mode.width, mode.height, mode.hz);
}

std::string spelling(const ScreenMode& mode) {
    return std::format("{}x{}@{}", mode.width, mode.height, mode.hz);
}

std::optional<ScreenMode> screenModeSpelled(std::string_view text) {
    const std::optional<int> width = taken(text, "x");
    const std::optional<int> height = width ? taken(text, "@") : std::nullopt;
    const std::optional<int> hz = height ? taken(text, "") : std::nullopt;
    if (!hz || !text.empty()) {
        return std::nullopt;
    }
    return ScreenMode{*width, *height, *hz};
}

} // namespace opensu::host
