#include "own_folders.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include <KnownFolders.h>
#include <ShlObj.h>

#include "lucent/config.h"

namespace opensu::epic {
namespace {

/// Where the player keeps it now: any of them can be moved to another disk.
std::filesystem::path known(const KNOWNFOLDERID& folder) {
    PWSTR found = nullptr;
    std::filesystem::path path;
    if (SUCCEEDED(SHGetKnownFolderPath(folder, KF_FLAG_DONT_VERIFY, nullptr, &found))) {
        path = found;
    }
    CoTaskMemFree(found);
    return path;
}

std::filesystem::path named(const char* name) {
    return lucent::config::text(name);
}

} // namespace

Folders foldersFor(const std::filesystem::path& data) {
    std::filesystem::path legendary = named("LEGENDARY_CONFIG_PATH");
    if (legendary.empty()) {
        // legendary keeps to the Unix place on Windows too.
        const std::filesystem::path config = named("XDG_CONFIG_HOME");
        legendary = (config.empty() ? known(FOLDERID_Profile) / ".config" : config) / "legendary";
    }
    return {.data = data,
            .legendary = legendary,
            .others = {{.program = "Heroic",
                        .legendary =
                            known(FOLDERID_RoamingAppData) / "heroic/legendaryConfig/legendary"}}};
}

UserFolders ownUserFolders() {
    return {.profile = known(FOLDERID_Profile),
            .localAppData = known(FOLDERID_LocalAppData),
            .documents = known(FOLDERID_Documents),
            .savedGames = known(FOLDERID_SavedGames)};
}

} // namespace opensu::epic
