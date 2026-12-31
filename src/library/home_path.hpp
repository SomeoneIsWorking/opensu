#pragma once

#include <filesystem>
#include <string_view>

namespace opensu::library {

/// The path `text` names, a leading `~/` being the player's home folder.
[[nodiscard]] inline std::filesystem::path fromHome(std::string_view text,
                                                    const std::filesystem::path& home) {
    if (text == "~") {
        return home;
    }
    return text.starts_with("~/") ? home / text.substr(2) : std::filesystem::path{text};
}

} // namespace opensu::library
