#include "game_page_facts.hpp"

#include "library/game_builds.hpp"
#include "library/titles.hpp"

namespace opensu::ui {

PageVersion pageVersionOf(const library::Game& version, const library::Game& shown,
                          const std::string& name) {
    if (version.source == library::Source::Remote) {
        return {.gameId = version.id,
                .name = version.hostName,
                .note = version.installed ? "Installed" : "Not installed",
                .installed = version.installed};
    }
    PageVersion out{.gameId = library::buildKey(version),
                    .name = {},
                    .note = {},
                    .installed = version.installed};
    if (library::titleKey(version.title) == library::titleKey(shown.title)) {
        out.name = name;
        out.note = version.installed ? "Installed" : "Not installed";
        return out;
    }
    // Another edition says its own name, and what it runs as.
    out.name = version.title;
    out.note = name;
    if (version.releaseYear != 0) {
        out.note += ", " + std::to_string(version.releaseYear);
    }
    out.installed = false;
    return out;
}

} // namespace opensu::ui
