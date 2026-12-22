// Following a game's setup window: seen as it takes the focus or as its title comes, gone as the
// game's own window or another program's does, and read no more than about once a second.
#include "setup_window_follow.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <map>
#include <optional>
#include <string>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace std::chrono_literals;
using namespace opensu;
using app::SetupWindowFollow;
using test::expect;

void theSetupWindowIsFollowed() {
    std::string error;
    const std::optional<library::SetupWindows> known = library::SetupWindows::parse(
        R"({"games": [{"title": "One", "windows": [{"title": "One Setup"}]}]})", error);
    expect(known.has_value(), "the list is read");
    std::map<std::uint64_t, std::string> titles{{2, "One"}};
    int reads = 0;
    SetupWindowFollow follow{known.value_or(library::SetupWindows{}),
                             SetupWindowFollow::Hooks{.title =
                                                          [&](std::uint64_t window) {
                                                              ++reads;
                                                              return titles[window];
                                                          },
                                                      .program =
                                                          [](launch::ProcessId) {
                                                              return std::string{"one.exe"};
                                                          }}};
    library::Game game;
    game.id = "gog:1";
    game.title = "One";
    const std::optional<display::FocusedWindow> setup{
        display::FocusedWindow{.window = 1, .appId = {}, .pid = {}}};
    const std::optional<display::FocusedWindow> own{
        display::FocusedWindow{.window = 2, .appId = {}, .pid = {}}};
    SetupWindowFollow::Clock::time_point now{};
    expect(follow.follow(&game, setup, now).empty() && reads == 1, "a window with no title yet");
    titles[1] = "One Setup";
    now += 100ms;
    expect(follow.follow(&game, setup, now).empty() && reads == 1, "is not read again at once");
    now += 1s;
    expect(follow.follow(&game, setup, now) == "gog:1", "but is known once it is named");
    now += 10ms;
    expect(follow.follow(&game, own, now).empty(), "the game's own window ends it");
    expect(follow.follow(&game, setup, now) == "gog:1", "the setup window back in front");
    expect(follow.follow(&game, std::nullopt, now).empty(), "another program's window ends it");
    expect(follow.follow(nullptr, setup, now).empty(), "as does no game");
}

} // namespace

int main() try {
    theSetupWindowIsFollowed();
    std::printf("setup_window_follow: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
