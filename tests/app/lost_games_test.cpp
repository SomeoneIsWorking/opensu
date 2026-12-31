// A game suspended or closed because its remote player's device went quiet is told of on the
// desktop at once, and in a card once someone uses this device.
#include "app/lost_games.hpp"

#include <string>
#include <utility>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using opensu::app::LostGames;
using opensu::test::expect;

int run() {
    std::vector<opensu::ui::Notice> shown;
    std::vector<std::string> desktop;
    LostGames games{
        LostGames::Hooks{.show =
                             [&shown](opensu::ui::Notice notice) {
                                 shown.push_back(std::move(notice));
                             },
                         .tellDesktop =
                             [&desktop](const std::string& title, const std::string& text) {
                                 desktop.push_back(title + "|" + text);
                             }}};

    games.leaving("a", "Ally");
    expect(games.take("a") == "Ally" && !games.take("a") && !games.take("b"),
           "a game's device is given once");

    games.ended("Astro", "Ally", LostGames::End::Suspended, 7);
    expect(desktop == std::vector<std::string>{"Astro|Suspended: the connection to Ally was lost"},
           "the desktop is told at once");
    games.service(7);
    expect(shown.empty(), "no card is spent on a screen nobody is at");
    games.service(8);
    expect(shown.size() == 1 && shown[0].title == "Astro", "it shows once someone is there");
    games.service(9);
    expect(shown.size() == 1, "and only once");
    return 0;
}

} // namespace

int main() try { return run(); } catch (...) {
    return opensu::test::escaped();
}
