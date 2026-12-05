// Whose window Gamescope has focused, from the root's focus properties as Gamescope writes them.
#include "session/window_focus.hpp"

#include <cstdio>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using paintedwall::display::FocusedWindow;
using paintedwall::display::FocusHolder;
using paintedwall::display::FocusParties;
using paintedwall::display::holderOf;
using paintedwall::display::steamAppId;
using paintedwall::session::describeFocus;
using paintedwall::session::FocusableWindow;
using paintedwall::session::parseFocusable;
using paintedwall::test::expect;

constexpr pid_t self = 100;
constexpr pid_t game = 200;
constexpr pid_t steam = 300;
constexpr std::uint64_t ownWindow = 0x400002;

void focusableWindowsAreTriples() {
    const std::vector<std::uint32_t> values{0x400002, 0x400002, self,    0x600004,
                                            769,      steam,    0x700001};
    expect(parseFocusable(values) ==
               std::vector<FocusableWindow>{{0x400002, 0x400002, self}, {0x600004, 769, steam}},
           "each (window, app id, pid) is read and a partial triple dropped");
    const std::vector<FocusableWindow> listed = parseFocusable(values);
    expect(describeFocus(0x600004, listed) ==
               FocusedWindow{.window = 0x600004, .appId = steamAppId, .pid = steam},
           "the focused window takes its app id and pid from the list");
    expect(describeFocus(0x900000, listed) == FocusedWindow{.window = 0x900000},
           "a window the list leaves out has neither");
    expect(describeFocus(0, listed) == FocusedWindow{}, "nothing focused");
}

void xdgWindowsAreNoXWindows() {
    expect(paintedwall::session::isXdgWindow(0x80000001) &&
               paintedwall::session::isXdgWindow(0xffffffff80000001),
           "the fork's xdg ids carry the top bit");
    expect(!paintedwall::session::isXdgWindow(0x600004), "an Xwayland window's id does not");
}

void theHolderFollowsTheFocusedWindow() {
    const FocusParties shell{.self = self, .ownWindow = ownWindow, .game = {}};
    const FocusParties playing{.self = self, .ownWindow = ownWindow, .game = {game, game + 1}};
    expect(holderOf({}, shell) == FocusHolder::PaintedWall,
           "nothing focused leaves Painted Wall in front");
    expect(holderOf({.window = ownWindow}, shell) == FocusHolder::PaintedWall,
           "Painted Wall's own window");
    expect(holderOf({.window = 0x500001, .appId = 0x500001, .pid = self}, shell) ==
               FocusHolder::PaintedWall,
           "another window of Painted Wall's");
    expect(holderOf({.window = 0x600004, .appId = steamAppId, .pid = steam}, shell) ==
               FocusHolder::BigPicture,
           "a window carrying STEAM_BIGPICTURE is Big Picture");
    expect(holderOf({.window = 0x600004, .appId = steamAppId, .pid = steam}, playing) ==
               FocusHolder::BigPicture,
           "over a game too");
    expect(holderOf({.window = 0x600009, .appId = 0x600009, .pid = steam}, shell) ==
               FocusHolder::Other,
           "a Steam dialog is another window");
    expect(holderOf({.window = 0x700001, .appId = 0x700001, .pid = game + 1}, playing) ==
               FocusHolder::Game,
           "any process of the running game holds it for the game");
    expect(holderOf({.window = 0x700001, .appId = 0x700001, .pid = game + 1}, shell) ==
               FocusHolder::Other,
           "once the game is over, its pid is no one's");
    expect(holderOf({.window = 0x700002}, playing) == FocusHolder::Game,
           "an unlisted window over a game is the game's");
    expect(holderOf({.window = 0x700002}, shell) == FocusHolder::PaintedWall,
           "and over the shell, the shell's");
}

} // namespace

int main() try {
    focusableWindowsAreTriples();
    xdgWindowsAreNoXWindows();
    theHolderFollowsTheFocusedWindow();
    std::printf("window_focus: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
