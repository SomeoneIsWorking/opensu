#include "game_versions.hpp"

#include "library/game_builds.hpp"
#include "library/titles.hpp"

namespace opensu::app {

void GameVersions::makeDefault(const library::Game& version) {
    std::vector<std::string> ids;
    for (const library::Game& copy : library::copiesOf(games_, version)) {
        ids.push_back(copy.id);
    }
    settings::Settings& kept = preferences_.values();
    if (library::hasTwoBuilds(version)) {
        kept.windowsBuilds.erase(version.id);
        if (library::buildOf(version) == library::StoreBuild::Windows) {
            kept.windowsBuilds.insert(version.id);
        } else if (!version.steamAndFumarole) {
            kept.throughFumarole.erase(version.id);
        }
    }
    if (ids.size() > 1) {
        kept.versionDefaults.makeDefault(version.id, ids);
    }
    preferences_.save();
    changed_();
}

void GameVersions::joinGame(const library::Game& port, const std::string& title) {
    preferences_.values().portPicks.set(port.id, title);
    preferences_.save();
    changed_();
}

} // namespace opensu::app
