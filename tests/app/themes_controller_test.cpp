// Get more themes from the page to the disk, against a stand-in repository: the list and its
// states, getting a theme, using, updating and removing it, and what the buttons do on the way.
#include "themes_controller.hpp"

#include <chrono>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <vector>

#include "preferences.hpp"
#include "support/fake_interface_text.hpp"
#include "support/feed_signer.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "support/theme_repository.hpp"
#include "theme/theme_catalogue.hpp"
#include "ui/check.hpp"
#include "ui/screen_images.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using nlohmann::json;
using test::expect;
using test::ThemeRepository;
using Reading = catalogue::Downloads::Reading;

struct Rig {
    Rig(const fs::path& root, const std::string& repository, const net::FeedKey& key)
        : home{root}, preferences{settings::Store{root / "settings.json"},
                                  [](const std::string&) {
                                  }},
          settings{preferences, fs::path{OPENSU_ASSETS_DIR} / "interface-themes",
                   root / "interface-themes",
                   [this] {
                       ++shown;
                   }},
          downloads{{.folder = root / "interface-themes",
                     .index = root / "themes.json",
                     .repository = repository,
                     .kind = theme::themeKind(),
                     .check = theme::refusalOf,
                     .key = key}},
          pictures{root / "pictures"},
          controller{{.navigator = screens.navigator,
                      .chrome = chrome,
                      .images = images,
                      .pictures = pictures,
                      .downloads = downloads,
                      .settings = settings,
                      .say =
                          [this](const std::string& text, bool error) {
                              said.push_back(error ? "error: " + text : text);
                          },
                      .changed =
                          [] {
                          }}} {
    }

    void frame() {
        controller.service();
        screens.frame();
    }
    /// Frames until `holds`; refused after ten seconds.
    void until(const std::function<bool()>& holds, const char* what) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::seconds{10};
        frame();
        while (!holds()) {
            expect(std::chrono::steady_clock::now() < end, what);
            std::this_thread::sleep_for(std::chrono::milliseconds{2});
            frame();
        }
    }
    /// Opens the page, or checks again on it, and waits for the list.
    void list() {
        if (controller.isOpen()) {
            controller.refresh();
        } else {
            controller.open();
        }
        until(
            [this] {
                const Reading reading = downloads.standing().reading;
                return reading != Reading::UnderWay && reading != Reading::NotAsked;
            },
            "the list is read");
        frame();
    }
    void press(const std::string& id) {
        expect(screens.navigator.focus(id), (id + " is there to press").c_str());
        screens.navigator.act(Action::Accept);
        frame();
    }
    void untilSaid(const std::string& text) {
        until(
            [this, &text] {
                return !said.empty() && said.back() == text;
            },
            ("it says: " + text).c_str());
        frame();
    }
    [[nodiscard]] bool has(const std::string& id) {
        return screens.navigator.find(id) != nullptr;
    }
    [[nodiscard]] fs::path folderOf(const std::string& id) const {
        return home / "interface-themes" / id;
    }

    fs::path home;
    app::Preferences preferences;
    int shown{0};
    std::vector<std::string> said;
    test::InterfaceRig screens;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    const ui::Chrome chrome{.width = 1280.0f};
    app::InterfaceThemeSettings settings;
    catalogue::Downloads downloads;
    artwork::WebPictures pictures;
    app::ThemesController controller;
};

/// Publishes `themes` as the revision `revision`, signed by `signer`.
void publish(ThemeRepository& repository, const test::FeedSigner& signer, int revision,
             const json& themes) {
    const std::string index = json{{"revision", revision}, {"themes", themes}}.dump();
    repository.publish(index, signer.sign(index));
}

void aThemeIsGotUsedUpdatedAndRemoved(const fs::path& root) {
    ThemeRepository repository;
    const test::FeedSigner signer;
    const ThemeRepository::Files first{{"theme.json", test::themeManifest("Paper")}};
    repository.serve("paper", first);
    publish(repository, signer, 1, json::array({ThemeRepository::entryOf("paper", first)}));
    Rig rig{root, repository.base(), signer.key()};
    rig.frame();
    expect(rig.downloads.standing().reading == Reading::NotAsked,
           "nothing is fetched before the page opens");

    rig.list();
    expect(rig.controller.themes().size() == 1 && rig.controller.status().empty(),
           "the list has the theme");
    expect(rig.has("theme/paper"), "and the page a card of it");
    rig.press("theme/paper");
    expect(rig.has("theme/main") && !rig.has("theme/remove"), "its page offers to get it");
    rig.press("theme/main");
    rig.untilSaid("Paper is here. Use shows " OPENSU_DISPLAY_NAME " in it.");
    expect(fs::exists(rig.folderOf("paper") / "theme.json") && rig.has("theme/remove") &&
               rig.settings.current()->id == "backlit",
           "it is here, and openSU looks as before");

    rig.press("theme/main");
    expect(rig.settings.current()->id == "user/paper" && rig.shown == 1 &&
               rig.controller.find("paper")->inUse,
           "Use shows it");

    const ThemeRepository::Files second{{"theme.json", test::themeManifest("Paper 2")}};
    json entry = ThemeRepository::entryOf("paper", second);
    entry["version"] = "2";
    publish(repository, signer, 2, json::array({entry}));
    repository.serve("paper", {{"theme.json", "something else"}});
    rig.list();
    expect(rig.controller.updates() == 1 && rig.controller.find("paper")->update &&
               rig.has("theme/use"),
           "a newer one is offered, and nothing is done by itself");
    rig.press("theme/main");
    rig.untilSaid("error: Paper: theme.json is not the file that was published");
    expect(rig.settings.current()->name == "Paper" && rig.controller.find("paper")->update,
           "an update that is not what was published leaves the theme as it was");
    repository.serve("paper", second);
    rig.press("theme/main");
    rig.untilSaid("Paper is up to date");
    expect(rig.settings.current()->name == "Paper 2" && rig.controller.updates() == 0,
           "the theme in use is shown anew");

    rig.press("theme/remove");
    expect(rig.settings.current()->id == "backlit",
           "removing the one in use goes back to the default");
    rig.untilSaid("Paper removed");
    expect(!fs::exists(rig.folderOf("paper")) && rig.has("theme/main") && !rig.has("theme/remove"),
           "it is gone, and can be had again");
}

void theListSaysHowItStands(const fs::path& root) {
    ThemeRepository repository;
    const test::FeedSigner signer;
    Rig rig{root, repository.base(), signer.key()};
    rig.list();
    expect(rig.controller.themes().empty() &&
               rig.controller.nothing().starts_with("There are no themes to get yet."),
           "a repository with no index is no error");
    repository.failWith(500);
    rig.list();
    expect(rig.controller.nothing().starts_with("The themes could not be reached."),
           "one that does not answer is said to be out of reach");
    repository.failWith(0);

    const ThemeRepository::Files files{{"theme.json", test::themeManifest("Paper")}};
    repository.serve("paper", files);
    publish(repository, test::FeedSigner{}, 1,
            json::array({ThemeRepository::entryOf("paper", files)}));
    rig.list();
    expect(rig.controller.themes().empty(), "a stranger's index is not shown");
    publish(repository, signer, 1, json::array({ThemeRepository::entryOf("paper", files)}));
    rig.list();
    expect(rig.controller.themes().size() == 1, "the signed one is");
    repository.failWith(500);
    rig.list();
    expect(rig.controller.themes().size() == 1 &&
               rig.controller.status() == "New themes could not be looked for: no connection",
           "the last list stays, and the page says it may be old");
}

void thePlayersOwnFolderIsLeftAlone(const fs::path& root) {
    ThemeRepository repository;
    const test::FeedSigner signer;
    const ThemeRepository::Files files{{"theme.json", test::themeManifest("Paper")}};
    repository.serve("paper", files);
    publish(repository, signer, 1, json::array({ThemeRepository::entryOf("paper", files)}));
    fs::create_directories(root / "interface-themes" / "paper");
    std::ofstream{root / "interface-themes" / "paper" / "theme.json"}
        << test::themeManifest("Mine");
    Rig rig{root, repository.base(), signer.key()};
    rig.list();
    rig.press("theme/paper");
    expect(rig.controller.find("paper")->taken && !rig.has("theme/main") &&
               !rig.has("theme/remove"),
           "a folder of the player's own is said to be there, with nothing to press");
}

void aQueuedThemeIsCalledOff(const fs::path& root) {
    ThemeRepository repository;
    const test::FeedSigner signer;
    const ThemeRepository::Files files{{"theme.json", test::themeManifest("Paper")}};
    json themes = json::array();
    for (const char* id : {"one", "two"}) {
        repository.serve(id, files);
        themes.push_back(ThemeRepository::entryOf(id, files, id));
    }
    publish(repository, signer, 1, themes);
    Rig rig{root, repository.base(), signer.key()};
    rig.list();
    rig.controller.get("one");
    rig.controller.get("two");
    rig.controller.cancel("two");
    rig.until(
        [&rig] {
            return rig.downloads.standing().work.empty();
        },
        "the work ends");
    const bool there = fs::exists(rig.folderOf("two"));
    expect(there == rig.controller.find("two")->installed && rig.controller.find("one")->installed,
           "what was called off is not half there, and the other came");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "themes_controller"};
    aThemeIsGotUsedUpdatedAndRemoved(scratch.path() / "flow");
    theListSaysHowItStands(scratch.path() / "states");
    thePlayersOwnFolderIsLeftAlone(scratch.path() / "own");
    aQueuedThemeIsCalledOff(scratch.path() / "queue");
    std::printf("themes controller: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
