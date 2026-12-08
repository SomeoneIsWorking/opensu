// Prism Launcher's instances as games: the listing's JSON and the game each instance starts.

#include "library/prism_instances.hpp"

#include <cstdio>
#include <string>
#include <vector>

#include "check.hpp"

namespace {

using namespace paintedwall::library;
using paintedwall::test::expect;
using paintedwall::test::need;

own::Entry shelf() {
    return own::Entry{.id = "folder-1",
                      .title = "Prism Launcher (Controller)",
                      .file = "/usr/bin/flatpak",
                      .origin = own::Origin::Folder,
                      .originId = "/var/lib/flatpak/exports/share/applications/"
                                  "org.prismlauncher.PrismLauncher.Gamepad.desktop",
                      .command = {"/usr/bin/flatpak", "run", "--command=prismlauncher",
                                  "org.prismlauncher.PrismLauncher", "--gamepad"}};
}

void theListingParses() {
    const std::vector<prism::Instance> instances = need(
        prism::parseInstances(
            R"({"instances":[{"id":"1.21","name":"Survival","icon":"/home/p/icons/grass.png",)"
            R"("iconKey":"grass","lastPlayed":1765190000000,"running":false},)"
            R"({"id":"modded","name":"","icon":null,"iconKey":"flame","lastPlayed":null,"running":true},)"
            R"({"name":"no id"}]})"),
        "the listing parses");
    expect(instances.size() == 2, "an instance without an id is left out");
    expect(instances[0].id == "1.21" && instances[0].name == "Survival" &&
               instances[0].icon == "/home/p/icons/grass.png",
           "an instance keeps its id, name and icon file");
    expect(instances[1].name == "modded" && instances[1].icon.empty(),
           "a nameless instance is named by its id; a built-in icon is none");
    expect(!prism::parseInstances("Prism could not reach the running launcher").has_value() &&
               !prism::parseInstances(R"({"other":[]})").has_value(),
           "anything else is no listing");
}

void eachInstanceIsAGame() {
    expect(prism::isShelf(shelf()), "the controller entry is Prism's shelf");
    own::Entry plain = shelf();
    plain.command.pop_back();
    expect(!prism::isShelf(plain), "Prism's own entry, without --gamepad, is not");

    const std::vector<own::Entry> games =
        prism::gamesOf(shelf(), {{.id = "1.21", .name = "Survival", .icon = "/i/grass.png"},
                                 {.id = "modded", .name = "Modded", .icon = ""}});
    expect(games.size() == 2, "one game per instance");
    expect(games[0].title == "Survival" && games[0].icon == "/i/grass.png",
           "named and pictured as Prism shows it");
    expect(games[0].command.back() == "1.21" &&
               games[0].command[games[0].command.size() - 2] == "--launch" &&
               games[0].command[4] == "--gamepad",
           "started on the controller shelf with --launch <id>");
    expect(games[0].id != games[1].id && games[0].id != shelf().id &&
               games[0].id == prism::gamesOf(shelf(), {{.id = "1.21", .name = "Survival"}})[0].id,
           "each has its own id, the same on every listing");
}

} // namespace

int main() {
    theListingParses();
    eachInstanceIsAGame();
    std::printf("prism_instances: all checks passed\n");
    return 0;
}
