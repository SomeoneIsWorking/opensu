// service_menu — Dolphin's Add to openSU for an openSU that no package manager or install script
// put there: an AppImage, and a versioned install that updated itself.
#pragma once

#include <filesystem>

namespace opensu::update {

/// Places the service menu shipped beside `executable` (`share/kio/servicemenus`) in the player's
/// data folder `dataHome`, starting `program` where that is an AppImage, else the versioned
/// install's command, and keeps it so after an update or a move. Any other openSU has it from its
/// package or none; a failure is logged. Linux only.
void placeServiceMenu(const std::filesystem::path& executable, const std::filesystem::path& program,
                      const std::filesystem::path& dataHome);

} // namespace opensu::update
