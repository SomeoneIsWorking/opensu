// A corner prompt shows only while its button does something.
#include "corner_hints.hpp"

#include <cstdio>
#include <vector>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using paintedwall::gamepad::Button;
using paintedwall::test::expect;
using paintedwall::ui::HintContext;
using paintedwall::ui::Prompt;

void startCorner() {
    expect(paintedwall::ui::startPrompts(HintContext{}).empty(), "nothing to go back to or detail");
    expect((paintedwall::ui::startPrompts(HintContext{.back = true}) ==
            std::vector<Prompt>{{"B", "Back", Button::B}}),
           "Back shows inside a folder only");
}

void searchAndOptions() {
    expect((paintedwall::ui::startPrompts(HintContext{.back = true, .clearSearch = true}) ==
            std::vector<Prompt>{{"B", "Clear search", Button::B}}),
           "a search being cleared takes B before Back");
    expect((paintedwall::ui::startPrompts(HintContext{.back = true, .search = true}) ==
            std::vector<Prompt>{{"B", "Back", Button::B}, {"SEARCH", "Search", Button::Search}}),
           "Search comes last, under Back");
    expect((paintedwall::ui::startPrompts(HintContext{.search = true, .pad = true}) ==
            std::vector<Prompt>{{"Y", "Search", Button::Y}}),
           "with a pad Y names the search");
}

void endCorner() {
    expect(paintedwall::ui::endPrompts(HintContext{}).empty(), "an empty slot selects nothing");
    expect((paintedwall::ui::endPrompts(HintContext{.select = true}) ==
            std::vector<Prompt>{{"A", "Select", Button::A}}),
           "Select shows on a tile");
    expect((paintedwall::ui::endPrompts(HintContext{.select = true, .details = true}) ==
            std::vector<Prompt>{{"A", "Details", Button::A}}),
           "A on a game opens its details");
    expect((paintedwall::ui::endPrompts(HintContext{.menu = true}) ==
            std::vector<Prompt>{{"+", "Menu", Button::Start}}),
           "Menu shows where Start opens the focused tile's menu");
    expect(paintedwall::ui::endPrompts(HintContext{.select = true, .menu = true}).size() == 2,
           "both together");
}

} // namespace

int main() try {
    startCorner();
    searchAndOptions();
    endCorner();
    std::printf("corner_hints: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
