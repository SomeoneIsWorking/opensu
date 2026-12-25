// What saved settings, library data and LAN messages are written with: each source's key, read back
// to the same source, and the order the sources stand in.
#include "library/source.hpp"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::library::Source;
using opensu::library::SourceInfo;
using opensu::test::expect;

void keysStayAsSaved() {
    std::vector<std::string> keys;
    for (const Source source : opensu::library::builtInSources) {
        keys.push_back(opensu::library::key(source));
        expect(opensu::library::sourceOfKey(keys.back()) == source, "a key names its own source");
    }
    expect(keys == std::vector<std::string>{"steam", "epic", "gog", "emulator", "own", "lan"},
           "the keys are the ones settings, library data and the LAN already hold");
    expect(!opensu::library::sourceOfKey("Steam") && !opensu::library::sourceOfKey(""),
           "another text names no source");
}

void aPluginsSourceStandsAfterTheStores() {
    static constexpr SourceInfo lantern{
        .key = "plugin-lantern", .label = "Lantern", .place = opensu::library::pluginPlace};
    static constexpr SourceInfo ferry{
        .key = "plugin-ferry", .label = "Ferry", .place = opensu::library::pluginPlace};
    std::vector<Source> all{Source::Own, Source{lantern}, Source::Steam, Source{ferry},
                            Source::Gog};
    std::ranges::sort(all);
    expect(all == std::vector<Source>{Source::Steam, Source::Gog, Source{ferry}, Source{lantern},
                                      Source::Own},
           "plugins' sources stand after the stores by key, before the player's own games");
    expect(!opensu::library::sourceOfKey("plugin-lantern"),
           "a plugin's key names no built-in source");
}

} // namespace

int main() try {
    keysStayAsSaved();
    aPluginsSourceStandsAfterTheStores();
    std::printf("source: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
