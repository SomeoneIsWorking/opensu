// The name the player gives a game, kept at the game's setting layer: the library shows it, while
// the source's name stays what emulators and copies know the game by.
#include "library/name_pick.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace paintedwall::library;
using paintedwall::settings::Layer;
using paintedwall::settings::SettingLayers;
using paintedwall::test::expect;

Game gameOf(std::string id, std::string title) {
    Game game;
    game.id = std::move(id);
    game.title = std::move(title);
    return game;
}

void aNameReplacesTheShownTitleOnly() {
    std::vector<Game> games{gameOf("rom:psx:tomba", "Tomba! (USA)"), gameOf("steam:5", "Hades")};
    SettingLayers layers;
    layers.set(Layer{Layer::Kind::Game, "rom:psx:tomba"}, nameKey, "Tomba!");
    applyNamePicks(layers, games);
    expect(games[0].title == "Tomba!" && sourceTitleOf(games[0]) == "Tomba! (USA)",
           "a renamed game shows its new name and keeps its source's");
    expect(games[1].title == "Hades" && games[1].sourceTitle.empty() &&
               sourceTitleOf(games[1]) == "Hades",
           "a game not renamed is its source's");
}

void copiesSharingDataTakeOneName() {
    Game epic = gameOf("epic:hades", "Hades");
    epic.sharedId = "steam:1145360";
    std::vector<Game> games{epic};
    SettingLayers layers;
    layers.set(Layer{Layer::Kind::Game, "steam:1145360"}, nameKey, "Hades I");
    applyNamePicks(layers, games);
    expect(games[0].title == "Hades I", "a copy is named by the title data it shares");
}

void theSourcesNameIsNoRename() {
    std::vector<Game> games{gameOf("steam:5", "Hades")};
    SettingLayers layers;
    layers.set(Layer{Layer::Kind::Game, "steam:5"}, nameKey, "Hades");
    applyNamePicks(layers, games);
    expect(games[0].sourceTitle.empty(), "a name equal to the source's leaves it as it is");
}

} // namespace

int main() try {
    aNameReplacesTheShownTitleOnly();
    copiesSharingDataTakeOneName();
    theSourcesNameIsNoRename();
    std::printf("name_pick: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
