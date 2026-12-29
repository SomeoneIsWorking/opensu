// Which search answer is the game a title names, on titles and answers players have met.
#include "library/title_match.hpp"

#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#include "support/test_main.hpp"

namespace {

/// Exits unless `title` takes `wanted` of `names`; an empty `wanted` is none of them.
void takes(const std::string& title, const std::vector<std::string>& names,
           const std::string& wanted) {
    const auto at = opensu::library::matchingTitle(title, names);
    const std::string got = at ? names[*at] : std::string{};
    if (got != wanted) {
        std::fprintf(stderr, "FAIL: \"%s\" takes \"%s\", not \"%s\"\n", title.c_str(), got.c_str(),
                     wanted.c_str());
        std::exit(1);
    }
}

void testOtherGames() {
    takes("Disney-Pixar Toy Story 2 - Buzz Lightyear to the Rescue!",
          {"Disney Pixar Brave", "Disney•Pixar Cars"}, "");
    takes("Baldurs Gate - Dark Alliance", {"Baldur's Gate: Dark Alliance II", "Baldur's Gate"}, "");
    takes("Crash Bandicoot", {"Crash Bandicoot 2: Cortex Strikes Back"}, "");
    takes("Metroid - Samus Returns", {"Metroid", "Metroid: Zero Mission"}, "");
    takes("Pokemon Gold", {"Pokémon", "Pokémon Silver"}, "");
    takes("Black", {"Black Mesa", "Call of Duty: Black Ops"}, "");
}

void testTheGameItself() {
    takes("Baldurs Gate - Dark Alliance",
          {"Baldur's Gate: Dark Alliance II", "Baldur's Gate: Dark Alliance"},
          "Baldur's Gate: Dark Alliance");
    takes("Disney-Pixar Toy Story 2 - Buzz Lightyear to the Rescue!",
          {"Disney Pixar Brave", "Toy Story 2"}, "Toy Story 2");
    takes("Crash Bandicoot - Warped", {"Crash Bandicoot", "Crash Bandicoot 3: Warped"},
          "Crash Bandicoot 3: Warped");
    takes("Tomba! 2 - The Evil Swine Return", {"Tomba!", "Tomba! 2"}, "Tomba! 2");
    takes("Final Fantasy 7", {"Final Fantasy", "FINAL FANTASY VII"}, "FINAL FANTASY VII");
    takes("Kirby _ the Amazing Mirror", {"Kirby & The Amazing Mirror"},
          "Kirby & The Amazing Mirror");
    takes("Pokemon Emerald", {"Pokémon Emerald"}, "Pokémon Emerald");
    takes("弾幕シューティング", {"Bullet Hell", "弾幕シューティング"}, "弾幕シューティング");
}

void testPortsAndEditions() {
    takes("Mega Man X4 Revamped", {"Mega Man X", "Mega Man X4"}, "Mega Man X4");
    takes("Binary Domain Co-op", {"Binary Domain"}, "Binary Domain");
    takes("Marvel Ultimate Alliance Gold Edition X360", {"Marvel: Ultimate Alliance"},
          "Marvel: Ultimate Alliance");
    takes("Wind Waker HD Revamped", {"The Legend of Zelda: The Wind Waker HD"},
          "The Legend of Zelda: The Wind Waker HD");
}

} // namespace

int main() try {
    testOtherGames();
    testTheGameItself();
    testPortsAndEditions();
    std::printf("title_match: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
