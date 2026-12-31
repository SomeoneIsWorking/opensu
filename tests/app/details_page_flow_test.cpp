// The details page on the interface toolkit, driven through the navigator as the shell drives it:
// its launch button and rows reach their hooks, Uninstall asks first, the page follows the game,
// and the breadcrumb trail built from the shell's state.
#include "breadcrumb_trail.hpp"
#include "details_controller.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <initializer_list>
#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "library/game_builds.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using opensu::test::expect;

library::Game rom(const std::string& id) {
    library::Game game;
    game.id = id;
    game.title = "Kirby";
    game.source = library::Source::Rom;
    game.sourceId = "switch";
    game.installed = true;
    game.emulatorOptions = {
        library::EmulatorOption{
            "Eden", true, library::LaunchSpec{"eden", {}}, "eden", false, {}, {}, {}, {}, false},
        library::EmulatorOption{"Ryujinx",
                                true,
                                library::LaunchSpec{"ryujinx", {}},
                                "ryujinx",
                                false,
                                {},
                                {},
                                {},
                                {},
                                false}};
    game.emulator = "Eden";
    return game;
}

struct Rig {
    test::InterfaceRig ui;
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    const ui::Chrome chrome{.width = 1280.0f};
    audio::SdlSoundPlayer sounds;
    app::Preferences preferences;
    app::GameSettings gameSettings;
    app::PortSession ports;
    library::Game game;
    std::vector<std::string> calls;
    bool onHome{false};
    /// Whether the grid shows the game's tile.
    bool tileShown{true};
    /// Whether the game's cover is on its way.
    bool artComing{false};
    /// What the Copy saves row reads; empty for no row.
    std::string savesOffer;
    app::SharedSaves::View sharedSaves;
    /// What the last Game settings page opened holds besides its settings.
    std::function<std::vector<ui::SettingsCategory>()> settingsRows;
    /// The copy on its way.
    std::string installingId;
    /// How far `installingId`'s install is.
    std::string installed;
    /// The game being updated, and how far.
    std::string updatingId;
    std::string verifyingId;
    std::string verified;
    std::string updated;
    /// Whether a paired host's game can be copied here and how that stands.
    std::optional<std::string> copyState{std::string{}};
    /// Whether it can be played here from its files there and how that stands.
    std::optional<std::string> fromHost;
    std::vector<ui::ElsewhereInstall> elsewhere;
    bool needsSteam = false;
    /// How the game's entry in Applications starts it.
    bool workshop{false};
    /// How many of the game's achievements are unlocked.
    std::optional<std::string> achievements;
    std::optional<std::string> appEntry;
    /// The store copies with rows of their own.
    std::vector<library::Game> copies;
    /// Why `Installs` would refuse the uninstall; empty when it would not.
    std::string refusal;
    app::EmulatorDownloads downloads;
    app::UninstallPrompt uninstall;
    /// Why `Installs` would refuse the update; empty when it would not.
    std::string updateRefusal;
    app::UpdateRequest update;
    /// Counts the changes of the library the page reads its game from.
    observe::Observable<int> library{0};
    /// Every game's job under way, by its id, of which the page reads its own.
    observe::Observable<std::map<std::string, std::string>> jobs;
    app::DetailsController controller;

    explicit Rig(const fs::path& dir)
        : preferences{settings::Store{dir / "settings.json"},
                      [](const std::string&) {
                      }},
          gameSettings{settings::GameSettingsStore{dir / settings::gameSettingsFile},
                       dir / settings::settingsFile,
                       [](const std::string&) {
                       }},
          ports{dir, dir / "ports",
                [](const std::string&, bool) {
                }},
          game{rom("rom:/r/Kirby.nsp")},
          downloads{library::roms::EmulatorSetup{},
                    app::EmulatorDownloads::Hooks{[](const std::string&, bool) {
                                                  },
                                                  [] {
                                                  },
                                                  [] {
                                                      return false;
                                                  }}},
          uninstall{app::UninstallPrompt::Hooks{
              [this](const library::Game&) {
                  return app::Removal{.refusal = refusal,
                                      .what = "legendary deletes the Epic copy"};
              },
              [this](const library::Game& removed) {
                  calls.push_back("uninstall " + library::buildKey(removed));
                  return std::string{};
              },
              [this](const std::string& text, bool) {
                  calls.push_back("say " + text);
              }}},
          update{app::UpdateRequest::Hooks{[this](const library::Game& updated) {
                                               calls.push_back("update " + updated.id);
                                               return updateRefusal;
                                           },
                                           [this](const std::string& text, bool) {
                                               calls.push_back("say " + text);
                                           },
                                           [this](const library::Game& checked) {
                                               calls.push_back("verify " + checked.id);
                                               return std::string{};
                                           },
                                           [this](const library::Game& asked) {
                                               return asked.id == updatingId ||
                                                      asked.id == verifyingId;
                                           },
                                           [this](const library::Game& shown) {
                                               calls.push_back("downloads " + shown.id);
                                           }}},
          controller{app::DetailsController::Place{ui.navigator, chrome, images}, sounds,
                     app::DetailsController::Services{preferences, gameSettings, ports, downloads,
                                                      uninstall, update},
                     app::DetailsController::Hooks{
                         [this] {
                             return &game;
                         },
                         [this](const std::string& id) {
                             return tileShown && (id == game.id || !copies.empty())
                                        ? std::optional{game}
                                        : std::nullopt;
                         },
                         [this](const std::string& id) {
                             return id == game.id ? std::optional{game} : std::nullopt;
                         },
                         [this](const library::Game& launched) {
                             calls.push_back("launch " + library::buildKey(launched));
                         },
                         [this](const library::Game& joined, app::RemoteSeat seat) {
                             calls.push_back((seat == app::RemoteSeat::Beside     ? "join "
                                              : seat == app::RemoteSeat::TakeOver ? "take over "
                                                                                  : "sit in ") +
                                             joined.id);
                         },
                         [](const library::Game&) {
                             return false;
                         },
                         [](const library::Game&) {
                         },
                         [this](const library::Game&, bool hidden) {
                             calls.push_back(hidden ? "hide" : "show");
                         },
                         [this](const library::Game&) {
                             return onHome;
                         },
                         [](const library::Game&) {
                             return false;
                         },
                         [this](const library::Game&, bool on) {
                             calls.push_back(on ? "add home" : "remove home");
                         },
                         [this](const std::string& text, bool) {
                             calls.push_back("say " + text);
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("controls " + opened.id);
                         },
                         [this](const library::Game& opened,
                                std::function<std::vector<ui::SettingsCategory>()> rows) {
                             calls.push_back("settings " + opened.id);
                             settingsRows = std::move(rows);
                         },
                         [](const library::Game&) {
                             return std::optional<std::vector<std::string>>{};
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("artwork " + opened.id);
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("rename " + opened.id);
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("change file " + opened.id);
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("remove " + opened.id);
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("launch options " + opened.id);
                         },
                         [this](const std::string& id) {
                             return id == game.id && artComing;
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("match " + opened.id);
                         },
                         [this](const library::Game& read) {
                             calls.push_back("read " + read.id);
                         },
                         [this](const library::Game&) {
                             return savesOffer;
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("saves " + opened.id);
                         },
                         [this](const library::Game&) {
                             return sharedSaves;
                         },
                         [this](const library::Game& synced) {
                             calls.push_back("sync saves " + synced.id);
                         },
                         [](const library::Game&) {
                             return std::optional<retro::ResumeHeader>{};
                         },
                         [](const library::Game&) {
                             return std::string{};
                         },
                         [] {
                             return std::vector<ui::GameSettingsView::Partner>{};
                         },
                         [](const library::Game&, const std::string&) {
                         },
                         [](const library::Game&) {
                         },
                         [this](const library::Game&) {
                             return copies;
                         },
                         [this](const library::Game& asked) {
                             return asked.id == installingId ? std::optional{installed}
                                                             : std::optional<std::string>{};
                         },
                         [](const library::Game&) {
                             return std::string{};
                         },
                         [this](const library::Game& asked) {
                             return asked.id == updatingId ? std::optional{updated}
                                                           : std::optional<std::string>{};
                         },
                         [this](const library::Game& asked) {
                             return asked.id == verifyingId ? std::optional{verified}
                                                            : std::optional<std::string>{};
                         },
                         [this](const library::Game& wanted) {
                             calls.push_back("copy " + wanted.id);
                         },
                         [this](const library::Game& game) {
                             return game.source == library::Source::Remote
                                        ? copyState
                                        : std::optional<std::string>{};
                         },
                         [this](const library::Game& wanted) {
                             calls.push_back("from host " + wanted.id);
                         },
                         [this](const library::Game& game) {
                             return game.source == library::Source::Remote
                                        ? fromHost
                                        : std::optional<std::string>{};
                         },
                         [this](const library::Game&) {
                             return elsewhere;
                         },
                         [this](const library::Game& wanted, const std::string& deviceId) {
                             calls.push_back("install " + wanted.id + " on " + deviceId);
                         },
                         [this](const library::Game& version) {
                             calls.push_back("default " + version.id);
                             std::ranges::stable_partition(copies, [&](const library::Game& copy) {
                                 return copy.id == version.id;
                             });
                         },
                         [](const library::Game&) {
                             return std::vector<std::string>{};
                         },
                         [this](const library::Game& port, const std::string& title) {
                             calls.push_back("join " + port.id + " to " + title);
                         },
                         [] {
                         },
                         [this](const library::Game&) {
                             return appEntry;
                         },
                         [this](const library::Game& entered) {
                             calls.push_back("app entry " + entered.id);
                         },
                         [this](const library::Game&) {
                             return workshop;
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("workshop " + opened.id);
                         },
                         [](const library::Game&) {
                             return false;
                         },
                         [](const library::Game&) {
                         },
                         [this](const library::Game&) {
                             return achievements;
                         },
                         [this](const library::Game& opened) {
                             calls.push_back("achievements " + opened.id);
                         },
                         [this] {
                             calls.push_back("steam copies");
                         },
                         [this](const library::Game&) {
                             return needsSteam;
                         },
                         [this] {
                             calls.push_back("steam sign-in");
                         }}} {
        controller.follow(library);
        controller.follow(preferences.observed());
        controller.follow(gameSettings.observed());
        controller.follow(jobs, [this](const app::DetailsController::Shown& page) {
            return page.each([this](const library::Game& shown) {
                const auto job = jobs.get().find(shown.id);
                return job == jobs.get().end() ? std::string{} : job->second;
            });
        });
    }

    /// The library changes: the page shows its game again at the loop's next turn.
    void changed() {
        library.set(library.get() + 1);
        controller.service();
    }
    /// Runs row `id`, then the loop's turn.
    void run(const std::string& id, int step) {
        controller.run(id, step);
        controller.service();
    }

    /// Opens the page; the saves read it asks for is checked by `copySavesOpens`.
    void open() {
        controller.open();
        ui.frame(1.0);
        std::erase_if(calls, [](const std::string& call) {
            return call.starts_with("read ");
        });
    }
    /// Each action as a press, the stack settled after it.
    void press(std::initializer_list<Action> actions) {
        for (const Action action : actions) {
            ui.navigator.act(action);
            controller.service();
            ui.frame(1.0);
        }
    }
    [[nodiscard]] std::string top() const {
        const gpu2d::ui::Screen* screen = ui.navigator.top();
        return screen == nullptr ? std::string{} : screen->id();
    }
    [[nodiscard]] std::string focused() const {
        return ui.navigator.focused();
    }
    [[nodiscard]] const ui::SettingsRow& row(std::string_view id) const {
        const ui::SettingsRow* found = ui::settingsRowOf(*controller.details(), game.id, id);
        expect(found != nullptr, "the row is on Game settings");
        return *found;
    }
};

void buttonsDoWhatTheyName(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(rig.controller.isOpen() && rig.top() == "details" &&
               rig.focused() == ui::detailsLaunchId,
           "A on a game's tile opens its details on Play");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"launch rom:/r/Kirby.nsp"} &&
               rig.controller.isOpen(),
           "Play launches the page's game and the page stays");
    rig.calls.clear();
    rig.press({Action::Down});
    expect(rig.focused() == ui::detailsHomeId, "Add to Home follows Play");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"add home"} && rig.controller.isOpen(),
           "Add to Home puts the game on Home and the page stays");
    rig.calls.clear();
    rig.press({Action::Down, Action::Accept});
    expect(rig.calls == std::vector<std::string>{"hide"} && !rig.controller.isOpen(),
           "Hide hides the game and closes the page");
}

library::Game storeCopy(library::Source source, const std::string& id, bool installed) {
    library::Game copy;
    copy.id = id;
    copy.title = "Hades";
    copy.source = source;
    copy.installed = installed;
    copy.severalStores = true;
    return copy;
}

void aRowPerStoreCopy(const fs::path& dir) {
    Rig rig{dir};
    rig.copies = {storeCopy(library::Source::Steam, "steam:1", true),
                  storeCopy(library::Source::Epic, "epic:h", true)};
    rig.game = rig.copies.front();
    rig.controller.open();
    rig.ui.frame(1.0);
    expect((rig.calls == std::vector<std::string>{"read steam:1", "read epic:h"}),
           "the page reads each copy's saves");
    rig.calls.clear();
    expect(rig.focused() == ui::detailsLaunchId, "Play is focused");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"launch steam:1"}, "Play is the top copy's");
    rig.calls.clear();

    rig.press({Action::Down});
    expect(rig.focused() == ui::copyRowId("epic:h", ui::detailsLaunchId),
           "the other version's Play follows it");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"launch epic:h"}, "which plays that copy");
    rig.calls.clear();

    rig.press({Action::Down, Action::Down, Action::Down});
    expect(rig.focused() == ui::detailsSettingsId &&
               ui::actionOf(*rig.controller.details(), ui::detailsSettingsId)->label ==
                   "Game settings",
           "one Game settings for the title");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"settings steam:1"}, "opened on the top copy");
    rig.calls.clear();
    rig.press({Action::Down});
    expect(rig.focused() == ui::detailsMoreId &&
               ui::actionOf(*rig.controller.details(), ui::detailsMoreId)->label == "More",
           "More follows it");
    rig.press({Action::Accept});
    expect(rig.top() == "details.more" &&
               rig.focused() == ui::copyRowId("steam:1", ui::detailsUninstallId),
           "with every version here, More has each one's Uninstall");
    rig.press({Action::Down});
    expect(rig.focused() == ui::copyRowId("epic:h", ui::detailsUninstallId),
           "the other's after it");
    rig.press({Action::Accept});
    expect(rig.ui.navigator.top()->title() == "Uninstall the Epic copy of Hades?",
           "the confirmation names the copy");
    rig.press({Action::Accept});
    expect(rig.calls.front() == "uninstall epic:h", "the row acts on its own copy");
    rig.calls.clear();
    rig.press({Action::Back});
    expect(rig.top() == "details" && rig.focused() == ui::detailsMoreId,
           "Back returns to the More row");
    rig.run(ui::copyRowId("epic:h", ui::detailsDefaultId), 0);
    expect(rig.calls == std::vector<std::string>{"default epic:h"},
           "Make default acts on its version");
    rig.calls.clear();
    expect(rig.controller.details()->launch.gameId == "epic:h" && rig.top() == "details" &&
               rig.focused() == ui::detailsLaunchId,
           "the new default leads the page at once, its Play focused");

    rig.game = rig.copies.back();
    rig.copies = {rig.copies.back(), rig.copies.front()};
    rig.changed();
    expect(rig.controller.details()->launch.gameId == "epic:h",
           "a new top copy from elsewhere moves no row while the page is open");
    rig.press({Action::Back});
    rig.open();
    expect(rig.controller.details()->launch.gameId == "steam:1",
           "it leads when the page opens again");
}

void aPlayPerBuild(const fs::path& dir) {
    Rig rig{dir};
    library::Game both = storeCopy(library::Source::Steam, "steam:1", true);
    both.severalStores = false;
    both.otherBuild = library::BuildInstall{.windowsInstall = true, .fromFumarole = true};
    rig.copies = library::buildsOf(both);
    rig.game = std::move(both);
    rig.open();
    rig.press({Action::Accept, Action::Down, Action::Accept});
    expect((rig.calls == std::vector<std::string>{"launch steam:1", "launch steam:1@windows"}),
           "each Play starts its own build");
    rig.calls.clear();
    rig.run(ui::copyRowId("steam:1@windows", ui::detailsUninstallId), 0);
    rig.ui.frame(1.0);
    expect(rig.ui.navigator.top()->title() == "Uninstall the Windows build of Hades?",
           "the confirmation names the build");
    rig.press({Action::Accept});
    expect(!rig.calls.empty() && rig.calls.front() == "uninstall steam:1@windows",
           "and only that one goes");
}

/// The host starts the game while the page is open, then it ends.
void theGameStartsElsewhere(const fs::path& dir) {
    Rig rig{dir};
    rig.copyState.reset();
    library::Game desk = storeCopy(library::Source::Remote, "lan:desk:1", true);
    desk.hostId = "desk";
    desk.hostName = "Desk";
    rig.copies = {storeCopy(library::Source::Steam, "steam:1", true), desk};
    rig.game = rig.copies.front();
    rig.open();
    expect(rig.controller.details()->launch.label == "Play", "nothing runs: Play leads");
    rig.copies[1].playingAs = {"ben"};
    rig.copies[1].seats = {.on = {"Deck"}};
    rig.changed();
    rig.ui.frame(1.0);
    expect(rig.focused() == ui::detailsLaunchId, "the first button stays under the press");
    rig.press({Action::Accept, Action::Down, Action::Accept});
    expect((rig.calls == std::vector<std::string>{"join lan:desk:1", "take over lan:desk:1"}),
           "Join leads, and Continue here follows it, neither with a question on this device");
    rig.calls.clear();
    rig.copies[1].playingAs.clear();
    rig.copies[1].seats = {};
    rig.changed();
    expect(rig.controller.details()->launch.label == "Play", "and Play again once it ended");
}

void nothingInstalledLeadsWithInstall(const fs::path& dir) {
    Rig rig{dir};
    rig.copies = {storeCopy(library::Source::Steam, "steam:1", false),
                  storeCopy(library::Source::Epic, "epic:h", false)};
    rig.game = rig.copies.front();
    rig.open();
    expect(rig.focused() == ui::detailsLaunchId &&
               rig.controller.details()->launch.label == "Install (Steam)",
           "the top copy's Install is the primary row");
    rig.press({Action::Accept});
    expect(rig.calls.back() == "launch steam:1", "and behaves as Play does");
    rig.controller.openPage(std::string{ui::detailsMoreId});
    rig.ui.frame(1.0);
    const std::vector<ui::SettingsRow>& more = rig.controller.details()->more;
    expect(more.size() == 1 && more[0].id == ui::copyRowId("epic:h", ui::detailsInstallId),
           "More leads with the other copy's Install");
}

void installShowsItsInstall(const fs::path& dir) {
    Rig rig{dir};
    rig.copies = {storeCopy(library::Source::Epic, "epic:h", false)};
    rig.game = rig.copies.front();
    rig.installingId = "epic:h";
    rig.installed = "42%";
    rig.open();
    expect(rig.controller.details()->launch.label == "Installing · 42%",
           "Install says the game is installing, and how far");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"launch epic:h"},
           "pressing it starts the game, which says how far its download is");
    rig.installingId.clear();
    rig.changed();
    expect(rig.controller.details()->launch.label == "Install", "Install again once it is not");
}

void aStoreSectionFollowsItsInstall(const fs::path& dir) {
    Rig rig{dir};
    rig.copies = {storeCopy(library::Source::Gog, "gog:1", true),
                  storeCopy(library::Source::Epic, "epic:h", false)};
    rig.copies[0].windowsInstall = true;
    rig.copies[1].windowsInstall = true;
    rig.game = rig.copies.front();
    rig.open();
    const auto heading = [&rig](const char* store) {
        return std::ranges::any_of(
            rig.controller.details()->settingsRows, [store](const ui::SettingsCategory& category) {
                return std::ranges::any_of(category.rows, [store](const ui::SettingsRow& row) {
                    return row.kind == ui::RowKind::Heading && row.label == store;
                });
            });
    };
    expect(heading("GOG") && !heading("Epic"), "only what is installed has a section");
    rig.installingId = "epic:h";
    rig.changed();
    expect(heading("Epic"), "a copy on its way has one too");
    rig.installingId.clear();
    rig.changed();
    expect(!heading("Epic"), "and it goes when the install does");
}

library::Game hostRom() {
    library::Game game;
    game.id = "lan:fedora:rom:/r/Ben10.iso";
    game.title = "Ben 10";
    game.source = library::Source::Remote;
    game.hostId = "fedora";
    game.hostName = "fedora";
    game.remote.source = library::key(library::Source::Rom);
    game.installed = true;
    return game;
}

void copyToThisDevice(const fs::path& dir) {
    Rig rig{dir};
    rig.game = hostRom();
    rig.open();
    const ui::SettingsRow* row = ui::actionOf(*rig.controller.details(), ui::detailsCopyHereId);
    expect(row != nullptr && row->label == "Copy to this device" && row->value.empty(),
           "a paired host's ROM can be copied here");
    rig.run(row->id, 0);
    expect((rig.calls == std::vector<std::string>{"copy lan:fedora:rom:/r/Ben10.iso"}),
           "the row asks for the copy");
    rig.copyState = "42 %";
    rig.changed();
    row = ui::actionOf(*rig.controller.details(), ui::detailsCopyHereId);
    expect(row != nullptr && row->value == "42 %", "the row shows how the copy stands");

    Rig both{dir};
    library::Game here = rom("rom:/r/Ben10.iso");
    here.title = "Ben 10";
    both.copies = {here, hostRom()};
    both.game = std::move(here);
    both.open();
    const auto copyRows = [&both] {
        return std::ranges::count_if(both.controller.details()->actions,
                                     [](const ui::SettingsRow& r) {
                                         return ui::copyRowOf(r.id).id == ui::detailsCopyHereId;
                                     });
    };
    expect(copyRows() == 0, "with a copy here there is nothing to copy");

    Rig drive{dir};
    drive.game = hostRom();
    drive.game.remote.source = library::key(library::Source::Gog);
    drive.fromHost = std::string{};
    drive.open();
    row = ui::actionOf(*drive.controller.details(), ui::detailsPlayFromHostId);
    expect(row != nullptr && row->label == "Play from fedora",
           "a game that starts from its folder can be played from there");
    drive.run(row->id, 0);
    expect((drive.calls == std::vector<std::string>{"from host lan:fedora:rom:/r/Ben10.iso"}),
           "the row asks for that");

    Rig steam{dir};
    steam.game = hostRom();
    steam.game.remote.source = library::key(library::Source::Steam);
    steam.copyState.reset();
    steam.open();
    expect(ui::actionOf(*steam.controller.details(), ui::detailsCopyHereId) == nullptr,
           "a game nothing here can take over has no row");
}

void installOnAnotherDevice(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    const std::string row = std::string{ui::detailsInstallOnPrefix} + "fedora";
    expect(ui::actionOf(*rig.controller.details(), row) == nullptr,
           "without a paired device that could install it there is no row");
    rig.elsewhere = {{.deviceId = "fedora", .label = "Install on Fedora"}};
    rig.changed();
    const ui::SettingsRow* shown = ui::actionOf(*rig.controller.details(), row);
    expect(shown != nullptr && shown->label == "Install on Fedora", "one offers it by name");
    rig.run(shown->id, 0);
    expect(rig.calls == std::vector<std::string>{"install " + rig.game.id + " on fedora"},
           "the row asks for that device");
    rig.elsewhere = {{.deviceId = "fedora", .label = "Installing on Fedora · 42%"}};
    rig.changed();
    expect(ui::actionOf(*rig.controller.details(), row)->label == "Installing on Fedora · 42%",
           "while it runs the row says how far it is");
}

void installHereAsksForSteam(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(ui::actionOf(*rig.controller.details(), ui::detailsInstallHereId) == nullptr,
           "a game this device needs no sign-in for has no Install here row");
    rig.needsSteam = true;
    rig.changed();
    const ui::SettingsRow* shown =
        ui::actionOf(*rig.controller.details(), ui::detailsInstallHereId);
    expect(shown != nullptr && shown->value == "Sign in to Steam",
           "a paired host's Steam game says what installing it here needs");
    rig.run(shown->id, 0);
    expect(rig.calls == std::vector<std::string>{"steam sign-in"}, "the row opens the sign-in");
}

void backClosesWithoutActing(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    rig.press({Action::Back});
    expect(!rig.controller.isOpen() && rig.calls.empty(),
           "B closes the page and does nothing else");
    rig.open();
    rig.controller.openPage(ui::copyRowId(rig.game.id, ui::detailsArtworkId));
    expect(rig.calls == std::vector<std::string>{"artwork rom:/r/Kirby.nsp"} &&
               rig.controller.isOpen(),
           "Choose artwork opens the cover picker over the page");
    rig.calls.clear();
    rig.controller.openPage(ui::copyRowId(rig.game.id, ui::detailsControlsId));
    expect(rig.calls == std::vector<std::string>{"controls rom:/r/Kirby.nsp"} &&
               rig.controller.isOpen(),
           "Controls opens the game's mapping over the page");
    rig.calls.clear();
    rig.ui.navigator.focus(ui::detailsBackId);
    rig.press({Action::Accept});
    expect(!rig.controller.isOpen() && rig.calls.empty(), "the Back row closes it too");
}

/// The Game settings panel over a running game acts whatever the grid behind it shows.
void panelRowsActWithoutATile(const fs::path& dir) {
    Rig rig{dir};
    rig.tileShown = false;
    rig.controller.openPage(ui::copyRowId(rig.game.id, ui::detailsControlsId));
    expect(rig.calls == std::vector<std::string>{"controls rom:/r/Kirby.nsp"} &&
               !rig.controller.isOpen(),
           "Button mapping opens for the running game while the grid shows another page");
}

library::Game fortnite() {
    library::Game game;
    game.id = "epic:Fortnite";
    game.title = "Fortnite";
    game.source = library::Source::Epic;
    game.sourceId = "Fortnite";
    game.installed = true;
    return game;
}

void uninstallAsksFirst(const fs::path& dir) {
    Rig rig{dir};
    rig.game = fortnite();
    rig.open();
    rig.press({Action::Down, Action::Down, Action::Down, Action::Down, Action::Accept});
    expect(rig.top() == "details.more" && rig.focused() == ui::detailsUninstallId,
           "a one-store game's Uninstall is on More");
    rig.press({Action::Accept});
    expect(rig.calls.empty() && rig.top() == "dialog" &&
               rig.ui.navigator.top()->title() == "Uninstall Fortnite?" &&
               rig.focused() == "dialog/1",
           "A asks first, its Uninstall focused, and removes nothing");
    rig.press({Action::Back});
    expect(rig.calls.empty() && rig.top() == "details.more" &&
               rig.focused() == ui::detailsUninstallId,
           "Back keeps the game and the page");
    rig.press({Action::Accept, Action::Accept});
    expect((rig.calls ==
            std::vector<std::string>{"uninstall epic:Fortnite", "say Uninstalling Fortnite."}) &&
               rig.top() == "details.more",
           "A, A starts the uninstall and the page stays");
    rig.calls.clear();
    rig.refusal = "Fortnite is still installing";
    rig.press({Action::Accept});
    expect((rig.calls ==
            std::vector<std::string>{
                "say Couldn't uninstall Fortnite. Fortnite is still installing."}) &&
               rig.top() == "details.more",
           "a refused Uninstall says why and asks nothing");
}

void updateStartsWithOnePress(const fs::path& dir) {
    Rig rig{dir};
    rig.game = library::Game{};
    rig.game.id = "gog:2";
    rig.game.title = "Beta";
    rig.game.source = library::Source::Gog;
    rig.game.sourceId = "2";
    rig.game.installed = true;
    rig.open();
    expect(ui::actionOf(*rig.controller.details(), ui::detailsUpdateId) == nullptr,
           "a game with no update known has no Update");
    rig.controller.close();
    rig.ui.frame(1.0);
    rig.game.updateAvailable = true;
    rig.open();
    rig.press({Action::Down});
    expect(rig.focused() == ui::detailsUpdateId, "Update follows Play");
    rig.press({Action::Accept});
    expect((rig.calls == std::vector<std::string>{"update gog:2", "say Updating Beta."}) &&
               rig.controller.isOpen(),
           "one press starts the update and the page stays");
    rig.calls.clear();
    rig.updatingId = "gog:2";
    rig.updated = "42%";
    rig.changed();
    const ui::SettingsRow* updating = ui::actionOf(*rig.controller.details(), ui::detailsUpdateId);
    expect(updating != nullptr && updating->label == "Updating · 42%",
           "while it updates, Update says so and how far");
    rig.press({Action::Accept});
    expect(rig.calls == std::vector<std::string>{"downloads gog:2"},
           "pressing it then shows the update in Downloads rather than starting another");
    rig.updatingId.clear();
    rig.changed();
    rig.calls.clear();
    rig.updateRefusal = "Beta is running";
    rig.press({Action::Accept});
    expect((rig.calls ==
            std::vector<std::string>{"update gog:2", "say Couldn't update Beta. Beta is running."}),
           "a refused update says why");
}

void verifyFilesStartsWithOnePress(const fs::path& dir) {
    Rig rig{dir};
    rig.game = library::Game{};
    rig.game.id = "steam:268910";
    rig.game.title = "Cuphead";
    rig.game.source = library::Source::Steam;
    rig.game.sourceId = "268910";
    rig.game.installed = true;
    rig.open();
    const std::string row = ui::copyRowId(rig.game.id, ui::detailsVerifyId);
    rig.run(row, 0);
    expect((rig.calls ==
            std::vector<std::string>{"verify steam:268910", "say Checking Cuphead's files."}) &&
               rig.top() == "details",
           "Verify files starts at once and the page stays");
    rig.calls.clear();
    rig.verifyingId = "steam:268910";
    rig.run(row, 0);
    expect(rig.calls == std::vector<std::string>{"downloads steam:268910"},
           "pressed while it runs, it shows the check in Downloads rather than starting another");
}

void applicationsRowFollowsTheEntry(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    const std::string row = ui::copyRowId(rig.game.id, ui::detailsAppEntryId);
    const auto shown = [&]() -> const ui::SettingsRow* {
        rig.changed();
        return ui::settingsRowOf(*rig.controller.details(), rig.game.id, ui::detailsAppEntryId);
    };
    expect(shown() == nullptr, "no row where a game can have no entry");
    rig.appEntry = "";
    expect(shown() != nullptr && shown()->label == "Add to Applications", "none yet, one is added");
    rig.run(row, 0);
    expect(rig.calls == std::vector<std::string>{"app entry " + rig.game.id},
           "the row asks how it starts");
    rig.appEntry = "Starts on its own";
    expect(shown()->label == "In Applications", "one there says so");
}

void workshopRowOpensIt(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(ui::actionOf(*rig.controller.details(), ui::detailsWorkshopId) == nullptr,
           "no Workshop row for a game without one");
    rig.workshop = true;
    rig.changed();
    const ui::SettingsRow* row = ui::actionOf(*rig.controller.details(), ui::detailsWorkshopId);
    expect(row != nullptr && row->label == "Workshop", "a game with one has the row");
    rig.controller.openPage(row->id);
    expect(rig.calls == std::vector<std::string>{"workshop " + rig.game.id}, "which opens it");
}

void achievementsRowOpensThem(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(ui::actionOf(*rig.controller.details(), ui::detailsAchievementsId) == nullptr,
           "no Achievements row for a game without any");
    rig.achievements = "12 of 40 unlocked";
    rig.changed();
    const ui::SettingsRow* row = ui::actionOf(*rig.controller.details(), ui::detailsAchievementsId);
    expect(row != nullptr && row->value == "12 of 40 unlocked", "the row says how many are");
    rig.controller.openPage(row->id);
    expect(rig.calls == std::vector<std::string>{"achievements " + rig.game.id}, "and opens them");
}

void winePrefixIsChosenPerGame(const fs::path& dir) {
    Rig rig{dir};
    rig.game = fortnite();
    rig.game.windowsInstall = true;
    rig.open();
    const std::string row = ui::copyRowId(rig.game.id, ui::detailsWinePrefixId);
    rig.controller.openPage(ui::actionOf(*rig.controller.details(), ui::detailsSettingsId)->id);
    expect(rig.row(ui::detailsWinePrefixId).value == ui::sharedPrefix,
           "Game settings holds a Windows install's prefix, shared");
    rig.calls.clear();
    rig.run(row, 1);
    expect(
        rig.row(ui::detailsWinePrefixId).value == ui::ownPrefix &&
            settings::Store{dir / "settings.json"}.load().ownWinePrefixes.contains("epic:Fortnite"),
        "stepping gives the game its own prefix and keeps that");
    expect(rig.calls == std::vector<std::string>{"say Fortnite gets a Wine prefix of its own."},
           "the player is told");
    rig.run(row, 1);
    expect(rig.row(ui::detailsWinePrefixId).value == ui::sharedPrefix &&
               settings::Store{dir / "settings.json"}.load().ownWinePrefixes.ids().empty(),
           "again shares the prefix again");
}

void theWayAGameStartsIsKeptAndLetGo(const fs::path& dir) {
    Rig rig{dir};
    rig.game.routes = {{.label = "Play", .pick = {"--option", "0"}},
                       {.label = "Play With Mods", .pick = {"--option", "1"}}};
    rig.open();
    const std::string row = ui::copyRowId(rig.game.id, ui::detailsStartsById);
    expect(rig.row(ui::detailsStartsById).value == "Ask when starting", "it asks at first");
    rig.run(row, 2);
    expect(rig.row(ui::detailsStartsById).value == "Play With Mods", "a way picked is kept");
    rig.run(row, 1);
    expect(rig.row(ui::detailsStartsById).value == "Ask when starting", "and let go again");
}

void aGameInstalledTwicePicksItsCopy(const fs::path& dir) {
    Rig rig{dir};
    rig.game.id = "steam:521890";
    rig.game.source = library::Source::Steam;
    rig.game.steamAndFumarole = true;
    rig.open();
    expect(rig.row(ui::detailsRunsThroughId).value == "Steam", "Steam's copy is the first pick");
    rig.run(ui::copyRowId(rig.game.id, ui::detailsRunsThroughId), 1);
    expect(rig.preferences.values().throughFumarole.contains(rig.game.id) &&
               std::ranges::find(rig.calls, "steam copies") != rig.calls.end(),
           "fumarole's is kept for the game and Steam's games are listed again");
    rig.game.fromFumarole = true;
    rig.changed();
    expect(rig.row(ui::detailsRunsThroughId).value == "fumarole", "the page says so");
    rig.run(ui::copyRowId(rig.game.id, ui::detailsRunsThroughId), 1);
    expect(rig.preferences.values().throughFumarole.empty(), "and Steam's is picked back");
}

void refreshFollowsTheGame(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    rig.game.emulator = "Ryujinx";
    rig.changed();
    expect(ui::factOf(*rig.controller.details(), "Emulator")->value.starts_with("Ryujinx"),
           "a refresh shows the new emulator");
    expect(rig.controller.details()->title == "Kirby", "the trail reads the page's game");
    rig.game.id = "rom:/gone";
    rig.changed();
    rig.ui.frame(1.0);
    expect(!rig.controller.isOpen() && rig.controller.details() == nullptr,
           "a game that left the shelf closes the page");
}

/// Many changes in one turn build the page once, and another game's download not at all.
void onlyWhatThePageReadsBuildsIt(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    const std::uint64_t shown = rig.controller.revision();
    rig.game.emulator = "Ryujinx";
    rig.jobs.set({{"steam:1", "41%"}});
    rig.controller.service();
    rig.jobs.set({{"steam:1", "42%"}});
    rig.controller.service();
    expect(rig.controller.revision() == shown &&
               ui::factOf(*rig.controller.details(), "Emulator")->value.starts_with("Eden"),
           "another game's percent leaves the page as it was built");
    rig.installingId = rig.game.id;
    rig.jobs.set({{rig.game.id, "7%"}, {"steam:1", "42%"}});
    expect(rig.controller.revision() == shown, "a change is shown at the loop's turn");
    rig.library.set(rig.library.get() + 1);
    rig.controller.service();
    expect(rig.controller.revision() == shown + 1 &&
               ui::factOf(*rig.controller.details(), "Emulator")->value.starts_with("Ryujinx"),
           "its own shows it again, once for both changes");
    rig.controller.close();
    rig.ui.frame(2.0);
    rig.changed();
    expect(!rig.controller.isOpen(), "a closed page stays closed");
}

void coverSpinnerFollowsTheGame(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(!rig.controller.artDownloading(), "a cover not on its way shows no spinner");
    rig.artComing = true;
    rig.ui.frame(1.0);
    expect(rig.controller.artDownloading(), "a cover on its way shows the spinner");
    rig.controller.close();
    rig.ui.frame(2.0);
    expect(!rig.controller.artDownloading(), "a closed page waits for nothing");
}

void copySavesOpens(const fs::path& dir) {
    Rig rig{dir};
    rig.controller.open();
    expect(rig.calls == std::vector<std::string>{"read rom:/r/Kirby.nsp"},
           "opening the page reads the game's saves again");
    rig.calls.clear();
    expect(ui::settingsRowOf(*rig.controller.details(), rig.game.id, ui::detailsSavesId) == nullptr,
           "no Copy saves row while the read offers no copy");
    rig.savesOffer = "Eden, Ryujinx";
    rig.changed();
    const ui::SettingsRow& row = rig.row(ui::detailsSavesId);
    expect(row.label == "Copy saves" && row.value == "Eden, Ryujinx",
           "the row names the emulators keeping a save");
    rig.controller.openPage(row.id);
    expect(rig.calls == std::vector<std::string>{"saves rom:/r/Kirby.nsp"},
           "it opens Copy saves for the page's game");
}

void sharedSavesShow(const fs::path& dir) {
    Rig rig{dir};
    rig.open();
    expect(ui::factOf(*rig.controller.details(), "Saves") == nullptr &&
               ui::settingsRowOf(*rig.controller.details(), rig.game.id, ui::detailsSyncSavesId) ==
                   nullptr,
           "no Saves fact or row while no " OPENSU_DISPLAY_NAME " shares the game's saves");
    rig.sharedSaves = app::SharedSaves::View{"Conflict with Desk", "Pick which save to keep"};
    rig.changed();
    const ui::SettingsRow* fact = ui::factOf(*rig.controller.details(), "Saves");
    expect(fact != nullptr && fact->value == "Conflict with Desk",
           "the Saves fact says how they stand");
    expect(rig.row(ui::detailsSyncSavesId).label == "Pick which save to keep",
           "and the row what it does");
    rig.run(rig.row(ui::detailsSyncSavesId).id, 0);
    expect(rig.calls == std::vector<std::string>{"sync saves rom:/r/Kirby.nsp"},
           "the row acts on the page's game");
}

void trail() {
    app::TrailState state;
    expect(app::trailOf(state) == ui::Trail{{"Home", ui::CrumbKind::Section, library::Tab{}}},
           "Home is one level");
    state.tab = {library::Section::Library};
    state.folders = {library::Launcher{library::Source::Gog, 3, true, false}};
    state.search = "had";
    state.filter = "Installed on this device";
    state.game = "Hades";
    const ui::Trail full = app::trailOf(state);
    expect(full.size() == 5 && full[0].label == "Library" && full[1].label == "GOG" &&
               full[2].label == "Search \"had\"" && full[3].label == "Installed on this device" &&
               full[4].label == "Hades",
           "Library, the folder, the search, the filter and the game, in that order");
    expect(full[1].kind == ui::CrumbKind::Folder && full[4].kind == ui::CrumbKind::Game,
           "each level knows what it is");
    state.folders = {library::Console{"gc", "GameCube", 1}};
    expect(app::trailOf(state)[1].label == "GameCube", "a console is a folder of Library");
}

} // namespace

int main() try {
    const fs::path dir = fs::path{OPENSU_TEST_SCRATCH} / "details-flow";
    fs::remove_all(dir);
    fs::create_directories(dir);
    buttonsDoWhatTheyName(dir);
    aRowPerStoreCopy(dir / "store");
    aPlayPerBuild(dir / "builds");
    theGameStartsElsewhere(dir / "elsewhere");
    nothingInstalledLeadsWithInstall(dir / "nothing-installed");
    aStoreSectionFollowsItsInstall(dir / "store-section");
    installShowsItsInstall(dir / "installing");
    copyToThisDevice(dir);
    installOnAnotherDevice(dir);
    installHereAsksForSteam(dir);
    backClosesWithoutActing(dir);
    panelRowsActWithoutATile(dir / "panel");
    aGameInstalledTwicePicksItsCopy(dir);
    theWayAGameStartsIsKeptAndLetGo(dir);
    refreshFollowsTheGame(dir);
    onlyWhatThePageReadsBuildsIt(dir / "reads");
    coverSpinnerFollowsTheGame(dir);
    copySavesOpens(dir);
    sharedSavesShow(dir);
    uninstallAsksFirst(dir);
    updateStartsWithOnePress(dir);
    verifyFilesStartsWithOnePress(dir);
    applicationsRowFollowsTheEntry(dir / "applications");
    workshopRowOpensIt(dir / "wine");
    achievementsRowOpensThem(dir / "wine");
    winePrefixIsChosenPerGame(dir / "wine");
    trail();
    std::puts("details_page_flow: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
