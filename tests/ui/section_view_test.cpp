// How each section is presented, and how many tiles it shows at once.
#include "section_view.hpp"

#include <cstdio>

#include "check.hpp"
#include "support/test_main.hpp"

namespace {

using opensu::config::HomeMode;
using opensu::library::Section;
using opensu::test::expect;
using opensu::ui::Presentation;
using opensu::ui::presentationOf;
using opensu::ui::visibleTiles;

void viewports() {
    expect(opensu::ui::gridViewport.rows == 3 && opensu::ui::gridViewport.columns == 4,
           "the grid is 3 rows by 4 columns, in Home and in Library");
}

void presentations() {
    expect(presentationOf(Section::Home, HomeMode::Standard) == Presentation::Grid,
           "Home is a grid");
    expect(presentationOf(Section::Home, HomeMode::List) == Presentation::List,
           "but in its List layout");
    expect(presentationOf(Section::Library, HomeMode::List) == Presentation::Grid &&
               presentationOf(Section::Folder, HomeMode::List) == Presentation::Grid,
           "Library and a folder are the grid whatever Home's layout");
}

void visible() {
    expect(visibleTiles(30) == 12, "a section shows 3 x 4 tiles");
    expect(visibleTiles(5) == 5, "or all it has");
    expect(visibleTiles(0) == 0, "or none");
}

} // namespace

int main() try {
    viewports();
    presentations();
    visible();
    std::printf("section_view: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
