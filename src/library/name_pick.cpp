#include "name_pick.hpp"

#include <utility>

namespace paintedwall::library {

void applyNamePicks(const settings::SettingLayers& layers, std::vector<Game>& games) {
    for (Game& game : games) {
        const std::string* name =
            layers.at(settings::Layer{settings::Layer::Kind::Game, dataId(game)}, nameKey);
        if (name == nullptr || name->empty() || *name == game.title) {
            continue;
        }
        game.sourceTitle = std::exchange(game.title, *name);
    }
}

} // namespace paintedwall::library
