// The breadcrumb trail on the Settings screen, the Devices page and the Downloads page: the page
// then its category or tab, in place of the section's levels, and the page's level is the only
// place.
#include <cstdio>

#include "breadcrumb_trail.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

void settingsReplacesTheSectionTrail() {
    app::TrailState state;
    state.tab = {library::Section::Library};
    state.search = "hades";
    state.settings = "Audio";
    const ui::Trail trail = app::trailOf(state);
    expect(trail.size() == 2 && trail[0].label == "Settings" && trail[1].label == "Audio",
           "Settings > Audio, nothing of Library");
    expect(ui::isPlace(trail[0]) && !ui::isPlace(trail[1]),
           "the Settings level can be clicked, the category is a page");
    state.settings.clear();
    expect(app::trailOf(state)[0].label == "Library",
           "without the screen the section's trail is back");
}

void friendsIsUnderLibrary() {
    app::TrailState state;
    state.friends = true;
    state.friendName = "Ada";
    const ui::Trail trail = app::trailOf(state);
    expect(trail.size() == 3 && trail[0].label == "Library" && trail[1].label == "Friends" &&
               trail[2].label == "Ada",
           "Library > Friends > the friend");
}

void devicesReplacesTheSectionTrail() {
    app::TrailState state;
    state.tab = {library::Section::Library};
    state.folders = {library::Folder{library::Console{"gc", "GameCube", 1}}};
    state.devices = "Bluetooth";
    ui::Trail trail = app::trailOf(state);
    expect(trail.size() == 2 && trail[0].label == "Devices" && trail[1].label == "Bluetooth",
           "Devices > Bluetooth, nothing of Library");
    expect(ui::isPlace(trail[0]) && trail[0].kind == ui::CrumbKind::Devices &&
               !ui::isPlace(trail[1]),
           "the Devices level can be clicked, the tab is a page");
    state.devices = "Paired devices";
    state.installGames = true;
    trail = app::trailOf(state);
    expect(trail.size() == 3 && trail[2].label == "Install games" && !ui::isPlace(trail[2]),
           "a paired device's Install games page is a level over its tab");
    state.installGames = false;
    state.settings = "Audio";
    trail = app::trailOf(state);
    expect(trail[0].label == "Devices", "when both are named the Devices page, opened later, wins");
    state.devices.clear();
    state.settings.clear();
    expect(app::trailOf(state)[0].label == "Library",
           "without the page the section's trail is back");
}

void downloadsReplacesEveryTrail() {
    app::TrailState state;
    state.tab = {library::Section::Library};
    state.search = "hades";
    state.devices = "Bluetooth";
    state.downloads = true;
    const ui::Trail trail = app::trailOf(state);
    expect(trail.size() == 1 && trail[0].label == "Downloads" && !ui::isPlace(trail[0]),
           "Downloads alone, a page, over whatever was open under it");
    state.updates = true;
    const ui::Trail updates = app::trailOf(state);
    expect(updates.size() == 2 && updates[1].label == "Updates", "its Updates tab is a level");
    state.updates = false;
    state.downloads = false;
    expect(app::trailOf(state)[0].label == "Devices", "closing it brings back the trail below");
    state.nowPlaying = true;
    const ui::Trail playing = app::trailOf(state);
    expect(playing.size() == 1 && playing[0].label == "Now playing" && !ui::isPlace(playing[0]),
           "Now playing alone too");
}

void achievementsAreALevelOverTheirGame() {
    app::TrailState state;
    state.tab = {library::Section::Library};
    state.game = "Celeste";
    state.achievements = true;
    const ui::Trail trail = app::trailOf(state);
    expect(trail.size() == 3 && trail[2].label == "Achievements" && !ui::isPlace(trail[2]),
           "Library > Celeste > Achievements");
}

} // namespace

int main() try {
    achievementsAreALevelOverTheirGame();
    friendsIsUnderLibrary();
    devicesReplacesTheSectionTrail();
    downloadsReplacesEveryTrail();
    settingsReplacesTheSectionTrail();
    std::printf("breadcrumb_trail: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
