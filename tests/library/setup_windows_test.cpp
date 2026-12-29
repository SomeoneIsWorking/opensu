// Setup windows of known games: the shipped list, a game by its store id with a window by title or
// program, and lists that say too little refused.
#include "library/setup_windows.hpp"

#include <cstdio>
#include <optional>
#include <string>
#include <utility>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::library::Game;
using opensu::library::SetupWindows;
using opensu::library::Source;
using opensu::test::expect;

Game game(Source source, std::string id) {
    Game game;
    game.source = source;
    game.sourceId = std::move(id);
    return game;
}

void theShippedListIsRead() {
    const SetupWindows shipped = SetupWindows::shipped(OPENSU_ASSETS_DIR);
    const Game flashback = game(Source::Gog, "any");
    expect(shipped.has(flashback, "Flashback Configuration", "anything.exe"),
           "Flashback's setup window is listed");
    expect(!shipped.has(flashback, "Flashback", "anything.exe") && !shipped.has(flashback, "", ""),
           "its own window is not");
    expect(shipped.has(game(Source::Steam, "203750"), "Binary Domain Configuration", "") &&
               !shipped.has(game(Source::Steam, "203750"), "Binary Domain", ""),
           "Binary Domain's configuration tool is listed, the game is not");
}

void aGameIsListedByItsIds() {
    std::string error;
    const std::optional<SetupWindows> list = SetupWindows::parse(R"({"games": [
        {"title": "One", "ids": {"gog": "1", "steam": "2"},
         "windows": [{"program": "Setup.exe"}, {"title": "One Options", "program": "one.exe"}]}
    ]})",
                                                                 error);
    expect(list.has_value() && error.empty(), "a list with ids is read");
    if (!list) {
        return;
    }
    expect(list->has(game(Source::Gog, "1"), "Whatever", "setup.EXE") &&
               list->has(game(Source::Steam, "2"), "", "setup.exe"),
           "a listed program is a setup window in either store's copy");
    expect(!list->has(game(Source::Gog, "2"), "", "setup.exe"), "but not in another game");
    expect(list->has(game(Source::Gog, "1"), "One Options", "one.exe") &&
               !list->has(game(Source::Gog, "1"), "One", "one.exe"),
           "a title with a program needs both");
}

void aListThatSaysTooLittleIsRefused() {
    for (const char* text :
         {"[]", R"({"games": [{"windows": [{"title": "x"}]}]})", R"({"games": [{"title": "One"}]})",
          R"({"games": [{"title": "One", "windows": [{"program": "config.exe"}]}]})",
          R"({"games": [{"title": "One", "ids": {"shop": "1"}, "windows": [{"title": "x"}]}]})"}) {
        std::string error;
        expect(!SetupWindows::parse(text, error) && !error.empty(), text);
    }
}

} // namespace

int main() try {
    theShippedListIsRead();
    aGameIsListedByItsIds();
    aListThatSaysTooLittleIsRefused();
    std::printf("setup_windows: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
