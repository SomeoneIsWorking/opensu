// Home's shelf over the real shell, library and preferences: nothing built before the first
// catalog; the library, the preferences it is made of, the style and the games running each have it
// built again, once for however many came, its focused game kept; what it does not show leaves it.
#include "home_shelf.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

library::Game game(const std::string& name) {
    library::Game out;
    out.id = "epic:" + name;
    out.source = library::Source::Epic;
    out.sourceId = name;
    out.title = name;
    out.installed = true;
    return out;
}

struct Rig {
    explicit Rig(const fs::path& file)
        : preferences{settings::Store{file}, [](const std::string&) {
                      }} {
        preferences.values().view.sort = library::SortKey::Name;
        shelf.follow(playing);
    }

    void list() {
        library.list({.games = {game("Ant"), game("Bee"), game("Cat")},
                      .sources = {{.source = library::Source::Epic,
                                   .availability = library::Availability::Ready,
                                   .detail = {}}}});
    }
    /// How many times the tiles were replaced.
    [[nodiscard]] std::uint64_t built() const {
        return shell.shelf().replaced().get();
    }
    [[nodiscard]] std::vector<std::string> titles() const {
        std::vector<std::string> out;
        for (const ui::Tile& tile : shell.shelf().tiles()) {
            if (const auto* shown = std::get_if<library::Game>(&tile.item)) {
                out.push_back(shown->title);
            }
        }
        return out;
    }

    app::Preferences preferences;
    app::ListedLibrary library;
    ui::Shell shell{1280, 800, config::HomeMode::Standard, "."};
    app::ShelfOptions options{preferences,
                              {.applyLayout = {},
                               .filterChoices = {},
                               .makeFolder = {},
                               .style =
                                   [] {
                                       return config::InterfaceStyle::Tiles;
                                   },
                               .styles =
                                   [] {
                                       return std::vector{config::InterfaceStyle::Tiles};
                                   },
                               .pickStyle = {},
                               .homeMode = {},
                               .previews = {}}};
    library::ShelfBrowser browser;
    observe::Observable<std::vector<std::string>> playing;
    app::HomeShelf shelf{{.shell = shell,
                          .library = library,
                          .preferences = preferences,
                          .options = options,
                          .browser = browser},
                         {.searching =
                              [] {
                                  return false;
                              },
                          .adds =
                              [] {
                                  return std::vector<library::AddTile>{};
                              },
                          .dress =
                              [](std::vector<library::ShelfItem>&) {
                              },
                          .downloading =
                              [] {
                                  return std::vector<std::string>{};
                              }}};
};

using Titles = std::vector<std::string>;

void followsWhatItIsMadeOf(const fs::path& root) {
    Rig rig{root / "follows" / "settings.json"};
    rig.preferences.save();
    rig.shelf.catchUp();
    expect(rig.built() == 0, "nothing is built before the first catalog");

    rig.list();
    expect(rig.built() == 0, "a change alone builds nothing");
    rig.shelf.catchUp();
    expect(rig.built() == 1 && rig.titles() == Titles{"Ant", "Bee", "Cat"},
           "the catalog's games show");
    expect(rig.shell.status() == "3 games · 3 installed", "and are counted");
    rig.shelf.catchUp();
    expect(rig.built() == 1, "with nothing changed it stays");

    expect(rig.shell.home().focusTile(2), "Cat takes the focus");
    rig.preferences.values().hidden.set(game("Ant"), true);
    rig.preferences.save();
    rig.library.amend([](std::vector<library::Game>& games) {
        games[1].title = "Bat";
    });
    rig.shelf.catchUp();
    expect(rig.built() == 2 && rig.titles() == Titles{"Bat", "Cat"},
           "two changes in a turn are built once");
    const library::Game* focused = rig.shell.home().focusedGame();
    expect(focused != nullptr && focused->title == "Cat", "the focused game keeps the focus");

    rig.playing.set({"epic:Cat"});
    rig.shelf.catchUp();
    expect(rig.titles() == Titles{"Cat", "Bat"}, "a running game leads");
    rig.playing.set({});
    rig.shelf.catchUp();
    expect(rig.titles() == Titles{"Bat", "Cat"}, "and goes back as it ends");
}

void leavesWhatItDoesNotShow(const fs::path& root) {
    Rig rig{root / "leaves" / "settings.json"};
    rig.list();
    rig.shelf.catchUp();
    rig.preferences.values().interfaceVolume = 50;
    rig.preferences.save();
    rig.library.keepWideArt("epic:Ant", "ant.jpg", {});
    rig.shelf.catchUp();
    expect(rig.built() == 1, "another setting and arrived art build nothing");
    expect(rig.library.find("epic:Ant")->artworkWide == "ant.jpg", "the art is the library's");
}

void goingSomewhereAndAnotherStyleBuild(const fs::path& root) {
    Rig rig{root / "goes" / "settings.json"};
    rig.list();
    rig.shelf.show(1);
    expect(rig.built() == 1 && rig.shell.home().focusIndex() == 1,
           "going somewhere builds at once");
    rig.shelf.catchUp();
    expect(rig.built() == 1, "and is not built again for the change it already shows");
    expect(rig.shell.setStyle(config::InterfaceStyle::Split), "another style shows");
    rig.shelf.catchUp();
    expect(rig.built() == 2 && rig.titles().size() == 3, "it gets the tiles");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "home-shelf";
    fs::remove_all(root);
    fs::create_directories(root);
    followsWhatItIsMadeOf(root);
    leavesWhatItDoesNotShow(root);
    goingSomewhereAndAnotherStyleBuild(root);
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
