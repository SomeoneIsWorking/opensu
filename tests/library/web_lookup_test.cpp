// A browser shortcut's address filled for a game, and what the player types as one.
#include <cstdio>
#include <optional>
#include <string>

#include "library/web_lookup.hpp"

namespace {

using opensu::library::filledAddress;
using opensu::library::Game;
using opensu::library::Source;
using opensu::library::storePageOf;
using opensu::library::webAddressOf;

int failures = 0;

void expect(bool ok, const char* what) {
    if (!ok) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        ++failures;
    }
}

} // namespace

int main() {
    Game steam;
    steam.source = Source::Steam;
    steam.sourceId = "367520";
    steam.title = "Ori & the {store}";
    expect(storePageOf(steam) == "https://store.steampowered.com/app/367520", "a Steam app's page");
    expect(filledAddress("https://a.org/?q={game}+wiki", &steam) ==
               "https://a.org/?q=Ori%20%26%20the%20%7Bstore%7D+wiki",
           "the title is escaped, and what it holds is not filled again");
    expect(filledAddress("{store}", &steam) == storePageOf(steam), "the store's page");
    expect(!filledAddress("https://a.org/{game}", nullptr) &&
               filledAddress("https://a.org/", nullptr) == "https://a.org/",
           "only an address that names the game needs one");
    Game rom;
    rom.source = Source::Rom;
    rom.sourceId = "gba";
    rom.title = "Homebrew";
    expect(!filledAddress("{store}", &rom), "a ROM is on no store");
    Game own;
    own.source = Source::Own;
    expect(storePageOf(own).empty(), "a game of the player's own is on no store");
    own.artworkKey = "620";
    expect(storePageOf(own) == "https://store.steampowered.com/app/620",
           "one matched to a Steam app has its page");
    Game gog;
    gog.source = Source::Gog;
    gog.title = "The player's name";
    gog.sourceTitle = "Tyrian 2000";
    expect(storePageOf(gog) == "https://www.gog.com/en/games?query=Tyrian%202000",
           "GOG is searched for its own name of the game");

    expect(webAddressOf(" wiki.gg/a?b={game} ") == "https://wiki.gg/a?b={game}",
           "a host gets https");
    expect(webAddressOf("http://a.org") == "http://a.org", "an address stays");
    expect(!webAddressOf("") && !webAddressOf("hollow knight") && !webAddressOf("wiki") &&
               !webAddressOf("file:///etc/passwd") && !webAddressOf("javascript:alert(1)"),
           "text that is no web address is refused");
    if (failures == 0) {
        std::printf("web_lookup: all checks passed\n");
    }
    return failures == 0 ? 0 : 1;
}
