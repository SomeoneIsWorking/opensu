#include "own_folders.hpp"

#include "lucent/config.h"

namespace opensu::epic {
namespace {

std::filesystem::path named(const char* name) {
    return lucent::config::text(name);
}

} // namespace

Folders foldersFor(const std::filesystem::path& data) {
    const std::filesystem::path home = named("HOME");
    std::filesystem::path config = named("XDG_CONFIG_HOME");
    if (config.empty()) {
        config = home / ".config";
    }
    const std::filesystem::path own = named("LEGENDARY_CONFIG_PATH");
    const std::filesystem::path heroic{"heroic/legendaryConfig/legendary"};
    return {
        .data = data,
        .legendary = own.empty() ? config / "legendary" : own,
        .others = {{.program = "Heroic", .legendary = config / heroic},
                   {.program = "Heroic",
                    .legendary = home / ".var/app/com.heroicgameslauncher.hgl/config" / heroic}}};
}

UserFolders ownUserFolders() {
    return {};
}

} // namespace opensu::epic
