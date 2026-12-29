// own_folders — the player's own folders on this system: where legendary and Heroic keep their
// things, and the folders Windows games save in. `own_folders_posix.cpp`, `own_folders_win32.cpp`.
#pragma once

#include <filesystem>

#include "epic_plugin.hpp"
#include "user_folders.hpp"

namespace opensu::epic {

/// The plugin's folders, its own being `data`.
[[nodiscard]] Folders foldersFor(const std::filesystem::path& data);

/// The folders of the player as Windows has them; empty on another system.
[[nodiscard]] UserFolders ownUserFolders();

} // namespace opensu::epic
