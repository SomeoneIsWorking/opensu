// user_folders — the folders of the Windows user a game runs as.
#pragma once

#include <filesystem>

namespace opensu::epic {

struct UserFolders {
    std::filesystem::path profile{};
    std::filesystem::path localAppData{};
    std::filesystem::path documents{};
    std::filesystem::path savedGames{};

    /// Those of the user of a Wine prefix whose folder is `profile`, each at its usual place.
    [[nodiscard]] static UserFolders inPrefix(const std::filesystem::path& profile) {
        return {.profile = profile,
                .localAppData = profile / "AppData" / "Local",
                .documents = profile / "Documents",
                .savedGames = profile / "Saved Games"};
    }
};

} // namespace opensu::epic
