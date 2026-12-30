// A fan port's options, quick saves and online game in openSU, with the SDK's example port as the
// game.
#include "online_screen.hpp"
#include "port_invites.hpp"
#include "port_online.hpp"
#include "port_session.hpp"

#include <algorithm>
#include <filesystem>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "gpu2d/ui/screen.hpp"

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
         .join =
             [this](const library::Game& game, const std::string& code) {
                 online.join(game, code);
             }}};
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
    without.invites.received(desk, invitation);
    without.invites.service();
    expect(!without.invites.next() && !without.rig.said.empty(),
           "a friend without the port hears of it and is asked nothing");
}

} // namespace

int main() try {
    const test::ScratchDir options{OPENSU_TEST_SCRATCH, "port_options"};
    aChangeMadeWhileClosedReachesThePort(options.path());
    const test::ScratchDir saves{OPENSU_TEST_SCRATCH, "port_saves"};
    savesAreToldToThePlayer(saves.path());
    const test::ScratchDir hosted{OPENSU_TEST_SCRATCH, "port_hosted"};
    hostingGivesTheCode(hosted.path());
    const test::ScratchDir joined{OPENSU_TEST_SCRATCH, "port_joined"};
    aFriendJoinsByCode(joined.path());
    const test::ScratchDir invited{OPENSU_TEST_SCRATCH, "port_invited"};
    anInvitedFriendJoinsWithOnePress(invited.path());
    return 0;
} catch (...) {
    return test::escaped();
}
