// The mappings file: a round trip, defaults for a missing or damaged file, damaged entries left
// out, and a save that cannot be written leaving the old file whole.
#include "settings/mapping_store.hpp"

#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <string>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu::input;
using opensu::gamepad::Button;
using opensu::gamepad::Stick;
using opensu::settings::Layer;
using opensu::settings::MappingStore;
using opensu::test::expect;
using Kind = Layer::Kind;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file, std::ios::binary} << text;
}

std::string read(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

MappingScopes sample() {
    MappingScopes scopes;
    ButtonMap global;
    expect(global.setButton(Button::A, PadOutput{Button::B}).empty() &&
               global.setButton(Button::B, PadOutput{Button::A}).empty() &&
               global.setButton(Button::X, PadOutput{}).empty() &&
               global.setButton(Button::L4, Combo{keys::Escape}).empty() &&
               global.setButton(Button::R4, GyroMouse{150}).empty(),
           "the global swap, a back button sending Esc and one making the gyro the mouse");
    expect(global.setStick(Stick::Left, StickMouse{200}).empty() &&
               global.setStick(Stick::Right, std::nullopt).empty() &&
               global.setButton(Button::R1, MouseButton::Left).empty(),
           "the left stick as the mouse, the right one itself and R1 clicking");
    scopes.set(Layer{}, global);
    ButtonMap emulator;
    expect(emulator.setChord(PadChord{Button::Select, Button::R1}, Action::SaveState).empty() &&
               emulator
                   .setChord(PadChord{Button::Start, Button::L2},
                             PadOutput{Button::Select, Button::Start})
                   .empty() &&
               emulator.setChord(PadChord{Button::Start, Button::R2}, Combo{keys::F1, false, true})
                   .empty() &&
               emulator.setChord(PadChord{Button::Guide, Button::R2}, MouseButton::Left).empty(),
           "an emulator's chords, one pressing Shift+F1 and one held on Guide clicking");
    scopes.set(Layer{Kind::Emulator, "pcsx2"}, emulator);
    scopes.set(Layer{Kind::Game, "rom:/r/Kirby.gba"}, ButtonMap{});
    scopes.setSteamInputGlobal(true);
    scopes.setSteamInput("steam:620", false);
    return scopes;
}

void roundTrip(const fs::path& dir) {
    const MappingStore store{dir / "config" / "mappings.json"};
    expect(store.load() == MappingScopes{}, "a missing file keeps nothing");
    std::string error;
    expect(store.save(sample(), error) && error.empty(), "the mappings are written");
    expect(store.load() == sample(), "and read back as they were");
    expect(store.load().at(Layer{Kind::Game, "rom:/r/Kirby.gba"}) != nullptr,
           "a game's empty mapping is kept: it still replaces its emulator's");
    expect(read(store.file()).find("\"saveState\"") != std::string::npos,
           "actions are kept by their settings spelling");
    expect(read(store.file()).find("\"Shift+F1\"") != std::string::npos,
           "keys are kept by their caps' names");
    expect(read(store.file()).find("\"gyroMouse\"") != std::string::npos &&
               read(store.file()).find("\"speed\": 150") != std::string::npos,
           "the gyro mouse is kept with its speed");
}

void aGyroMouseReadsBack(const fs::path& dir) {
    const MappingStore store{dir / "gyro" / "mappings.json"};
    write(store.file(), R"({
        "global": {"buttons": {"r4": {"gyroMouse": {}}, "l4": {"gyroMouse": {"speed": 300}},
                               "r5": {"gyroMouse": {"speed": "fast"}},
                               "l5": {"gyroMouse": {"speed": 5}}}}
    })");
    const MappingScopes loaded = store.load();
    const ButtonMap* global = loaded.at(Layer{});
    expect(global != nullptr &&
               global->gyroMice() == std::map<Button, GyroMouse>{{Button::L4, GyroMouse{300}},
                                                                 {Button::R4, GyroMouse{100}}},
           "a gyro mouse without a speed is at 100%, a damaged or out of range one left out");
}

void aButtonsActionReadsBack(const fs::path& dir) {
    const MappingStore store{dir / "action" / "mappings.json"};
    write(store.file(), R"({
        "global": {"buttons": {"r4": {"action": "quickMenu"}, "l4": {"action": "nonsense"},
                               "r5": {"action": "confirm"}}}
    })");
    const MappingScopes loaded = store.load();
    const ButtonMap* global = loaded.at(Layer{});
    expect(global != nullptr && global->buttons().size() == 1 &&
               global->actions() == std::map<Button, Action>{{Button::R4, Action::QuickMenu}},
           "a button's action is read; none, or one a chord cannot do, is left out");
    std::string error;
    expect(store.save(loaded, error) && store.load() == loaded, "and is written as it was");
}

void damagedMiceAreLeftOut(const fs::path& dir) {
    const MappingStore store{dir / "mouse" / "mappings.json"};
    write(store.file(), R"({
        "global": {"buttons": {"r1": {"mouse": "left"}, "l1": {"mouse": "fourth"}},
                   "sticks": {"left": {"mouse": {}}, "right": {"mouse": {"speed": "fast"}},
                              "middle": "stick"}},
        "emulators": {"pcsx2": {"sticks": "none"}}
    })");
    const MappingScopes loaded = store.load();
    const ButtonMap* global = loaded.at(Layer{});
    expect(global != nullptr && global->buttons().size() == 1 &&
               global->clicks() == std::map<Button, MouseButton>{{Button::R1, MouseButton::Left}},
           "a mouse button is read, one with no such name left out");
    expect(global->sticks().size() == 1 &&
               global->stickMice() == std::map<Stick, StickMouse>{{Stick::Left, StickMouse{100}}},
           "a stick mouse without a speed is at 100%, damaged ones left out");
    const ButtonMap* emulator = loaded.at(Layer{Kind::Emulator, "pcsx2"});
    expect(emulator != nullptr && emulator->empty(), "as are sticks that are no list of them");
}

void damage(const fs::path& dir) {
    const MappingStore store{dir / "damaged" / "mappings.json"};
    write(store.file(), "{ not json");
    expect(store.load() == MappingScopes{}, "an unparsable file keeps nothing");
    write(store.file(), R"({
        "global": {"buttons": {"a": ["b"], "guide": ["a"], "nonsense": ["a"], "x": "y"},
                   "chords": [{"modifier": "l1", "trigger": "r1", "action": "confirm"},
                              {"modifier": "l1", "trigger": "r2", "action": "loadState"},
                              {"modifier": "l1", "trigger": "l3"}]},
        "emulators": {"pcsx2": "not a map"},
        "games": [],
        "steamInput": {"global": "yes", "games": {"steam:1": true, "steam:2": 3}}
    })");
    const MappingScopes loaded = store.load();
    const ButtonMap* global = loaded.at(Layer{});
    expect(global != nullptr && global->buttons().size() == 1 &&
               global->output(Button::A) == ButtonOutput{PadOutput{Button::B}},
           "the good button stays and the damaged ones are left out");
    expect(global->chords().size() == 1 &&
               global->chords().front().output == ChordOutput{Action::LoadState},
           "as do the damaged chords");
    expect(loaded.maps().size() == 1, "a mapping that is not one is left out");
    expect(!loaded.steamInputGlobal() && loaded.steamInputOf("steam:1") == true &&
               !loaded.steamInputOf("steam:2"),
           "and so are Steam Input values that are not true or false");
}

void aFailedSaveKeepsTheOldFile(const fs::path& dir) {
    const fs::path folder = dir / "locked";
    const MappingStore store{folder / "mappings.json"};
    std::string error;
    expect(store.save(sample(), error), "the first save is written");
    const std::string before = read(store.file());
    // A folder where the save writes its partial file makes the write fail on every OS.
    const fs::path blocker = folder / "mappings.json.part";
    fs::create_directories(blocker);
    MappingScopes changed = sample();
    changed.clear(Layer{});
    const bool saved = store.save(changed, error);
    expect(!saved && !error.empty(), "a save that cannot be written fails");
    expect(read(store.file()) == before && store.load() == sample(), "and the old file is whole");
    std::size_t files = 0;
    for (const auto& entry : fs::directory_iterator{folder}) {
        files += entry.path() != blocker ? 1 : 0;
    }
    expect(files == 1, "no half-written file is left beside it");
}

} // namespace

int main() try {
    try {
        const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mapping_store"};
        roundTrip(scratch.path());
        damage(scratch.path());
        aGyroMouseReadsBack(scratch.path());
        aButtonsActionReadsBack(scratch.path());
        damagedMiceAreLeftOut(scratch.path());
        aFailedSaveKeepsTheOldFile(scratch.path());
        std::printf("mapping_store: all checks passed\n");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
