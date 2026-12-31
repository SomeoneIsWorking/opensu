#include "catalog.hpp"

#include <filesystem>
#include <utility>
#include <vector>

#include "game_folder.hpp"
#include "lutris_config.hpp"

namespace opensu::library {

std::vector<std::filesystem::path> romRootsOf(const config::Config& config) {
    if (!config.romRoots.empty()) {
        return config.romRoots;
    }
    if (!config.findRomRoots) {
        return {};
    }
    return roms::discoverRoots(config.home, roms::standardMountDirs(config.home));
}

Catalog makeCatalog(const config::Config& config, bool hidden, bool steamClient,
                    const std::filesystem::path& ownGames, roms::RomsetLists& romsets,
                    roms::RomChecks& romChecks, const steam::CopyPicks& steamCopies,
                    const CatalogStores& stores) {
    Catalog catalog;
    fumarole::Installs fumaroleInstalls =
        stores.steam ? fumarole::Installs::find(config) : fumarole::Installs{};
    if (stores.steam) {
        catalog.add(std::make_unique<steam::Provider>(
            steam::Library::discover(config.home, config.steamRoots), std::move(fumaroleInstalls),
            steamClient && !stores.fumarole, stores.fumarole,
            config.cacheDir / "fumarole-owned.json", &steamCopies));
    }
    if (stores.epic) {
        catalog.add(std::make_unique<epic::Provider>());
    }
    if (stores.gog) {
        catalog.add(std::make_unique<gog::Provider>(
            gog::TokenStore::under(config.dataDir),
            gog::Setup{.paths = gog::Paths::under(config.dataDir)}));
    }
    std::vector<std::filesystem::path> romRoots = romRootsOf(config);
    roms::EmulatorSetup emulators =
        roms::EmulatorSetup::standard(config, hidden, stores.standaloneEmulators);
    roms::SwitchInfo switchInfo{roms::SwitchInfo::keyDirsOf(emulators.catalog),
                                config.cacheDir / "artwork" / "switch"};
    catalog.add(std::make_unique<roms::Provider>(
        std::move(romRoots), std::move(emulators), roms::NameDb::under(config.cacheDir), &romsets,
        std::move(switchInfo), roms::RomsetConversions::shipped(config.assetsDir), &romChecks));
    catalog.add(std::make_unique<own::Provider>(
        own::Records{ownGames}, lutris::foldersOf(config.xdgDataHome, config.xdgConfigHome),
        config.gameFolders, folder::flatpakExports(config.xdgDataHome),
        folder::applicationsOf(config.xdgDataHome), KnownPorts::shipped(config.assetsDir),
        config.home));
    return catalog;
}

} // namespace opensu::library
