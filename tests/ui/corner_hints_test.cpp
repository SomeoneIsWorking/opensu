// A corner prompt shows only while its button does something.
#include "corner_hints.hpp"

#include <cstdio>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::gamepad::Button;
using opensu::test::expect;
using opensu::ui::HintContext;
using opensu::ui::Prompt;

void startCorner() {
    expect(opensu::ui::startPrompts(HintContext{}).empty(), "nothing to go back to or detail");
    expect((opensu::ui::startPrompts(HintContext{.back = true}) ==
            std::vector<Prompt>{{"B", "Back", Button::B}}),
           "Back shows inside a folder only");
}

void searchAndOptions() {
    expect((opensu::ui::startPrompts(HintContext{.back = true, .clearSearch = true}) ==
            std::vector<Prompt>{{"B", "Clear search", Button::B}}),
           "a search being cleared takes B before Back");
    expect((opensu::ui::startPrompts(HintContext{.back = true, .search = true}) ==
            std::vector<Prompt>{{"B", "Back", Button::B}, {"SEARCH", "Search", Button::Search}}),
           "Search comes last, under Back");
    expect((opensu::ui::startPrompts(HintContext{.search = true, .pad = true}) ==
            std::vector<Prompt>{{"Y", "Search", Button::Y}}),
           "with a pad Y names the search");
    expect((opensu::ui::startPrompts(
                HintContext{.search = true, .layout = true, .flatten = true, .pad = true}) ==
            std::vector<Prompt>{{"Y", "Search", Button::Y},
                                {"X", "Flat", Button::X},
                                {"-", "Layout", Button::Select}}),
           "a page with folders offers the flat view between Search and Layout");
    expect((opensu::ui::startPrompts(HintContext{.flatten = true, .flat = true}) ==
            std::vector<Prompt>{{"X", "Folders", Button::X}}),
           "shown flat, X brings the folders back");
}

void endCorner() {
    expect(opensu::ui::endPrompts(HintContext{}).empty(), "an empty slot selects nothing");
    expect((opensu::ui::endPrompts(HintContext{.select = true}) ==
            std::vector<Prompt>{{"A", "Select", Button::A}}),
           "Select shows on a tile");
    expect((opensu::ui::endPrompts(HintContext{.select = true, .details = true}) ==
            std::vector<Prompt>{{"A", "Details", Button::A}}),
           "A on a game opens its details");
    expect((opensu::ui::endPrompts(HintContext{.select = true, .play = true}) ==
            std::vector<Prompt>{{"A", "Play", Button::A}}),
           "or starts it, where the style's A does");
    expect((opensu::ui::endPrompts(HintContext{.select = true, .play = true, .install = true}) ==
            std::vector<Prompt>{{"A", "Install", Button::A}}),
           "which installs one that is not");
    expect((opensu::ui::endPrompts(HintContext{.menu = true}) ==
            std::vector<Prompt>{{"+", "Menu", Button::Start}}),
           "Menu shows where Start opens the focused tile's menu");
    expect(opensu::ui::endPrompts(HintContext{.select = true, .menu = true}).size() == 2,
           "both together");
}

void aRemote() {
    const HintContext home{
        .select = true, .menu = true, .search = true, .layout = true, .remote = true};
    expect(opensu::ui::startPrompts(home).empty(), "a remote has no key for Search or Layout");
    expect((opensu::ui::endPrompts(home) ==
            std::vector<Prompt>{{"A", "Select", Button::A}, {"A", opensu::ui::remoteRest}}),
           "OK selects, and held leads to them");
    expect((opensu::ui::startPrompts(HintContext{.back = true, .remote = true}) ==
            std::vector<Prompt>{{"B", "Back", Button::B}}),
           "Back is a key it has");
    expect(opensu::ui::endPrompts(HintContext{.remote = true}).empty(),
           "with nothing more to do there is nothing to hold for");
}

} // namespace

int main() try {
    startCorner();
    searchAndOptions();
    endCorner();
    aRemote();
    std::printf("corner_hints: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
