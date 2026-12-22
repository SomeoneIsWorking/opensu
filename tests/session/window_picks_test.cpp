// The window the player picked of a game: it holds until it closes, and gives way to a window the
// game opens on its own.
#include "session/window_picks.hpp"

#include <cstdio>
#include <optional>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::launch::ProcessId;
using opensu::session::FocusableWindow;
using opensu::session::ownedBy;
using opensu::session::WindowPicks;
using opensu::test::expect;

constexpr ProcessId editor = 200;
constexpr ProcessId editorHelper = 201;
constexpr ProcessId other = 300;
constexpr FocusableWindow mainWindow{0x600001, 0x600001, editor};
constexpr FocusableWindow tools{0x600002, 0x600002, editorHelper};
constexpr FocusableWindow dialog{0x600003, 0x600003, editor};
/// A Wayland window: the fork's id with the top bit set.
constexpr FocusableWindow waylandWindow{0x80000001, 0x80000001, editor};
constexpr FocusableWindow otherWindow{0x700001, 0x700001, other};

struct Rig {
    std::optional<std::uint64_t> held(const std::vector<FocusableWindow>& shown,
                                      const char* game = "editor") {
        return picks.held(game, shown, [this] {
            ++asked;
            return std::vector<ProcessId>{editor, editorHelper};
        });
    }

    WindowPicks picks;
    int asked{0};
};

void aPickHoldsUntilItsWindowCloses() {
    Rig rig;
    expect(!rig.held({mainWindow, tools}), "without a pick Gamescope chooses");
    rig.picks.pick("editor", tools.window, {mainWindow, tools});
    expect(rig.held({mainWindow, tools}) == tools.window, "the picked window is in front");
    expect(rig.held({tools, mainWindow}) == tools.window, "whatever order Gamescope has them in");
    expect(rig.held({tools}) == tools.window, "and when another of them closes");
    expect(rig.asked == 0, "the game's processes are not read while no window is new");
    expect(!rig.held({mainWindow}) && rig.picks.empty(), "it closed: Gamescope chooses again");
    expect(!rig.held({mainWindow, tools}), "and the pick does not come back with the window");
}

void aWindowTheGameOpensComesToTheFront() {
    Rig rig;
    rig.picks.pick("editor", tools.window, {mainWindow, tools});
    expect(!rig.held({dialog, mainWindow, tools}), "a dialog opened: Gamescope puts it in front");
    expect(!rig.held({dialog, mainWindow, tools}) && rig.asked == 1,
           "for as long as it shows, its owner read once");
    expect(rig.held({mainWindow, tools}) == tools.window, "it closed: the pick holds again");
    expect(!rig.held({dialog, mainWindow, tools}), "it opened again under the same id");
    rig.picks.pick("editor", mainWindow.window, {dialog, mainWindow, tools});
    expect(rig.held({dialog, mainWindow, tools}) == mainWindow.window,
           "a window picked while the dialog shows goes before it");
}

void anotherProgramsWindowLeavesThePick() {
    Rig rig;
    rig.picks.pick("editor", tools.window, {mainWindow, tools});
    expect(rig.held({otherWindow, mainWindow, tools}) == tools.window,
           "a window of another program is not the game's");
    expect(rig.held({otherWindow, mainWindow, tools}) == tools.window && rig.asked == 1,
           "and its owner is read once");
}

void eachGameKeepsItsPick() {
    Rig rig;
    const std::vector<FocusableWindow> shown{mainWindow, tools, otherWindow};
    rig.picks.pick("editor", tools.window, shown);
    expect(!rig.held(shown, "other"), "the pick is not the other game's");
    rig.picks.pick("other", otherWindow.window, shown);
    expect(rig.held(shown) == tools.window, "and holds when its game is in front again");
    expect(!rig.held({otherWindow}, "") && !rig.picks.empty(),
           "with no game in front a closed window's pick goes, another's stays");
    expect(!rig.held({}, "") && rig.picks.empty(), "until its own window closes");
}

void aWaylandWindowIsPickedByItsId() {
    Rig rig;
    rig.picks.pick("editor", waylandWindow.window, {mainWindow, waylandWindow});
    expect(rig.held({mainWindow, waylandWindow}) == waylandWindow.window,
           "an xdg window holds as an X one does");
}

void ownedWindowsKeepTheirOrder() {
    expect(ownedBy({tools, otherWindow, mainWindow}, {editor, editorHelper}) ==
               std::vector<FocusableWindow>{tools, mainWindow},
           "the game's windows, in Gamescope's order");
    expect(ownedBy({otherWindow}, {editor}).empty(), "none of its own");
}

} // namespace

int main() try {
    aPickHoldsUntilItsWindowCloses();
    aWindowTheGameOpensComesToTheFront();
    anotherProgramsWindowLeavesThePick();
    eachGameKeepsItsPick();
    aWaylandWindowIsPickedByItsId();
    ownedWindowsKeepTheirOrder();
    std::printf("window_picks: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
