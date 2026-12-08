// The dock's tabs cycling with wrap, folder tabs coming and going, and the spellings of sections
// and Library modes.
#include "library/sections.hpp"

#include <cstdio>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using paintedwall::library::LibraryMode;
using paintedwall::library::Section;
using paintedwall::library::Sections;
using paintedwall::library::Tab;
using paintedwall::test::expect;

const Tab home{Section::Home};
const Tab library{Section::Library};
const Tab favourites{.section = Section::Folder, .folder = "favourites"};
const Tab coop{.section = Section::Folder, .folder = "f1"};

void cyclingWraps() {
    Sections sections;
    expect(sections.active() == home, "the first section is Home");
    expect(sections.cycle(1) == library && sections.active() == library,
           "R1 from Home reaches Library");
    expect(sections.cycle(1) == home, "R1 from the last section wraps to the first");
    expect(sections.cycle(-1) == library, "L1 from the first section wraps to the last");
    expect(sections.cycle(-1) == home, "L1 moves back one");
    expect(sections.cycle(2) == home && sections.cycle(-3) == library,
           "a longer step wraps as often as it needs to");
}

void folderTabsFollowLibrary() {
    Sections sections;
    expect(!sections.setFolders({"favourites", "f1"}) && sections.tabs().size() == 4,
           "folder tabs come after Home and Library");
    expect(sections.cycle(2) == favourites && sections.cycle(1) == coop &&
               sections.cycle(1) == home,
           "R1 walks through them and wraps to Home");
    sections.cycle(3);
    expect(!sections.setFolders({"f1"}) && sections.active() == coop,
           "the tab showing stays when another goes");
    expect(sections.setFolders({}) && sections.active() == library,
           "and Library shows when its own tab goes");
}

void stepsReachATab() {
    Sections sections;
    sections.setFolders({"favourites", "f1"});
    for (const Tab& from : sections.tabs()) {
        for (const Tab& to : sections.tabs()) {
            Sections walk;
            walk.setFolders({"favourites", "f1"});
            walk.cycle(walk.stepsTo(from));
            expect(walk.active() == from && walk.cycle(walk.stepsTo(to)) == to,
                   "the steps to a tab cycle to it");
        }
    }
    expect(sections.stepsTo(home) == 0 && sections.stepsTo(Tab{Section::Folder, "gone"}) == 0,
           "a tab is no steps from itself, and no tab none");
}

void spellings() {
    expect(paintedwall::library::key(Section::Home) == "home" &&
               paintedwall::library::key(Section::Library) == "library" &&
               paintedwall::library::key(favourites) == "folder:favourites",
           "sections have control channel names");
    for (const LibraryMode mode : paintedwall::library::allLibraryModes) {
        expect(paintedwall::library::libraryModeOf(paintedwall::library::key(mode)) == mode,
               "a mode's key names it back");
    }
    expect(!paintedwall::library::libraryModeOf("list") && !paintedwall::library::libraryModeOf(""),
           "iiSU's List layout has no picker, so it is no mode here");
    expect(paintedwall::library::label(LibraryMode::Xmb) == "XMB" &&
               paintedwall::library::label(LibraryMode::Carousel) == "Carousel" &&
               paintedwall::library::label(LibraryMode::Standard) == "Standard",
           "the card names are iiSU's");
}

} // namespace

int main() try {
    cyclingWraps();
    folderTabsFollowLibrary();
    stepsReachATab();
    spellings();
    std::printf("sections: all checks passed\n");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
