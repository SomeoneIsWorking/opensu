// A fan port's options, quick saves and online game in openSU, with the SDK's example port as the
// game.
#include "given_port.hpp"
#include "online_screen.hpp"
#include "port_invites.hpp"
#include "port_online.hpp"
#include "port_session.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

#include "library/game_folder.hpp"
#include "support/fake_interface_text.hpp"
#include "support/running_port.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/entry_screen.hpp"
#include "ui/game_details.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;
using test::waitUntil;

struct Rig {
    explicit Rig(const fs::path& dir)
        : data{dir / "game"}, ports{dir, dir / "ports", [this](const std::string& text, bool) {
                                        said.push_back(text);
                                    }} {
        game.id = "own:7";
        game.title = "Crossing";
        game.portName = "Revamped";
        game.installed = true;
        game.onlinePlayers = 2;
        game.declares = {.label = "Revamped", .online = "2"};
    }

    /// Starts the game, into `online` when given, and waits until it told of itself.
    void start(std::optional<port::Go> online = {}) {
        const std::string named = ports.begin(game, std::move(online)).value();
        running.emplace(data, named.substr(named.find('=') + 1));
        waitUntil("the port is there", [this] {
            ports.service();
            return ports.saves(game).has_value();
        });
    }
    void close() {
        running.reset();
        ports.ended(game);
    }
    [[nodiscard]] ui::SettingsRow row(const std::string& option) const {
        const ui::SettingsCategory page =
            test::need(ports.rowsOf(game), "the game shows its options");
        const auto found = std::ranges::find(
            page.rows, ui::copyRowId(game.id, "port.option:" + option), &ui::SettingsRow::id);
        expect(found != page.rows.end(), (option + " is among them").c_str());
        return *found;
    }

    fs::path data;
    std::vector<std::string> said;
    app::PortSession ports;
    library::Game game;
    std::optional<test::RunningPort> running;
};

void aChangeMadeWhileClosedReachesThePort(const fs::path& dir) {
    Rig rig{dir};
    expect(!rig.ports.rowsOf(rig.game), "a game that never told of any has no options");
    rig.start();
    rig.ports.step(rig.game, "port.option:colour", 1);
    waitUntil("the running port takes a choice", [&rig] {
        return rig.row("colour").value == "Sand";
    });
    rig.ports.service();
    rig.close();
    expect(rig.row("colour").value == "Sand", "closed, it shows what the port last gave");
    rig.ports.setLevel(rig.game, "port.option:speed", 150);
    rig.ports.step(rig.game, "port.option:colour", 1);
    expect(rig.row("speed").level == 150 && rig.row("colour").value == "Leaf",
           "and what is changed meanwhile");

    Rig later{dir};
    expect(later.row("speed").level == 150, "which another run of " OPENSU_DISPLAY_NAME " knows");
    later.start();
    expect(later.row("speed").level == 150 && later.row("colour").value == "Leaf",
           "the port starts with it");
    later.close();
    later.start();
    expect(later.row("speed").level == 150, "and keeps it itself");
}

void aPortThatSuspendedItselfGoesOn(const fs::path& dir) {
    Rig rig{dir};
    rig.start();
    expect(!rig.ports.suspendedAt(rig.game), "a running game is not suspended");
    rig.ports.act(rig.game, app::PortSession::Act::Suspend);
    std::vector<app::PortSession::Suspension> done;
    waitUntil("it tells that it wrote down where it is", [&] {
        rig.ports.service();
        done = rig.ports.takeSuspensions();
        return !done.empty();
    });
    expect(done.front().refused.empty(), "and did");
    rig.close();

    Rig later{dir};
    expect(later.ports.suspendedAt(later.game).has_value(),
           "another run of " OPENSU_DISPLAY_NAME " still knows");
    expect(Rig{dir}.ports.suspended().contains(later.game.id),
           "and its tile says so before anyone asked about the game");
    later.start();
    expect(later.ports.suspended().empty(), "while it runs it is not listed as suspended");
    waitUntil("it tells that it went on", [&] {
        later.ports.service();
        return !later.ports.suspendedAt(later.game);
    });
    expect(later.said.empty() && !fs::exists(later.data / "suspended.json"),
           "its next start goes on from there, once");
    later.close();
}

void aPortThatCannotGoOnSaysWhy(const fs::path& dir) {
    Rig rig{dir};
    rig.start();
    rig.ports.act(rig.game, app::PortSession::Act::Suspend);
    waitUntil("it is suspended", [&] {
        rig.ports.service();
        return rig.ports.suspendedAt(rig.game).has_value();
    });
    rig.close();
    fs::remove(rig.data / "suspended.json");
    rig.start();
    rig.ports.service();
    expect(rig.said == std::vector<std::string>{"There is nothing to resume."} &&
               rig.ports.suspendedAt(rig.game).has_value(),
           "it starts as always, says why, and the player decides on Start fresh");
    rig.ports.startFresh(rig.game);
    expect(!rig.ports.suspendedAt(rig.game), "which forgets it");
}

void aResumeThatFailsLateLeavesItSuspended(const fs::path& dir) {
    Rig rig{dir};
    rig.start();
    rig.ports.act(rig.game, app::PortSession::Act::Suspend);
    waitUntil("it is suspended", [&] {
        rig.ports.service();
        return rig.ports.suspendedAt(rig.game).has_value();
    });
    rig.close();
    const auto when = rig.ports.suspendedAt(rig.game);
    std::ofstream{rig.data / "suspended.json"} << R"({"place": "nowhere"})";
    rig.start();
    waitUntil("the player reads why", [&] {
        rig.ports.service();
        return rig.said == std::vector<std::string>{"The suspended game cannot be read."};
    });
    rig.ports.service();
    expect(rig.ports.suspendedAt(rig.game) == when, "and the game is still suspended, as before");
}

void modsAreTurnedAndOrdered(const fs::path& dir) {
    fs::create_directories(dir);
    Rig rig{dir};
    const auto put = [&rig](const std::string& id, const std::string& about) {
        fs::create_directories(rig.data / "mods" / id);
        std::ofstream{rig.data / "mods" / id / "mod.json"} << about;
    };
    const auto told = [](const Rig& of) {
        std::string line;
        const auto mods = test::need(of.ports.mods(of.game), "the game told of its mods");
        for (const port::ModState& mod : mods) {
            line += mod.id + (mod.on ? "+" : "-") + (mod.problem.empty() ? " " : "! ");
        }
        return line;
    };
    put("Big", R"({"square": 200})");
    put("Odd", "{}");
    expect(!rig.ports.mods(rig.game), "a game that never told of its mods has none to turn");
    rig.start();
    expect(told(rig) == "Big+ Odd+! ", "a running game tells which are on and which do not load");
    rig.ports.setMods(rig.game, {.on = {{"Big", false}}});
    waitUntil("a mod is turned off", [&] {
        return told(rig) == "Big- Odd+! ";
    });
    put("Small", R"({"square": 20})");
    rig.ports.modsPlaced(rig.game);
    waitUntil("a mod put there meanwhile is seen", [&] {
        return told(rig) == "Big- Odd+! Small+ ";
    });
    rig.ports.service();
    rig.close();

    rig.ports.setMods(rig.game, {.on = {{"Big", true}}, .order = {"Small", "Big", "Odd"}});
    expect(told(rig) == "Small+ Big+ Odd+! ", "closed, it shows what was changed");
    Rig later{dir};
    later.start();
    expect(told(later) == "Small+ Big+ Odd+! ", "and the game starts with that");
}

void savesAreToldToThePlayer(const fs::path& dir) {
    Rig rig{dir};
    using Act = app::PortSession::Act;
    expect(!rig.ports.act(rig.game, Act::Save), "a game that does not run saves nothing");
    rig.start();
    const auto toldAfter = [&rig](Act act) {
        rig.said.clear();
        expect(rig.ports.act(rig.game, act), "the port is asked");
        waitUntil("it answers", [&rig] {
            rig.ports.service();
            return !rig.said.empty();
        });
        return rig.said.front();
    };
    expect(toldAfter(Act::Load) == "There is no quick save yet.", "why not, in its own words");
    expect(toldAfter(Act::Save) == "State saved" &&
               test::need(rig.ports.saves(rig.game), "it still runs").load,
           "a save, which can be loaded then");
}

/// Play online with the port, driven as the player does.
struct OnlineRig {
    explicit OnlineRig(const fs::path& dir) : rig{(fs::create_directories(dir), dir)} {
    }

    /// Presses the button `id` of the screen on top.
    void press(const std::string& id) {
        ui.frame(1.0);
        ui.navigator.focus(id);
        ui.frame(1.0);
        expect(ui.navigator.focused() == id, (id + " can be pressed").c_str());
        ui.navigator.act(gpu2d::ui::Action::Accept);
        ui.frame(1.0);
    }
    void until(const std::string& standing) {
        waitUntil("it stands at \"" + standing + "\"", [&] {
            rig.ports.service();
            return online.standing(rig.game) == standing;
        });
    }

    Rig rig;
    test::InterfaceRig ui;
    ui::OnScreenKeyboard keyboard;
    ui::TouchKeyboard touchKeyboard;
    input::LastDevice device;
    audio::SdlSoundPlayer sounds;
    app::KeyboardPad pad{keyboard, touchKeyboard, ui.navigator, device, sounds};
    std::string copied;
    app::PortOnline online{
        ui.navigator,
        ui.text,
        sounds,
        rig.ports,
        pad,
        {.say =
             [this](const std::string& text, bool) {
                 rig.said.push_back(text);
             },
         .copy =
             [this](const std::string& text) {
                 copied = text;
             },
         .start =
             [this](const library::Game&, const port::Go& go) {
                 rig.start(go);
             },
         .peers =
             [] {
                 return std::vector<lan::Peer>{{.id = "sofa", .name = "Sofa"}};
             },
         .invite =
             [this](const lan::Peer& peer, const library::Game& game, const std::string& code) {
                 invites.send(peer, game, code);
             }}};
    /// Sent from here, and the games here.
    std::optional<lan::wire::PortInvitation> sent;
    std::vector<library::Game> games{rig.game};
    app::PortInvites invites{
        {.say =
             [this](const std::string& text, bool) {
                 rig.said.push_back(text);
             },
         .send =
             [this](const std::string&, const lan::wire::PortInvitation& invitation,
                    const std::function<void(std::string)>&) {
                 sent = invitation;
                 return true;
             },
         .games = [this]() -> const std::vector<library::Game>& {
             return games;
         },
         .give =
             [this](const library::Game& game, lan::wire::PortInvitation& invitation) {
                 app::giveShared(shelf, game, rig.ports.share(game), invitation);
             },
         .take =
             [this](const lan::Peer&, const lan::wire::Given& given, const std::string&,
                    const std::string&, bool, std::function<void(const fs::path&)> here) {
                 taking = given;
                 arrive = std::move(here);
             },
         .refusal =
             [this](const lan::wire::PortProgram&) {
                 return noPlace;
             },
         .install =
             [this](const fs::path& arrived, const lan::wire::PortProgram& program) {
                 return app::settlePort(arrived, places / "Crossing", program);
             },
         .join =
             [this](const library::Game& game, const std::string& code, const fs::path& given) {
                 online.join(game, code, given);
             }}};
    lan::RomShelf shelf;
    /// The host's files asked for last, and who waits for them.
    lan::wire::Given taking;
    std::function<void(const fs::path&)> arrive;
    /// The games folder, and why nothing can go there.
    fs::path places;
    std::string noPlace;
};

void hostingGivesTheCode(const fs::path& dir) {
    OnlineRig play{dir};
    play.online.offer(play.rig.game);
    play.press("dialog/2");
    play.until("Waiting");
    expect(!play.rig.said.empty(), "the player hears where the code is");
    play.online.open(play.rig.game);
    play.press(app::OnlineScreen::copyId);
    expect(play.online.shown().code == "CROSSING-1" && play.copied == "CROSSING-1",
           "the port's own code goes to the friend unchanged");
    play.press("port-online/leave");
    play.until("");
    play.rig.close();
    play.online.service();
    play.ui.frame(1.0);
    expect(!play.online.isOpen(), "the card goes with its game");
}

void aFriendJoinsByCode(const fs::path& dir) {
    OnlineRig play{dir};
    const auto enter = [&play](std::string_view code) {
        play.ui.frame(1.0);
        play.ui.navigator.focus(ui::EntryScreen::fieldId);
        play.ui.frame(1.0);
        play.ui.navigator.edit(true);
        play.ui.navigator.text(code);
        play.ui.navigator.act(gpu2d::ui::Action::Submit);
        play.ui.frame(1.0);
    };
    play.online.offer(play.rig.game);
    play.press("dialog/1");
    enter("WRONG");
    waitUntil("the port says why it cannot join", [&play] {
        play.rig.ports.service();
        return std::ranges::find(play.rig.said, "That is no code of this game.") !=
               play.rig.said.end();
    });
    play.online.offer(play.rig.game);
    play.press("port-online/join");
    enter(" CROSSING-1 ");
    play.until("2 players");
    play.ui.frame(1.0);
    expect(play.ui.navigator.focused() == app::OnlineScreen::closeId,
           "a stray press does not leave the game just joined");
}

void anInvitedFriendJoinsWithOnePress(const fs::path& dir) {
    OnlineRig host{dir / "host"};
    host.online.offer(host.rig.game);
    host.press("dialog/2");
    host.until("Waiting");
    host.online.open(host.rig.game);
    host.press("port-online/invite/sofa");
    const lan::wire::PortInvitation invitation = test::need(host.sent, "the invitation goes out");

    OnlineRig sofa{dir / "sofa"};
    const lan::Peer desk{.id = "desk", .name = "Desk"};
    sofa.invites.received(desk, invitation);
    sofa.invites.service();
    expect(test::need(sofa.invites.next(), "the friend is asked").title == "Crossing",
           "to which game");
    sofa.invites.answer("desk", true);
    sofa.until("2 players");

    OnlineRig without{dir / "without"};
    without.games.clear();
    without.noPlace = "add a games folder first";
    without.invites.received(desk, invitation);
    without.invites.service();
    expect(!without.invites.next() && !without.rig.said.empty(),
           "a friend without the port hears of it and is asked nothing");
}

void aHostsLevelReachesTheInvitedFriend(const fs::path& dir) {
    OnlineRig host{dir / "host"};
    fs::create_directories(host.rig.data / "levels");
    std::ofstream{host.rig.data / "levels" / "level.json"} << R"({"square": 200})";
    host.online.offer(host.rig.game);
    host.press("dialog/2");
    host.until("Waiting");
    host.online.open(host.rig.game);
    host.press("port-online/invite/sofa");
    const lan::wire::PortInvitation sent = test::need(host.sent, "the invitation goes out");
    const lan::wire::PortInvitation invitation =
        test::need(lan::wire::readPortInvitation(lan::wire::write(sent)), "and is read there");
    expect(invitation.given.files == 1 && invitation.given.bytes == 15,
           "the port's own level goes with it");

    OnlineRig sofa{dir / "sofa"};
    sofa.invites.received({.id = "desk", .name = "Desk"}, invitation);
    sofa.invites.service();
    expect(test::need(sofa.invites.next(), "the friend is asked").given.files == 1,
           "and hears that files come first");
    sofa.invites.answer("desk", true);
    expect(!sofa.rig.running && sofa.arrive, "the game waits for them");
    sofa.arrive(host.rig.data / "levels");
    sofa.until("2 players");
    expect(fs::exists(sofa.rig.data / "levels" / "level.json"), "and starts with the level");

    OnlineRig without{dir / "without"};
    without.places = dir / "Games";
    fs::create_directories(without.places / "Crossing");
    std::ofstream{without.places / "Crossing" / "own.txt"} << "the player's";
    const fs::path arrived = dir / "arrived";
    fs::create_directories(arrived);
    fs::copy_file(OPENSU_EXAMPLE_PORT, arrived / invitation.program.file);
    std::vector<library::Game> later;
    later.swap(without.games);
    without.invites.received({.id = "desk", .name = "Desk"}, invitation);
    without.invites.service();
    const app::PortInvites::Waiting asked =
        test::need(without.invites.next(), "a friend without the port is asked too");
    expect(asked.port.bytes == fs::file_size(OPENSU_EXAMPLE_PORT), "and told how much comes");
    without.invites.answer("desk", true);
    expect(without.taking == invitation.program.given, "the port itself comes first");
    without.arrive(arrived);
    const std::vector<library::own::Entry> found =
        library::folder::scan(without.places, library::folder::Host::Linux);
    const auto port = std::ranges::find(found, "2", &library::own::Entry::portOnline);
    expect(port != found.end() && port->portLabel == "Revamped" && port->title == "Crossing" &&
               fs::is_regular_file(port->file),
           "it is a game in the games folder, with online play and its label");
    expect(fs::exists(without.places / "Crossing" / "own.txt") &&
               port->file.parent_path() != without.places / "Crossing",
           "and leaves a folder of the same name alone");
    without.games.swap(later);
    without.invites.service();
    expect(without.taking == invitation.given, "then the level comes");
    without.arrive(host.rig.data / "levels");
    without.until("2 players");
}

} // namespace

int main() try {
    const test::ScratchDir options{OPENSU_TEST_SCRATCH, "port_options"};
    aChangeMadeWhileClosedReachesThePort(options.path());
    const test::ScratchDir suspended{OPENSU_TEST_SCRATCH, "port_suspended"};
    aPortThatSuspendedItselfGoesOn(suspended.path());
    const test::ScratchDir lost{OPENSU_TEST_SCRATCH, "port_lost"};
    aPortThatCannotGoOnSaysWhy(lost.path());
    aResumeThatFailsLateLeavesItSuspended(lost.path());
    const test::ScratchDir mods{OPENSU_TEST_SCRATCH, "port_mods"};
    modsAreTurnedAndOrdered(mods.path());
    const test::ScratchDir saves{OPENSU_TEST_SCRATCH, "port_saves"};
    savesAreToldToThePlayer(saves.path());
    const test::ScratchDir hosted{OPENSU_TEST_SCRATCH, "port_hosted"};
    hostingGivesTheCode(hosted.path());
    const test::ScratchDir joined{OPENSU_TEST_SCRATCH, "port_joined"};
    aFriendJoinsByCode(joined.path());
    const test::ScratchDir invited{OPENSU_TEST_SCRATCH, "port_invited"};
    anInvitedFriendJoinsWithOnePress(invited.path());
    const test::ScratchDir shared{OPENSU_TEST_SCRATCH, "share"};
    aHostsLevelReachesTheInvitedFriend(shared.path());
    return 0;
} catch (...) {
    return test::escaped();
}
