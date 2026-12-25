// What Split's page is told of a game: at once what is known, the rest once the focus has rested,
// a size and saves read on the worker, and nothing of a game the focus has left.
#include "game_page.hpp"

#include <chrono>
#include <cstddef>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
namespace fs = std::filesystem;
using library::Game;
using library::Source;
using test::expect;

void writeBytes(const fs::path& file, std::size_t bytes) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << std::string(bytes, 'x');
}

Game made(const std::string& id, Source source) {
    Game game;
    game.id = id;
    game.title = "Game";
    game.source = source;
    game.installed = true;
    return game;
}

std::vector<library::saves::EmulatorSaves> twoSlots() {
    using library::saves::SaveSlot;
    using library::saves::SlotKind;
    const auto when = std::chrono::system_clock::now();
    const auto slot = [](SlotKind kind) {
        SaveSlot made;
        made.kind = kind;
        return made;
    };
    SaveSlot memory = slot(SlotKind::Memory);
    memory.modified = when;
    SaveSlot state = slot(SlotKind::State);
    state.modified = when;
    SaveSlot another = slot(SlotKind::Account);
    another.user = "another";
    another.modified = when;
    library::saves::EmulatorSaves saves;
    saves.slots = {memory, state, another, slot(SlotKind::Resume)};
    return {saves};
}

struct Rig {
    std::vector<Game> games;
    int reads{0};
    observe::Observable<ui::PageAsk> asks;
    app::GamePage page{app::GamePage::Hooks{.game = [this](const std::string& id) -> const Game* {
                                                for (const Game& game : games) {
                                                    if (game.id == id) {
                                                        return &game;
                                                    }
                                                }
                                                return nullptr;
                                            },
                                            .favourite =
                                                [](const Game& game) {
                                                    return game.id == "rom";
                                                },
                                            .settings =
                                                [](const Game& game) {
                                                    return game.source != Source::Remote;
                                                },
                                            .versions =
                                                [this](const Game&) {
                                                    return games;
                                                },
                                            .keepsSaves =
                                                [](const Game& game) {
                                                    return game.source == Source::Rom;
                                                },
                                            .saves =
                                                [this](const Game&) {
                                                    ++reads;
                                                    return app::GamePage::SavesRead{twoSlots};
                                                },
                                            .inside =
                                                [this](const library::Folder&) {
                                                    return games;
                                                }}};

    explicit Rig(std::vector<Game> listed) : games{std::move(listed)} {
        page.follow(asks);
    }
    [[nodiscard]] const ui::GamePageFacts& facts() const {
        return page.facts().get();
    }
    /// Lets the focus rest and waits for the worker until `known` holds.
    template <typename Known> bool rest(Known known) {
        const auto rested = app::GamePage::Clock::now() + app::GamePage::rest;
        const auto end = rested + 10s;
        page.service(rested);
        while (!known(facts()) && app::GamePage::Clock::now() < end) {
            std::this_thread::sleep_for(5ms);
            page.service(rested);
        }
        return known(facts());
    }
};

void aStoreGameIsMeasuredOnce(const fs::path& root) {
    writeBytes(root / "store" / "a.bin", 1500);
    writeBytes(root / "store" / "data" / "b.bin", 500);
    Game game = made("steam:1", Source::Steam);
    game.installFolder = root / "store";
    Game away = made("gog:1", Source::Gog);
    away.installed = false;
    Rig rig{{game, away}};
    rig.asks.set({.gameId = "steam:1"});
    expect(rig.facts().gameId == "steam:1" && rig.facts().settings && !rig.facts().favourite &&
               rig.facts().size == "" && !rig.facts().saves && rig.facts().versions.empty(),
           "at once: settings, and a size being found out");
    rig.page.service(app::GamePage::Clock::now());
    expect(rig.facts().versions.empty(), "nothing more until the focus rests");
    expect(rig.rest([](const ui::GamePageFacts& facts) {
        return facts.size == "2.0 KB";
    }),
           "every file under its folder");
    expect(rig.facts().versions.size() == 1 && rig.facts().versions[0].gameId == "gog:1",
           "the versions but its own");

    writeBytes(root / "store" / "c.bin", 5000);
    rig.asks.set({.gameId = "gog:1"});
    expect(rig.facts().size == "Not installed", "a store's game that is not here");
    rig.asks.set({.gameId = "steam:1"});
    rig.page.service(app::GamePage::Clock::now() + app::GamePage::rest);
    expect(rig.facts().size == "2.0 KB", "measured once a run");
}

void aRomHasItsFileAndItsSaves(const fs::path& root) {
    writeBytes(root / "roms" / "game.gba", 3000);
    writeBytes(root / "roms" / "disc.cue", 90);
    Game rom = made("rom", Source::Rom);
    rom.file = root / "roms" / "game.gba";
    Game disc = made("disc", Source::Rom);
    disc.file = root / "roms" / "disc.cue";
    Rig rig{{rom, disc}};
    rig.asks.set({.gameId = "rom"});
    expect(rig.facts().favourite && rig.facts().saves == "" && rig.reads == 0,
           "a star at once, and nothing read yet");
    expect(rig.rest([](const ui::GamePageFacts& facts) {
        return facts.size == "3.0 KB" && facts.saves == "2 slots";
    }),
           "its file, and the slots of this player that hold something");
    rig.asks.set({.gameId = "rom", .shelf = 1});
    expect(rig.facts().size == "3.0 KB" && rig.facts().saves == "2 slots",
           "the same game keeps them while it is read again");
    rig.asks.set({.gameId = "disc"});
    expect(!rig.facts().size, "a file that only names the disc's says no size");
}

void aGameLeftIsForgotten() {
    Game rom = made("rom", Source::Rom);
    Game remote = made("remote", Source::Remote);
    Rig rig{{rom, remote}};
    rig.asks.set({.gameId = "rom"});
    rig.asks.set({.gameId = "remote"});
    rig.page.service(app::GamePage::Clock::now() + app::GamePage::rest);
    expect(rig.reads == 0 && rig.facts().gameId == "remote" && !rig.facts().size &&
               !rig.facts().saves && !rig.facts().settings,
           "one passed over is never read, and another openSU's has only its versions");
    rig.asks.set({});
    expect(rig.facts() == ui::GamePageFacts{}, "nothing said of no game");
}

void aFolderIsAnsweredWithItsGames() {
    Game game;
    game.id = "rom:one";
    game.title = "One";
    game.artworkWide = "one.png";
    Rig rig{{game}};
    const library::Folder folder{
        library::Console{.system = "arcade", .label = "Arcade", .games = 1}};
    rig.asks.set({.folder = folder});
    expect(rig.facts().folder == folder && rig.facts().inside.size() == 1 &&
               rig.facts().inside[0].gameId == "rom:one" && rig.facts().inside[0].art == "one.png",
           "its games, with the art there is");
    rig.asks.set({});
    expect(!rig.facts().folder && rig.facts().inside.empty(), "gone with the folder");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "game_page";
    fs::remove_all(root);
    aStoreGameIsMeasuredOnce(root);
    aRomHasItsFileAndItsSaves(root);
    aGameLeftIsForgotten();
    aFolderIsAnsweredWithItsGames();
    std::printf("game_page: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
