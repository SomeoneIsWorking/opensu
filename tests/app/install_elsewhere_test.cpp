// Installing on a paired device from this one, driven as the shell drives it, against a device
// whose answers come from its own shelf and desk: the row on a game's page, one device asked about
// and several chosen from, the progress in Downloads and its Cancel, the licence agreement asked
// here, how each install ended, and the device's Install games page with its search and covers.
#include "install_elsewhere.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "install_games_controller.hpp"
#include "lan/install_desk.hpp"
#include "lan/install_shelf.hpp"
#include "lan/install_wire.hpp"
#include "library/titles.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using lan::wire::InstallStage;
using test::expect;

library::Game steamGame(const std::string& appId, const std::string& title) {
    library::Game game;
    game.id = "steam:" + appId;
    game.source = library::Source::Steam;
    game.sourceId = appId;
    game.title = title;
    return game;
}

/// A paired device: what it could install, and the asks its loop takes.
struct Device {
    lan::InstallShelf shelf;
    lan::InstallDesk desk;
};

struct Rig {
    explicit Rig(const fs::path& root)
        : remote{lan::RemoteInstalls::Setup{
              .ask =
                  [this](const std::stop_token& /*stop*/, const std::string& hostId,
                         std::string_view /*method*/, std::string_view route,
                         const std::string& body, std::string& error) {
                      return answer(hostId, route, body, error);
                  },
              .cover =
                  [this](const std::stop_token& /*stop*/, const std::string& /*hostId*/,
                         const std::string& token, const fs::path& folder) {
                      const std::lock_guard lock{mutex};
                      ++coversFetched;
                      return folder / token;
                  },
              .covers = root / "covers"}} {
        page.follow(elsewhere.observed());
    }

    std::optional<std::string> answer(const std::string& hostId, std::string_view route,
                                      const std::string& body, std::string& error) {
        Device& device = devices.at(hostId);
        if (route == lan::wire::installListRoute) {
            return lan::wire::write(device.shelf.listing());
        }
        if (route == lan::wire::installStatusRoute) {
            return lan::wire::write(device.desk.standing(
                self, lan::wire::readInstallsSeen(body).value_or(lan::wire::InstallsSeen{})));
        }
        if (route == lan::wire::installLicenceRoute) {
            const auto answered = lan::wire::readLicenceAnswer(body);
            return answered && device.desk.answer(self, *answered)
                       ? std::optional{std::string{"{}"}}
                       : std::nullopt;
        }
        const auto game = lan::wire::readGameRef(body);
        const bool taken =
            game && (route == lan::wire::installRoute ? device.desk.ask(self, game->game, error)
                                                      : device.desk.cancel(self, game->game));
        return taken ? std::optional{std::string{"{}"}} : std::nullopt;
    }

    void reach(const std::vector<std::pair<std::string, std::string>>& hosts) {
        std::vector<lan::RemoteInstalls::Host> there;
        there.reserve(hosts.size());
        for (const auto& [id, name] : hosts) {
            there.push_back({.id = id, .name = name, .revision = devices.at(id).shelf.revision()});
        }
        remote.reach(there);
        until(
            [this, count = hosts.size()] {
                const auto offers = remote.offers();
                return offers.size() == count && std::ranges::all_of(offers, [](const auto& offer) {
                           return offer.games != nullptr;
                       });
            },
            "every device lists its games");
    }

    /// Runs the loop until `done`, failing with `what` when it never is.
    template <typename Done> void until(Done done, const char* what) {
        const auto stop = std::chrono::steady_clock::now() + std::chrono::seconds{20};
        while (!done() && std::chrono::steady_clock::now() < stop) {
            std::this_thread::sleep_for(std::chrono::milliseconds{5});
            elsewhere.service();
            page.service();
        }
        expect(done(), what);
    }

    void report(const std::string& hostId, lan::wire::InstallStatus status) {
        devices.at(hostId).desk.report(std::move(status), lan::InstallDesk::Clock::now());
    }

    [[nodiscard]] std::vector<lan::InstallDesk::Order> orders(const std::string& hostId) {
        std::vector<lan::InstallDesk::Order> taken;
        until(
            [&] {
                if (taken.empty()) {
                    taken = devices.at(hostId).desk.take(lan::InstallDesk::Clock::now());
                }
                return !taken.empty();
            },
            "the device hears what is asked");
        return taken;
    }

    [[nodiscard]] bool rowReads(const library::Game& game, const std::string& label) {
        return std::ranges::any_of(elsewhere.rowsFor(game), [&label](const auto& row) {
            return row.label == label;
        });
    }

    /// The question in front, by title; empty without one.
    [[nodiscard]] std::string question() const {
        const auto open = ui.navigator.screens();
        return !open.empty() && open.back()->id() == "dialog" && !open.back()->closing()
                   ? open.back()->title()
                   : std::string{};
    }

    void press(Action action) {
        ui.frame(1.0);
        ui.navigator.act(action);
        ui.frame(1.0);
    }

    const lan::Peer self{"tablet", "Tablet"};
    std::map<std::string, Device> devices;
    std::mutex mutex;
    int coversFetched{0};
    lan::RemoteInstalls remote;
    test::InterfaceRig ui;
    const ui::Chrome chrome{.width = 1280.0f};
    gpu2d::ImageLoader loader;
    ui::IconAtlas icons{{}, loader};
    ui::ScreenImages images{loader, icons};
    audio::SdlSoundPlayer sounds;
    std::vector<library::Game> library;
    std::vector<std::pair<std::string, bool>> said;
    std::string opened;
    bool gameRunning{false};
    app::InstallElsewhere elsewhere{
        ui.navigator, sounds,
        app::InstallElsewhere::Hooks{.remote =
                                         [this] {
                                             return &remote;
                                         },
                                     .versions =
                                         [this](const library::Game& game) {
                                             return library::copiesOf(library, game);
                                         },
                                     .say =
                                         [this](const std::string& text, bool error) {
                                             said.emplace_back(text, error);
                                         },
                                     .openDownloads =
                                         [this](const std::string& key) {
                                             opened = key;
                                         },
                                     .gameRunning =
                                         [this] {
                                             return gameRunning;
                                         }}};
    app::InstallGamesController page{
        app::InstallGamesController::Place{ui.navigator, chrome, images}, sounds, elsewhere,
        [this] {
            return &remote;
        }};
};

void oneDeviceIsAskedAbout(const fs::path& root) {
    Rig rig{root};
    const library::Game fish = steamGame("1472560", "I Am Fish");
    const library::Game other = steamGame("2", "Other");
    rig.library = {fish, other};
    rig.devices["fedora"].shelf.share({fish});
    rig.reach({{"fedora", "Fedora"}});
    const auto rows = rig.elsewhere.rowsFor(fish);
    expect(rows.size() == 1 && rows[0].label == "Install on Fedora" && rows[0].deviceId == "fedora",
           "the device that could install the game is offered by name");
    expect(rig.elsewhere.rowsFor(other).empty(), "a game it does not own is not offered");

    int told = 0;
    const observe::Subscription watching =
        rig.elsewhere.observed().subscribe([&told](const app::InstallElsewhere::Standing&) {
            ++told;
        });
    rig.elsewhere.service();
    expect(told == 0, "nothing new tells nobody");
    rig.elsewhere.pick(fish, "fedora");
    expect(rig.question() == "I Am Fish", "it is asked about first");
    rig.press(Action::Accept);
    const auto orders = rig.orders("fedora");
    expect(orders.size() == 1 && orders[0].game == "steam:1472560", "then asked of the device");
    rig.report("fedora", {.game = "steam:1472560",
                          .title = "I Am Fish",
                          .stage = InstallStage::Downloading,
                          .percent = 42,
                          .done = 42,
                          .total = 100});
    rig.until(
        [&] {
            return rig.rowReads(fish, "Installing on Fedora · 42%");
        },
        "the game's page says how far it is");
    expect(told > 0, "and who watches the installs is told");
    const std::vector<app::CopyLook> downloads = rig.elsewhere.downloads();
    expect(downloads.size() == 1 && downloads[0].kind == app::DownloadKind::LanInstall &&
               downloads[0].from == "Fedora" && downloads[0].done == 42 &&
               downloads[0].total == 100 && downloads[0].state == app::DownloadState::Downloading,
           "Downloads has it with its bytes");
    rig.elsewhere.pick(fish, "fedora");
    expect(rig.opened == app::elsewhereKey(downloads[0].id), "the row leads to its download");

    rig.remote.reach({});
    rig.until(
        [&] {
            return rig.rowReads(fish, "Installing on Fedora");
        },
        "a device that left keeps its row, without a percent that may be old");
    rig.elsewhere.cancel(downloads[0].id);
    expect(!rig.said.empty() && rig.said.back().second, "it can't be told to stop now");
    rig.reach({{"fedora", "Fedora"}});
    rig.until(
        [&] {
            return rig.rowReads(fish, "Installing on Fedora · 42%");
        },
        "back in reach, its progress is picked up again");
    rig.elsewhere.cancel(downloads[0].id);
    expect(rig.orders("fedora")[0].kind == lan::InstallDesk::Order::Kind::Cancel,
           "Cancel reaches the device");
    rig.report("fedora", {.game = "steam:1472560",
                          .title = "I Am Fish",
                          .stage = InstallStage::Failed,
                          .note = "there is not enough space in /games"});
    rig.until(
        [&] {
            return rig.said.back().first ==
                   "Couldn't install I Am Fish on Fedora. There is not enough space in /games.";
        },
        "a refusal is told in the device's own words");
    expect(rig.rowReads(fish, "Install on Fedora"), "and the game can be asked for again");

    library::Game there = fish;
    there.id = "lan:fedora:steam:1472560";
    there.source = library::Source::Remote;
    there.hostId = "fedora";
    there.installed = true;
    there.remote.source = library::key(library::Source::Steam);
    rig.library.push_back(there);
    expect(rig.elsewhere.rowsFor(fish).empty(), "installed there, it is not offered");
}

void severalDevicesAreAChoice(const fs::path& root) {
    Rig rig{root};
    const library::Game fish = steamGame("1472560", "I Am Fish");
    rig.library = {fish};
    rig.devices["fedora"].shelf.share({fish});
    rig.devices["ally"].shelf.share({fish});
    rig.reach({{"fedora", "Fedora"}, {"ally", "Ally"}});
    const auto rows = rig.elsewhere.rowsFor(fish);
    expect(rows.size() == 1 && rows[0].label == "Install on another device" &&
               rows[0].deviceId.empty(),
           "several devices are one row");
    rig.elsewhere.pick(fish, {});
    expect(rig.question() == "Install I Am Fish", "which opens the choice");
    rig.press(Action::Accept);
    expect(rig.orders("ally").size() == 1, "the first by name is the one focused");
}

void theLicenceIsAskedHere(const fs::path& root) {
    Rig rig{root};
    const library::Game fish = steamGame("1472560", "I Am Fish");
    rig.library = {fish};
    rig.devices["fedora"].shelf.share({fish});
    rig.reach({{"fedora", "Fedora"}});
    const auto ask = [&] {
        rig.elsewhere.install({.id = "fedora", .name = "Fedora", .revision = {}}, fish.id,
                              fish.title);
        static_cast<void>(rig.orders("fedora"));
        rig.report("fedora",
                   {.game = fish.id, .title = fish.title, .stage = InstallStage::Licence});
    };
    rig.gameRunning = true;
    ask();
    rig.until(
        [&] {
            return rig.rowReads(fish, "Installing on Fedora · Licence agreement");
        },
        "the page says what it waits for");
    expect(rig.question().empty(), "no question goes over a game");
    rig.gameRunning = false;
    rig.until(
        [&] {
            return rig.question() == "I Am Fish on Fedora";
        },
        "the licence agreement is asked here");
    rig.press(Action::Back);
    expect(rig.orders("fedora")[0].kind == lan::InstallDesk::Order::Kind::Decline,
           "Back declines it");
    rig.report("fedora", {.game = fish.id, .title = fish.title, .stage = InstallStage::Cancelled});
    rig.until(
        [&] {
            return !rig.said.empty() &&
                   rig.said.back().first == "Stopped installing I Am Fish on Fedora.";
        },
        "and the install ends");
}

void theDevicesGamesAreAPage(const fs::path& root) {
    Rig rig{root};
    std::vector<library::Game> games;
    for (int i = 0; i < 200; ++i) {
        library::Game game =
            steamGame(std::to_string(1000 + i), "Game " + std::to_string(1000 + i));
        game.artwork = root / "art.png";
        games.push_back(game);
    }
    games.push_back(steamGame("1472560", "I Am Fish"));
    rig.devices["fedora"].shelf.share(games);
    rig.reach({{"fedora", "Fedora"}});
    expect(!rig.page.open("ally") && !rig.page.isOpen(), "a device not in reach has no page");
    expect(rig.page.open("fedora") && rig.page.isOpen(), "the device's page opens");
    rig.ui.frame(1.0);
    expect(rig.page.status() == "201 games it could install" && rig.page.cells().size() < 201 &&
               rig.page.cells()[0].title == "Game 1000",
           "it counts them all and lists the first by name");
    expect(rig.coversFetched == 0, "no cover is fetched before it is on screen");
    const std::size_t before = rig.page.cells().size();
    rig.page.seen(0);
    rig.until(
        [&] {
            return !rig.page.cells()[0].coverComing;
        },
        "one on screen is");
    rig.page.seen(before - 1);
    rig.page.service();
    expect(rig.page.cells().size() > before, "more are listed as the page is scrolled");

    rig.page.edit("fish");
    expect(rig.page.cells().size() == 1 && rig.page.cells()[0].gameId == "steam:1472560",
           "the text typed narrows them");
    rig.page.choose(0);
    expect(rig.question() == "I Am Fish", "a game picked is asked about");
    rig.press(Action::Accept);
    static_cast<void>(rig.orders("fedora"));
    rig.until(
        [&] {
            return rig.page.cells()[0].installing;
        },
        "and shown as installing");
    rig.report("fedora",
               {.game = "steam:1472560", .title = "I Am Fish", .stage = InstallStage::Finished});
    rig.until(
        [&] {
            return rig.page.cells().empty();
        },
        "until it is installed and leaves the list");
    expect(rig.page.status() == "Nothing matches", "which says so");
    rig.page.close();
    rig.ui.frame(1.0);
    expect(!rig.page.isOpen(), "and closes");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "install-elsewhere";
    std::error_code ec;
    fs::remove_all(root, ec);
    oneDeviceIsAskedAbout(root / "one");
    severalDevicesAreAChoice(root / "several");
    theLicenceIsAskedHere(root / "licence");
    theDevicesGamesAreAPage(root / "page");
    fs::remove_all(root, ec);
    std::puts("install_elsewhere: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
