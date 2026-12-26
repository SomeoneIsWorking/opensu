// The mapping editor as the player drives it: a game's page, a button picked from the picker's tabs
// and kept on disk, each level set from the button's bindings panel, a chord turned off as an
// override and the override removed, a chord heard and given an output, a key combination with Alt,
// the refusals, Steam Input taking the game, Settings › Devices › Controllers, and the Guide chords
// set on the same card.
#include "app/mapping_editor.hpp"

#include <algorithm>

#include <array>
#include <cstdio>
#include <deque>
#include <exception>
#include <filesystem>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gamepad::Button;
using test::expect;
using Kind = settings::Layer::Kind;

struct Said {
    std::string text;
    bool error{false};
};

gamepad::Event event(Button button, bool pressed) {
    gamepad::Event event;
    event.button = button;
    event.pressed = pressed;
    return event;
}

constexpr std::array<std::pair<ui::Direction, Button>, 4> moves{
    {{ui::Direction::Up, Button::Up},
     {ui::Direction::Down, Button::Down},
     {ui::Direction::Left, Button::Left},
     {ui::Direction::Right, Button::Right}}};

/// The direction buttons that take `start`'s focus (its choice while picking) to where `arrived`
/// holds, found on copies of the page; nothing when no path gets there.
std::optional<std::vector<Button>>
route(const ui::MappingPage& start, const std::function<bool(const ui::MappingPage&)>& arrived) {
    const bool picking = start.mode() == ui::MappingMode::Picking;
    const auto at = [picking](const ui::MappingPage& page) {
        return picking ? page.choice() : page.focus();
    };
    std::deque<std::pair<ui::MappingPage, std::vector<Button>>> queue{{start, {}}};
    std::set<std::size_t> seen{at(start)};
    while (!queue.empty()) {
        auto [page, path] = std::move(queue.front());
        queue.pop_front();
        if (arrived(page)) {
            return path;
        }
        for (const auto& [direction, button] : moves) {
            ui::MappingPage next = page;
            if (next.move(direction) && seen.insert(at(next)).second) {
                std::vector<Button> longer = path;
                longer.push_back(button);
                queue.emplace_back(std::move(next), std::move(longer));
            }
        }
    }
    return std::nullopt;
}

/// Whether choice `i` of `page`'s picker is on the tab shown.
bool shownNow(const ui::MappingPage& page, std::size_t i) {
    return page.picker().tabs.size() < 2 || ui::onTab(page.picker().choices[i], page.tab());
}

/// How many of the shell's actions a button or chord can do.
std::size_t buttonActions() {
    return static_cast<std::size_t>(std::ranges::count_if(input::allActions, input::takesPadChord));
}

/// How many choices of the picker's tab shown there are.
std::size_t onTabShown(const ui::MappingPage& page) {
    std::size_t count = 0;
    for (std::size_t i = 0; i < page.picker().choices.size(); ++i) {
        count += shownNow(page, i) ? 1 : 0;
    }
    return count;
}

/// How many items, or choices of the tab shown while picking, `page`'s focus can reach from where
/// it is.
std::size_t reachable(const ui::MappingPage& page) {
    const bool picking = page.mode() == ui::MappingMode::Picking;
    const std::size_t count = picking ? page.picker().choices.size() : page.items().size();
    std::size_t reached = 0;
    for (std::size_t i = 0; i < count; ++i) {
        if (picking && !shownNow(page, i)) {
            continue;
        }
        reached += route(page,
                         [&](const ui::MappingPage& there) {
                             return (picking ? there.choice() : there.focus()) == i;
                         })
                       ? 1
                       : 0;
    }
    return reached;
}

library::Game romGame(std::string id) {
    library::Game game;
    game.id = std::move(id);
    game.source = library::Source::Rom;
    game.sourceId = "gba";
    game.title = "Kirby";
    game.emulator = "mGBA";
    game.emulatorOptions = {
        library::EmulatorOption{"mGBA", true, {}, "mgba", false, {}, {}, {}, {}, false}};
    return game;
}

library::Game steamGame() {
    library::Game game;
    game.id = "steam:620";
    game.title = "Portal 2";
    return game;
}

struct Rig {
    explicit Rig(const fs::path& dir, input::BackNames back = gamepad::namedBackButtons,
                 Button machine = Button::Guide)
        : file{dir / "mappings.json"}, back{back}, shortcuts{{}, machine},
          preferences{settings::Store{dir / "settings.json"}, [](const std::string&) {
                      }} {
    }

    [[nodiscard]] input::MappingScopes onDisk() const {
        return settings::MappingStore{file}.load();
    }
    /// Walks focus to the item `id` with the direction buttons, out of a bindings panel first.
    void focus(const std::string& id) {
        if (page.mode() == ui::MappingMode::Panel) {
            editor.act(Button::B);
        }
        const std::optional<std::vector<Button>> path =
            route(page, [&id](const ui::MappingPage& there) {
                return there.focused() != nullptr && there.focused()->id == id;
            });
        expect(path.has_value(), "the item is on the page and focus reaches it");
        for (const Button button : path.value_or(std::vector<Button>{})) {
            editor.act(button);
        }
        expect(page.focusName() == id, "focus walked there");
    }
    [[nodiscard]] const ui::MappingItem& row(const std::string& id) const {
        for (const ui::MappingItem& shown : page.items()) {
            if (shown.id == id) {
                return shown;
            }
        }
        expect(false, "an item with that id is on the page");
        return page.items().front();
    }
    /// The focused button's panel row `id`.
    [[nodiscard]] const ui::MappingItem& panelRow(const std::string& id) const {
        for (const ui::MappingItem& shown : page.panelRows()) {
            if (shown.id == id) {
                return shown;
            }
        }
        expect(false, "a panel row with that id is shown");
        return page.panelRows().front();
    }
    /// The panel's headings, top first.
    [[nodiscard]] std::vector<std::string> headings() const {
        std::vector<std::string> names;
        for (const ui::MappingItem& shown : page.panelRows()) {
            if (shown.heading) {
                names.push_back(shown.label);
            }
        }
        return names;
    }
    /// Walks focus in the open bindings panel to row `id` with Up and Down.
    void toRow(const std::string& id) {
        expect(page.mode() == ui::MappingMode::Panel, "the bindings panel has focus");
        for (std::size_t i = 0; i < page.panelRows().size(); ++i) {
            editor.act(Button::Up);
        }
        for (std::size_t i = 0; i < page.panelRows().size() && page.focusName() != id; ++i) {
            editor.act(Button::Down);
        }
        expect(page.focusName() == id, "Up and Down reach the row");
    }
    /// The labels of the picker's tiles on every tab, such as Off and Remove override.
    [[nodiscard]] std::vector<std::string> onEveryTab() const {
        std::vector<std::string> labels;
        for (const ui::MappingChoice& choice : page.picker().choices) {
            if (choice.tab == ui::everyTab) {
                labels.push_back(choice.label);
            }
        }
        return labels;
    }
    [[nodiscard]] std::string current() const {
        return page.picker().choices.at(page.choice()).label;
    }
    /// Steps the picker's tabs with LB and RB to the first tab holding the tile `label`.
    void tabTo(const std::string& label) {
        // A key and an action can share a name, each on its own tab.
        if (std::ranges::any_of(page.picker().choices, [&](const ui::MappingChoice& tile) {
                return tile.label == label && ui::onTab(tile, page.tab());
            })) {
            return;
        }
        const auto found =
            std::ranges::find(page.picker().choices, label, &ui::MappingChoice::label);
        expect(found != page.picker().choices.end(), "the picker has the tile");
        if (found == page.picker().choices.end() || found->tab == ui::everyTab ||
            page.picker().tabs.size() < 2) {
            return;
        }
        while (page.tab() < found->tab) {
            editor.act(Button::R1);
        }
        while (page.tab() > found->tab) {
            editor.act(Button::L1);
        }
    }
    /// Walks the picker to the tile labelled `label`, on its tab, and picks it; from a button's
    /// bindings panel, its picker opens first.
    void choose(const std::string& label) {
        if (page.mode() == ui::MappingMode::Panel) {
            editor.act(Button::A);
        }
        expect(page.mode() == ui::MappingMode::Picking, "the picker is up");
        tabTo(label);
        const std::optional<std::vector<Button>> path =
            route(page, [&label](const ui::MappingPage& there) {
                return there.focusName() == label;
            });
        expect(path.has_value(), "the picker has the tile and focus reaches it");
        for (const Button button : path.value_or(std::vector<Button>{})) {
            editor.act(button);
        }
        editor.act(Button::A);
    }

    /// Picks openSU's action `label` in the open picker, whichever tab it opened on.
    void chooseAction(const std::string& label) {
        for (std::size_t i = 0; i < page.picker().tabs.size(); ++i) {
            if (page.tabName() != "System functions") {
                editor.act(Button::R1);
            }
        }
        choose(label);
    }

    fs::path file;
    input::BackNames back;
    audio::SdlSoundPlayer sounds;
    input::Shortcuts shortcuts;
    std::vector<Said> said;
    int changes{0};
    /// Whether a connected controller has a gyro.
    bool gyro{true};
    /// The game being played; none out of a game.
    const library::Game* playing{nullptr};
    /// Whether a game's mouse can be moved here.
    bool mouse{true};
    int chordChanges{0};
    app::Preferences preferences;
    app::ShortcutEditor shellChords{shortcuts, preferences,
                                    [this](const std::string& text, bool error) {
                                        said.push_back({text, error});
                                    },
                                    [this] {
                                        ++chordChanges;
                                    },
                                    back};
    ui::MappingPage page;
    app::MappingEditor editor{
        page,
        settings::MappingStore{file},
        sounds,
        shortcuts,
        shellChords,
        app::MappingEditor::Hooks{[this](const std::string& text, bool error) {
                                      said.push_back({text, error});
                                  },
                                  [this] {
                                      ++changes;
                                  },
                                  [] {
                                      return std::vector<app::MappingEditor::Emulator>{
                                          {"pcsx2", "PCSX2"}, {"mgba", "mGBA"}};
                                  },
                                  [](const settings::Layer& level) {
                                      switch (level.kind) {
                                      case Kind::Global:
                                          return std::string{"All games"};
                                      case Kind::System:
                                          return std::string{"Game Boy Advance"};
                                      case Kind::Emulator:
                                          return level.id == "mgba" ? std::string{"mGBA"}
                                                                    : level.id;
                                      case Kind::Game:
                                          return std::string{"This game"};
                                      case Kind::Libretro:
                                          return std::string{"Libretro"};
                                      }
                                      return level.id;
                                  },
                                  [this] {
                                      return gyro;
                                  },
                                  [this] {
                                      return playing;
                                  },
                                  [this] {
                                      return mouse;
                                  }},
        back};
};

void aGameGetsItsOwnMapping(const fs::path& dir) {
    Rig rig{dir};
    const library::Game game = romGame("rom:/r/Kirby.gba");
    expect(library::layerKeysOf(game) == settings::LayerKeys{game.id, "gba", "mgba", false},
           "a ROM's mapping is also found by its system and its emulator's catalog id");
    rig.editor.openGame(game);
    expect(rig.editor.active() && rig.page.state() == "board" &&
               rig.page.title() == "Controls · Kirby" && rig.page.focusName() == "button.a",
           "the page opens on the game, focused on A");
    expect(rig.page.items().front().id == "steam" && rig.row("button.a").value == "A" &&
               !rig.row("button.a").changed && rig.row("button.a").source == "A sends itself",
           "with its Steam Input switch, then every button sending itself");
    std::vector<std::string> ids;
    for (const ui::MappingItem& item : rig.page.items()) {
        ids.push_back(item.id);
    }
    expect(ids ==
               std::vector<std::string>{
                   "steam",       "button.a",      "button.b",     "button.x",  "button.y",
                   "button.l1",   "button.r1",     "button.l2",    "button.r2", "button.l3",
                   "button.r3",   "button.select", "button.start", "button.up", "button.down",
                   "button.left", "button.right",  "button.l4",    "button.r4", "button.l5",
                   "button.r5",   "mousePreset"},
           "the items keep the control channel's ids");
    expect(reachable(rig.page) == rig.page.items().size(), "focus reaches every item");

    rig.editor.act(Button::A);
    expect(rig.page.state() == "panel" && rig.page.focusName() == "game:button.a" &&
               rig.headings() ==
                   std::vector<std::string>{"This game", "mGBA", "Game Boy Advance", "All games"} &&
               rig.page.panelRows().size() == 12 && rig.panelRow("game:button.a").value == "A" &&
               rig.panelRow("game:button.a").origin == "Default" &&
               rig.panelRow("game:withChord").label == "+ Chord",
           "A on a button opens its bindings on the game's row: every level, the most specific "
           "first, what it sends there, then Chord");
    rig.editor.act(Button::A);
    expect(rig.page.state() == "picking" && rig.current() == "A" &&
               rig.page.picker().glyphs == std::vector<std::string>{"A"} &&
               rig.page.tabName() == "Controller buttons",
           "A puts up what the button can send, headed by its glyph, on what it sends now");
    expect(rig.page.picker().tabs == std::vector<std::string>{"Controller buttons", "Keyboard keys",
                                                              "Frequent shortcuts", "Mouse",
                                                              "System functions"},
           "in tabs: a button sends buttons or keys, aims with the gyro or performs an action");
    expect(rig.page.picker().choices.size() ==
                   18 + input::bindableKeys().size() + app::frequentShortcuts().size() +
                       input::mouseButtons.size() + 1 + buttonActions() &&
               onTabShown(rig.page) == 18 && reachable(rig.page) == 18,
           "a tile per pad button, Nothing and Select + Start on the first, every one reachable");
    rig.editor.act(Button::R1);
    expect(rig.page.tabName() == "Keyboard keys" && rig.current() == "Esc" &&
               onTabShown(rig.page) == input::bindableKeys().size() &&
               reachable(rig.page) == input::bindableKeys().size(),
           "RB steps to the keys, focused on the first, every key reachable");
    rig.editor.act(Button::R1);
    expect(rig.page.tabName() == "Frequent shortcuts" &&
               reachable(rig.page) == app::frequentShortcuts().size(),
           "then the key combinations");
    rig.editor.act(Button::R1);
    expect(rig.page.tabName() == "Mouse" && rig.current() == "Left click" &&
               reachable(rig.page) == input::mouseButtons.size() + 1,
           "then the mouse's buttons and the gyro mouse");
    rig.editor.act(Button::R1);
    expect(rig.page.tabName() == "System functions" && reachable(rig.page) == buttonActions(),
           "then what " OPENSU_DISPLAY_NAME " does itself");
    rig.editor.act(Button::R1);
    expect(rig.page.tabName() == "System functions", "RB stops at the last tab");
    rig.editor.act(Button::L1);
    rig.editor.act(Button::L1);
    rig.editor.act(Button::L1);
    rig.editor.act(Button::L1);
    expect(rig.page.tabName() == "Controller buttons", "LB steps back to the first");
    rig.editor.act(Button::B);
    expect(rig.page.state() == "panel" && rig.onDisk() == input::MappingScopes{},
           "B closes the picker without a change, back to the bindings");
    rig.editor.act(Button::B);
    expect(rig.page.state() == "board" && rig.page.focusName() == "button.a",
           "and B again to the board");

    rig.editor.act(Button::A);
    rig.choose("B");
    expect(rig.row("button.a").value == "B" && rig.row("button.a").changed &&
               rig.row("button.a").valueGlyphs == std::vector<std::string>{"B"} &&
               rig.page.state() == "panel" && rig.panelRow("game:button.a").own &&
               rig.panelRow("game:button.a").origin == "Set here" &&
               rig.panelRow("emulator:button.a").value == "A",
           "the chip reads its new output, as a glyph, set at the game's level alone");
    const input::MappingScopes saved = rig.onDisk();
    const input::ButtonMap* own = saved.at(settings::Layer{Kind::Game, game.id});
    expect(own != nullptr &&
               own->output(Button::A) == input::ButtonOutput{input::PadOutput{Button::B}} &&
               rig.changes == 1,
           "the game's own mapping is on disk and the shell told");
    expect(rig.editor.forGame(game).output(Button::A) ==
                   input::ButtonOutput{input::PadOutput{Button::B}} &&
               rig.editor.forGame(romGame("rom:/r/Other.gba")).empty(),
           "it plays for the game alone");

    rig.focus("button.x");
    rig.editor.act(Button::A);
    rig.choose("Select + Start");
    expect(rig.row("button.x").value == "Select + Start" &&
               rig.row("button.x").valueGlyphs == std::vector<std::string>{"-", "+"},
           "a button can send two");
    rig.focus("button.y");
    rig.editor.act(Button::A);
    rig.choose("Nothing");
    expect(rig.row("button.y").value == "Nothing" && rig.row("button.y").valueGlyphs.empty(),
           "or nothing");
    rig.focus("button.l4");
    rig.editor.act(Button::A);
    rig.choose("Esc");
    expect(rig.row("button.l4").value == "Esc key" &&
               rig.editor.forGame(game).output(Button::L4) ==
                   input::ButtonOutput{input::Combo{input::keys::Escape}},
           "or a keyboard key");

    expect(rig.row("button.a").own &&
               rig.row("button.a").source == "A sends B, set for This game" &&
               rig.page.noteShown() == rig.row("button.l4").source,
           "a button set here says so on the note line while focused");

    rig.focus("clear.game");
    expect(rig.row("clear.game").label == "Clear This game", "Clear names the level it clears");
    rig.editor.act(Button::A);
    expect(rig.editor.forGame(game).empty() && rig.row("button.a").value == "A",
           "reset gives the game what it would inherit");
    rig.editor.act(Button::B);
    expect(!rig.editor.active(), "B closes the page");
}

void anEmulatorsMappingIsSharedAndCopied(const fs::path& dir) {
    Rig rig{dir};
    rig.editor.openEmulator("mgba", "mGBA");
    rig.focus("button.l1");
    rig.editor.act(Button::A);
    rig.choose("R1");
    rig.editor.close();
    const library::Game kirby = romGame("rom:/r/Kirby.gba");
    expect(rig.editor.forGame(kirby).output(Button::L1) ==
                   input::ButtonOutput{input::PadOutput{Button::R1}} &&
               rig.editor.forGame(romGame("rom:/r/Metroid.gba")).output(Button::L1) ==
                   input::ButtonOutput{input::PadOutput{Button::R1}},
           "every game the emulator runs plays with its mapping");
    expect(rig.editor.forGame(steamGame()).empty(), "a native game does not");

    rig.editor.openGame(kirby);
    expect(rig.row("button.l1").value == "R1" && rig.row("button.l1").own &&
               rig.row("button.l1").source == "L1 sends R1, set for mGBA",
           "a game shows what the button does in the end and where it is set");
    rig.focus("button.a");
    rig.editor.act(Button::A);
    rig.choose("Y");
    expect(rig.editor.forGame(kirby).output(Button::L1) ==
                   input::ButtonOutput{input::PadOutput{Button::R1}} &&
               rig.editor.forGame(kirby).output(Button::A) ==
                   input::ButtonOutput{input::PadOutput{Button::Y}},
           "a change sets the one button for the game, the rest still the emulator's");
    expect(rig.onDisk().at(settings::Layer{Kind::Game, kirby.id})->buttons().size() == 1 &&
               rig.onDisk().at(settings::Layer{Kind::Emulator, "mgba"})->output(Button::A) ==
                   input::ButtonOutput{input::PadOutput{Button::A}},
           "the game keeps that button alone and the emulator's is left alone");
}

void eachLevelIsSetFromThePanel(const fs::path& dir) {
    Rig rig{dir};
    const library::Game kirby = romGame("rom:/r/Kirby.gba");
    rig.editor.openGame(kirby);
    rig.focus("button.l1");
    rig.editor.act(Button::A);
    rig.toRow("emulator:button.l1");
    rig.choose("R1");
    expect(rig.onDisk().at(settings::Layer{Kind::Emulator, "mgba"})->output(Button::L1) ==
                   input::ButtonOutput{input::PadOutput{Button::R1}} &&
               rig.onDisk().at(settings::Layer{Kind::Game, kirby.id}) == nullptr &&
               rig.panelRow("emulator:button.l1").own &&
               rig.panelRow("emulator:button.l1").origin == "Set here",
           "a pick on the emulator's row is the emulator's");
    expect(!rig.panelRow("game:button.l1").own && rig.panelRow("game:button.l1").value == "R1" &&
               rig.panelRow("game:button.l1").origin == "From mGBA" &&
               rig.row("button.l1").source == "L1 sends R1, set for mGBA",
           "the game's row inherits it, and the board says where it is set");
    rig.toRow("game:button.l1");
    rig.choose("L1");
    expect(rig.panelRow("game:button.l1").own &&
               rig.row("button.l1").source == "L1 sends itself, set for This game" &&
               rig.editor.forGame(kirby).output(Button::L1) ==
                   input::ButtonOutput{input::PadOutput{Button::L1}},
           "the game can send the button itself over its emulator's");
    rig.editor.act(Button::A);
    expect(rig.onEveryTab() == std::vector<std::string>{"Remove override"},
           "a button set at a level has Remove override");
    rig.choose("Remove override");
    expect(!rig.panelRow("game:button.l1").own && rig.row("button.l1").value == "R1" &&
               rig.onDisk().at(settings::Layer{Kind::Game, kirby.id}) == nullptr,
           "Remove override gives the game the emulator's again");

    rig.toRow("global:withChord");
    rig.editor.act(Button::A);
    expect(rig.page.prompt() == "Press a button to chord with L1 for All games",
           "Chord on a level's row says the level");
    rig.editor.capturePad({event(Button::R1, true)});
    expect(rig.onEveryTab().empty(), "a new chord has neither Off nor Remove override");
    rig.choose("Load state");
    const input::PadChord chord{Button::L1, Button::R1};
    expect(rig.editor.forGame(kirby).chord(chord) != nullptr &&
               rig.panelRow("game:chord.l1.r1").origin == "From All games",
           "a chord for all games reaches the game");
    rig.toRow("game:chord.l1.r1");
    rig.editor.act(Button::A);
    expect(rig.onEveryTab() == std::vector<std::string>{"Off"},
           "an inherited chord can be turned off at the game, and has no override to remove");
    rig.choose("Off");
    expect(rig.panelRow("game:chord.l1.r1").value == "Off" &&
               rig.panelRow("game:chord.l1.r1").own &&
               rig.panelRow("game:chord.l1.r1").origin == "Turned off here" &&
               rig.panelRow("global:chord.l1.r1").value == "Load state" &&
               rig.editor.forGame(kirby).chord(chord) == nullptr &&
               rig.editor.forGame(steamGame()).chord(chord) != nullptr,
           "Off is the game's own override: the chord is off for it alone, on under it");
    rig.editor.act(Button::A);
    expect(rig.current() == "Off" &&
               rig.onEveryTab() == std::vector<std::string>{"Off", "Remove override"},
           "the picker opens on Off, with Remove override apart from it");
    rig.choose("Remove override");
    expect(rig.editor.forGame(kirby).chord(chord) != nullptr &&
               !rig.panelRow("game:chord.l1.r1").own &&
               rig.panelRow("game:chord.l1.r1").value == "Load state",
           "removing the override gives the chord back");
    expect(!rig.editor.runItem("libretro:withChord"), "Libretro keeps no mapping");
}

void aChordIsHeardThenGivenAnOutput(const fs::path& dir) {
    Rig rig{dir};
    const library::Game game = romGame("rom:/r/Kirby.gba");
    rig.editor.openGame(game);
    rig.focus("button.start");
    rig.editor.act(Button::A);
    rig.toRow("game:withChord");
    rig.editor.act(Button::A);
    expect(rig.editor.capturing() && rig.page.state() == "listening" &&
               rig.page.prompt() == "Press a button to chord with Start for This game",
           "Chord listens for the button to make one with");

    rig.editor.capturePad({event(Button::Guide, true), event(Button::Guide, false)});
    expect(rig.editor.capturing() && rig.said.back().error &&
               rig.said.back().text.find("Guide") != std::string::npos,
           "a Guide chord is refused and the page keeps listening");

    expect(
        rig.shortcuts.addChord(input::Action::SaveState, input::PadChord{Button::Start, Button::R1})
            .empty(),
        "the shell takes Start + R1");
    rig.editor.capturePad({event(Button::R1, true), event(Button::R1, false)});
    expect(rig.editor.capturing() &&
               rig.said.back().text.find("already Save state") != std::string::npos,
           "a chord the shell binds is refused");

    rig.editor.capturePad({event(Button::L2, true)});
    expect(!rig.editor.capturing() && rig.page.state() == "picking" &&
               rig.page.picker().glyphs == std::vector<std::string>{"+", "LT"},
           "a free chord is heard and its outputs put up, headed by its glyphs");
    expect(rig.current() == "Quick settings" && rig.page.tabName() == "System functions" &&
               rig.page.picker().tabs.size() == 5 && reachable(rig.page) == onTabShown(rig.page),
           "a new chord opens on " OPENSU_DISPLAY_NAME
           "'s actions, its last tab, every tile reachable");
    rig.choose("Select + Start");
    const input::ButtonMap map = rig.editor.forGame(game);
    expect(map.chords().size() == 1 &&
               map.chords().front().chord == input::PadChord{Button::Start, Button::L2} &&
               map.chords().front().output ==
                   input::ChordOutput{input::PadOutput{Button::Select, Button::Start}},
           "the chord is the game's");
    expect(rig.page.state() == "panel" &&
               rig.panelRow("game:chord.start.l2").value == "Select + Start" &&
               rig.panelRow("game:chord.start.l2").glyphs == std::vector<std::string>{"+", "LT"} &&
               std::ranges::none_of(rig.page.items(),
                                    [](const ui::MappingItem& item) {
                                        return item.id.starts_with("chord.");
                                    }),
           "and has its row in Start's bindings, not on the strip");

    rig.toRow("game:chord.start.l2");
    rig.editor.act(Button::A);
    rig.choose("Load state");
    expect(rig.editor.forGame(game).chords().front().output ==
               input::ChordOutput{input::Action::LoadState},
           "a chord can perform an action instead");
    rig.editor.act(Button::A);
    expect(rig.current() == "Load state" &&
               rig.page.picker().choices.back().label == "Remove override",
           "the picker opens on what the chord does, with Remove override");
    rig.editor.act(Button::L1);
    expect(rig.page.picker().choices.back().label == "Remove override" &&
               reachable(rig.page) == onTabShown(rig.page) && rig.page.tabName() == "Mouse",
           "Remove is on every tab");
    rig.choose("Alt+F4");
    expect(rig.editor.forGame(game).chords().front().output ==
                   input::ChordOutput{input::Combo{input::keys::F4, false, false, true}} &&
               rig.panelRow("game:chord.start.l2").value == "Alt+F4 key",
           "a chord sends a key combination with Alt from Frequent shortcuts");
    expect(rig.onDisk().at(settings::Layer{Kind::Game, game.id})->chords().front().output ==
               input::ChordOutput{input::Combo{input::keys::F4, false, false, true}},
           "kept on disk with its Alt");
    rig.editor.act(Button::A);
    expect(rig.page.tabName() == "Frequent shortcuts" && rig.current() == "Alt+F4",
           "the picker opens on the tab of what the chord does");
    rig.choose("Remove override");
    expect(rig.editor.forGame(game).chords().empty(), "and can be removed");

    rig.toRow("game:withChord");
    rig.editor.act(Button::A);
    rig.editor.capturePad({event(Button::B, true), event(Button::B, false)});
    expect(!rig.editor.capturing() && rig.page.state() == "panel",
           "B alone stops listening, back to the bindings");
}

void aButtonsPanelMakesAndTurnsOffItsChords(const fs::path& dir) {
    Rig rig{dir};
    rig.editor.openEmulator("mgba", "mGBA");
    rig.focus("button.l2");
    rig.editor.act(Button::A);
    expect(rig.page.state() == "panel" && rig.page.panelRows().size() == 6 &&
               rig.headings() == std::vector<std::string>{"mGBA", "All games"},
           "a button with no chords has, at each level, its output and Chord");
    rig.editor.act(Button::Down);
    expect(rig.page.focusName() == "emulator:withChord", "Down reaches Chord");
    rig.editor.act(Button::Down);
    expect(rig.page.focusName() == "global:button.l2", "and Down again the next level, past its "
                                                       "heading");
    rig.editor.act(Button::Up);
    rig.editor.act(Button::A);
    expect(rig.editor.capturing() && rig.page.state() == "listening",
           "Chord listens for the other button");
    rig.editor.capturePad({event(Button::B, true), event(Button::B, false)});
    expect(!rig.editor.capturing() && rig.page.state() == "panel",
           "B alone stops listening, back to the bindings");
    rig.editor.act(Button::A);
    rig.editor.capturePad({event(Button::L2, true), event(Button::L2, false)});
    expect(rig.editor.capturing(), "the button itself is not its own partner");
    rig.editor.capturePad({event(Button::R1, true)});
    expect(!rig.editor.capturing() && rig.page.state() == "picking" &&
               rig.page.picker().glyphs == std::vector<std::string>{"LT", "RB"},
           "the next button pressed makes the chord, held on the button");
    rig.choose("Save state");
    expect(rig.page.state() == "panel" && rig.page.panelRows().size() == 7 &&
               rig.panelRow("emulator:chord.l2.r1").origin == "Set here" &&
               rig.panelRow("emulator:chord.l2.r1").own,
           "back in the bindings, the chord is listed and set for the emulator");
    const library::Game kirby = romGame("rom:/r/Kirby.gba");
    const input::PadChord chord{Button::L2, Button::R1};
    expect(rig.editor.forGame(kirby).chord(chord) != nullptr, "the emulator's games have it");
    rig.editor.close();

    rig.editor.openGame(kirby);
    rig.focus("button.r1");
    rig.editor.act(Button::A);
    expect(!rig.panelRow("game:chord.l2.r1").own &&
               rig.panelRow("game:chord.l2.r1").origin == "From mGBA",
           "the partner lists the chord too, inherited at the game");
    expect(rig.editor.runItem("game:chord.l2.r1") && rig.page.state() == "picking",
           "the probe picks a row of the bindings");
    rig.choose("Off");
    expect(rig.panelRow("game:chord.l2.r1").value == "Off" &&
               rig.panelRow("game:chord.l2.r1").origin == "Turned off here" &&
               rig.page.state() == "panel",
           "Off on an inherited chord turns it off at this level, and says so");
    expect(rig.editor.forGame(kirby).chord(chord) == nullptr &&
               rig.editor.forGame(romGame("rom:/r/Metroid.gba")).chord(chord) != nullptr,
           "off for the game alone, on for the emulator's others");
    expect(rig.editor.runItem("game:withChord") && rig.editor.capturing(), "the probe picks Chord");
    rig.editor.capturePad({event(Button::B, true), event(Button::B, false)});
    rig.editor.act(Button::B);
    expect(rig.page.state() == "board" && rig.page.focusName() == "button.r1",
           "B leaves the bindings for the board");
}

void steamInputRefusesTheMapping(const fs::path& dir) {
    Rig rig{dir};
    const library::Game game = steamGame();
    rig.editor.openGame(game);
    expect(rig.row("steam").value == "Off (every game)" &&
               rig.page.note().find("Steam may read the pad itself") != std::string::npos,
           "a Steam game's page says Steam may read the pad");
    rig.focus("button.a");
    rig.editor.act(Button::A);
    rig.choose("B");
    expect(rig.editor.forGame(game).output(Button::A) ==
               input::ButtonOutput{input::PadOutput{Button::B}},
           "with Steam Input off the game is mapped");

    rig.focus("steam");
    rig.editor.act(Button::A);
    expect(rig.page.picker().label == "Steam Input" && rig.page.picker().choices.size() == 3 &&
               rig.current() == "As every game (Off)",
           "Steam Input puts up its three settings, on the one in force");
    rig.choose("On");
    expect(rig.row("steam").value == "On" && rig.onDisk().steamInputOf(game.id) == true,
           "Steam Input is turned on for the game and kept");
    expect(rig.editor.forGame(game).empty(), "and no mapping applies to it");
    expect(rig.page.note() ==
               "Steam Input has this game, so no mapping applies. " OPENSU_DISPLAY_NAME
               "'s chords still work",
           "the page says why");

    const std::size_t before = rig.said.size();
    rig.focus("button.b");
    rig.editor.act(Button::A);
    expect(rig.page.state() == "board" && rig.said.size() == before + 1 && rig.said.back().error &&
               rig.said.back().text.find("Steam Input has this game's controls") !=
                   std::string::npos,
           "a button row is refused, saying why");
    expect(rig.page.panelRows().empty() && !rig.editor.runItem("game:withChord"),
           "and the bindings panel is empty, so no chord is added");

    rig.focus("steam");
    rig.editor.act(Button::A);
    rig.choose("Off");
    expect(rig.editor.forGame(game).output(Button::A) ==
               input::ButtonOutput{input::PadOutput{Button::B}},
           "turned off, the kept mapping applies again");
}

void settingsControlsHoldsTheOtherScopes(const fs::path& dir) {
    Rig rig{dir};
    const std::vector<ui::SettingsRow> rows = rig.editor.settingsRows();
    expect(rows.size() == 3 && rows[0].id == "mapping.global" && rows[0].value == "None" &&
               rows[1].id == "mapping.emulators" && rows[1].kind == ui::RowKind::Page &&
               rows[1].value == "2" && rows[2].id == "mapping.steamInput",
           "the global mapping, the page of emulators' and the Steam Input switch");
    expect(app::MappingEditor::owns("mapping.emulators") &&
               app::MappingEditor::owns("mapping.emulator.mgba") &&
               !app::MappingEditor::owns("ui.scale"),
           "the editor owns its rows");
    expect(!rig.editor.settingsPage("mapping.global"), "only the emulators' row opens a page");
    const ui::SettingsCategory page =
        test::need(rig.editor.settingsPage("mapping.emulators"), "the emulators' page");
    expect(page.rows.size() == 2 && page.rows[0].id == "mapping.emulator.pcsx2" &&
               page.rows[1].id == "mapping.emulator.mgba" &&
               page.rows[1].kind == ui::RowKind::Action && page.rows[1].value == "None",
           "the page lists one row per emulator");

    rig.editor.runSetting("mapping.emulator.mgba", 1);
    expect(!rig.editor.active(), "Left and Right do nothing on an emulator's row");
    rig.editor.runSetting("mapping.emulator.mgba", 0);
    expect(rig.editor.active() && rig.page.title() == "Controls · mGBA" &&
               rig.page.items().front().id == "button.a",
           "A opens its mapping, which has no Steam Input switch");
    rig.editor.close();

    rig.editor.runSetting("mapping.global", 0);
    expect(rig.page.title() == "Button mapping", "the global mapping opens");
    rig.focus("button.b");
    rig.editor.act(Button::A);
    rig.choose("A");
    rig.editor.close();
    expect(rig.editor.settingsRows()[0].value == "Custom" &&
               rig.editor.forGame(steamGame()).output(Button::B) ==
                   input::ButtonOutput{input::PadOutput{Button::A}},
           "it applies to every game");

    const library::Game kirby = romGame("rom:/r/Kirby.gba");
    rig.playing = &kirby;
    expect(rig.editor.settingsRows()[0].note.starts_with(kirby.title),
           "in a game the row names the game");
    rig.editor.runSetting("mapping.global", 0);
    rig.focus("button.a");
    rig.editor.act(Button::A);
    expect(rig.page.title() == "Controls · " + kirby.title && rig.headings().size() == 4 &&
               rig.headings().front() == "This game" && rig.headings().back() == "All games",
           "in a game the row opens over the game's levels");
    rig.editor.close();
    rig.playing = nullptr;

    rig.editor.runSetting("mapping.steamInput", 0);
    expect(rig.onDisk().steamInputGlobal() && rig.editor.forGame(steamGame()).empty() &&
               rig.editor.forGame(romGame("rom:/r/Kirby.gba")).empty(),
           "Steam Input on for every game drops every mapping");
}

void guideChordsAreSetOnTheSameCard(const fs::path& dir) {
    Rig rig{dir};
    rig.editor.runSetting("mapping.guideChords", 0);
    expect(rig.editor.active() && rig.page.title() == "Global chords" &&
               rig.page.focusName() == "button.a",
           "Global chords open on the mapping card");
    expect(rig.row("hold").value == "Guide" && rig.row("button.a").value == "Quick settings" &&
               rig.row("button.a").changed && rig.row("button.x").value == "Keyboard" &&
               rig.row("button.y").value == "Guide to the game" &&
               rig.row("button.b").value == "Nothing" && !rig.row("button.b").changed,
           "each chip says what Guide and its button do");
    expect(reachable(rig.page) == rig.page.items().size(), "focus reaches every item");

    rig.focus("button.b");
    rig.editor.act(Button::A);
    expect(rig.page.state() == "picking" &&
               rig.page.picker().glyphs ==
                   std::vector<std::string>{std::string{input::glyphOf(Button::Guide)}, "B"} &&
               rig.page.picker().tabs ==
                   std::vector<std::string>{"Controller buttons", "Keyboard keys",
                                            "Frequent shortcuts", "Mouse", "System functions"} &&
               rig.current() == "Quick settings" && !rig.page.picker().inForce,
           "A puts up all a game's chord can do, on System functions, none marked in force");
    rig.choose("Wi-Fi and Bluetooth");
    expect(rig.shortcuts.actionFor(input::PadChord{Button::Guide, Button::B}) ==
                   input::Action::Devices &&
               rig.row("button.b").value == "Wi-Fi and Bluetooth" && rig.chordChanges == 1,
           "Guide + B opens them, kept as the shell's chord and the pads told");
    expect(settings::Store{dir / "settings.json"}.load().shortcuts.pads.at(
               input::Action::Devices) == std::vector<input::PadChord>{{Button::Guide, Button::B}},
           "in the settings file, as before");

    rig.focus("button.a");
    rig.editor.act(Button::A);
    expect(rig.current() == "Quick settings" && rig.page.picker().inForce &&
               rig.page.picker().choices.back().label == "Remove",
           "a chord's picker opens on what it does, marked, with Remove");
    rig.chooseAction("Home");
    expect(rig.shortcuts.actionFor(input::PadChord{Button::Guide, Button::A}) ==
                   input::Action::Home &&
               rig.shortcuts.chordsOf(input::Action::QuickMenu).empty(),
           "a chord given another action leaves the one it had");
    rig.editor.act(Button::A);
    rig.choose("Remove");
    expect(!rig.shortcuts.actionFor(input::PadChord{Button::Guide, Button::A}) &&
               rig.row("button.a").value == "Nothing",
           "and Remove frees it");

    rig.focus("hold");
    rig.editor.act(Button::A);
    expect(rig.page.picker().label == "Hold" && rig.current() == rig.page.picker().choices[0].label,
           "Hold puts up the buttons to hold, on Guide");
    rig.choose("L2");
    expect(rig.row("hold").value == "L2" && rig.row("button.l2").value == "Held" &&
               rig.row("button.up").value == "Nothing",
           "the board then shows the chords held on L2");
    rig.focus("button.r1");
    rig.editor.act(Button::A);
    rig.chooseAction("Mute");
    expect(rig.shortcuts.actionFor(input::PadChord{Button::L2, Button::R1}) ==
               input::Action::VolumeMute,
           "a chord on any button is named from the board");
    rig.focus("hold");
    rig.editor.act(Button::A);
    rig.choose("Guide");
    expect(rig.row("chord.l2.r1").value == "Mute", "a chord on another button is on the strip");

    const input::PadChord guideDown{Button::Guide, Button::Down};
    const auto sent = [&]() -> std::optional<input::ChordOutput> {
        const input::ButtonMap map = rig.editor.forGame(romGame("rom:/r/Kirby.gba"));
        const input::ChordOutput* output = map.chord(guideDown);
        return output != nullptr ? std::optional{*output} : std::nullopt;
    };
    rig.focus("button.down");
    rig.editor.act(Button::A);
    rig.choose("Esc");
    expect(rig.row("button.down").value == "Esc key" && rig.row("button.down").changed &&
               sent() == input::ChordOutput{input::Combo{input::keys::Escape}},
           "Guide + Down sends a key to every game");
    rig.editor.act(Button::A);
    expect(rig.current() == "Esc" && rig.page.picker().inForce, "and its picker opens on that key");
    rig.chooseAction("Mute");
    expect(rig.row("button.down").value == "Mute" && !sent() &&
               rig.shortcuts.actionFor(guideDown) == input::Action::VolumeMute,
           "given an action, it sends nothing more");
    rig.editor.act(Button::A);
    rig.choose("Esc");
    expect(!rig.shortcuts.actionFor(guideDown) && sent().has_value(),
           "and given the key again, the shell's action goes");
    rig.editor.act(Button::A);
    rig.choose("Remove");
    expect(rig.row("button.down").value == "Nothing" && !sent(), "Remove clears it");

    rig.focus("add");
    rig.editor.act(Button::A);
    rig.editor.capturePad({event(Button::Guide, true), event(Button::L3, true)});
    expect(rig.page.state() == "picking" && rig.page.picker().tabs.size() > 1,
           "Add chord hears Guide chords too");
    rig.chooseAction("Close game");
    expect(rig.shortcuts.actionFor(input::PadChord{Button::Guide, Button::L3}) ==
               input::Action::CloseGame,
           "and gives them an action");

    rig.focus("reset");
    rig.editor.act(Button::A);
    expect(rig.shortcuts.overrides().pads.empty() &&
               rig.row("button.a").value == "Quick settings" &&
               std::ranges::none_of(rig.page.items(),
                                    [](const ui::MappingItem& item) {
                                        return item.id == "reset";
                                    }),
           "Restore defaults puts the shipped ones back");

    rig.focus("chordButton");
    rig.editor.act(Button::A);
    expect(rig.page.picker().label == "Chord button" && rig.current() == "Guide",
           "Chord button puts up the buttons the global chords may start from, on Guide");
    rig.choose("Start");
    expect(rig.shortcuts.chordButton() == Button::Start &&
               rig.row("chordButton").value == "Start" && rig.row("hold").value == "Start" &&
               rig.row("button.a").value == "Quick settings" &&
               settings::Store{dir / "settings.json"}.load().shortcuts.chordButton == Button::Start,
           "picking Start moves the global chords there, kept in the settings file");
    expect(std::ranges::none_of(rig.page.items(),
                                [](const ui::MappingItem& item) {
                                    return item.id == "gesture.holdGuide" ||
                                           item.id == "gesture.doubleTapQuickMenu";
                                }) &&
               rig.row("gesture.doubleTapGuide").value == "Now playing",
           "a pad with no quick settings button offers Guide's double tap alone");
}

void anAllysGesturesAreSetThere(const fs::path& dir) {
    Rig rig{dir, gamepad::allyBackButtons, Button::QuickMenu};
    rig.editor.runSetting("mapping.guideChords", 0);
    expect(rig.row("chordButton").value == "Quick settings" &&
               rig.row("hold").value == "Quick settings" &&
               rig.row("button.right").value == "Swap screens" &&
               rig.row("chord.guide.right").value == "Swap screens",
           "an Ally's chords start from quick settings");
    expect(rig.row("gesture.holdGuide").value == "Swap screens" &&
               rig.row("gesture.doubleTapGuide").value == "Now playing" &&
               rig.row("gesture.doubleTapQuickMenu").value == "Screen off",
           "and its gestures are on the strip");
    expect(reachable(rig.page) == rig.page.items().size(), "focus reaches every item");
    rig.focus("gesture.holdGuide");
    rig.editor.act(Button::A);
    expect(rig.current() == "Swap screens" && rig.page.picker().inForce,
           "A puts up the actions, on the one it has");
    rig.choose("Screenshot");
    rig.focus("gesture.doubleTapGuide");
    rig.editor.act(Button::A);
    rig.choose("Nothing");
    const auto kept = settings::Store{dir / "settings.json", Button::QuickMenu}.load().shortcuts;
    expect(rig.row("gesture.holdGuide").value == "Screenshot" &&
               rig.row("gesture.doubleTapGuide").value == "Nothing" &&
               kept.gestures == rig.shortcuts.overrides().gestures && kept.gestures.size() == 2,
           "a pick is kept in the settings file, nothing among them");
    rig.focus("reset");
    rig.editor.act(Button::A);
    expect(rig.shortcuts.overrides().gestures.empty(), "Restore defaults puts them back");
    rig.focus("chordButton");
    rig.editor.act(Button::A);
    expect(rig.current() == "Quick settings", "the chord button's picker has quick settings");
    rig.editor.act(Button::B);
    rig.focus("hold");
    rig.editor.act(Button::A);
    expect(rig.current() == "Quick settings", "and so has Hold's");
}

void anAllyNamesItsTwoBackButtons(const fs::path& dir) {
    Rig rig{dir, gamepad::allyBackButtons};
    rig.editor.openGlobal();
    const auto listed = [&rig](std::string_view id) {
        return std::ranges::any_of(rig.page.items(), [id](const ui::MappingItem& item) {
            return item.id == id;
        });
    };
    expect(listed("button.l4") && listed("button.r4") && !listed("button.l5") &&
               !listed("button.r5"),
           "an Ally's card lists its two back buttons and not L5 or R5");
    expect(rig.row("button.l4").label == "M2" && rig.row("button.r4").label == "M1" &&
               rig.row("button.r4").glyphs == std::vector<std::string>{"M1"},
           "named as ASUS names them, M2 on the left and M1 on the right");
    expect(rig.row("button.r4").value == "M1", "and unmapped, it sends itself, M1");

    rig.focus("button.r4");
    rig.editor.act(Button::A);
    rig.toRow("global:withChord");
    rig.editor.act(Button::A);
    rig.editor.capturePad({event(Button::A, true)});
    expect(rig.page.state() == "picking" &&
               rig.page.picker().glyphs == std::vector<std::string>{"M1", "A"},
           "a chord held on M1 is headed M1");
    rig.choose("B");
    expect(rig.panelRow("global:chord.r4.a").label == "M1 + A" &&
               rig.panelRow("global:chord.r4.a").glyphs == std::vector<std::string>{"M1", "A"},
           "and its row is M1 + A");

    rig.editor.close();
    rig.editor.runSetting("mapping.guideChords", 0);
    rig.focus("hold");
    rig.editor.act(Button::A);
    expect(std::ranges::any_of(rig.page.picker().choices,
                               [](const ui::MappingChoice& tile) {
                                   return tile.label == "M1" &&
                                          tile.glyphs == std::vector<std::string>{"M1"};
                               }) &&
               std::ranges::none_of(rig.page.picker().choices,
                                    [](const ui::MappingChoice& tile) {
                                        return tile.label == "R4" || tile.label == "L4";
                                    }),
           "Hold offers M1 and M2, not R4 and L4");
    rig.choose("M1");
    expect(rig.row("hold").value == "M1", "the Hold row says M1");
    rig.focus("button.a");
    rig.editor.act(Button::A);
    expect(rig.page.picker().glyphs == std::vector<std::string>{"M1", "A"},
           "a Guide chord held on M1 is headed M1");
    rig.chooseAction("Mute");
    expect(rig.said.back().text == "Mute: M1 + A added", "and is told as M1 + A");
    rig.focus("hold");
    rig.editor.act(Button::A);
    rig.choose("Guide");
    expect(rig.row("chord.r4.a").label == "M1 + A", "on Guide's board it is M1 + A");
}

void theLeftStickIsTheMouse(const fs::path& dir) {
    Rig rig{dir};
    const library::Game game = romGame("rom:/r/Kirby.gba");
    rig.editor.openGame(game);
    rig.focus("button.l3");
    rig.editor.act(Button::A);
    expect(rig.panelRow("game:stick.left").origin == "Default" &&
               rig.panelRow("game:stick.left").value == "Left stick" &&
               !rig.panelRow("game:stick.left").changed,
           "L3's bindings have the left stick, itself by default");
    rig.toRow("global:stick.left");
    rig.editor.act(Button::A);
    expect(rig.page.picker().glyphs == std::vector<std::string>{"LS"} &&
               rig.current() == "The stick itself" &&
               rig.page.picker().choices.size() == input::mouseSpeeds.size() + 1,
           "A on it offers the stick itself and the mouse at each speed");
    rig.choose("Mouse, 150%");
    expect(rig.panelRow("global:stick.left").own &&
               rig.panelRow("game:stick.left").value == "Mouse, 150%" &&
               rig.panelRow("game:stick.left").origin == "From All games",
           "set for every game, the game has it from there");
    expect(rig.row("button.l3").value == "Mouse, 150%" && rig.row("button.l3").changed &&
               rig.row("button.l3").source ==
                   "L3 sends itself · Left stick moves the mouse, set for All games",
           "and L3's chip says so");
    expect(rig.editor.forGame(game).stickMice() ==
               std::map<gamepad::Stick, input::StickMouse>{
                   {gamepad::Stick::Left, input::StickMouse{150}}},
           "a game plays with it");

    expect(rig.editor.runItem("game:stick.left"), "the game's own stick can be set by its id");
    rig.choose("The stick itself");
    const input::MappingScopes saved = rig.onDisk();
    const input::ButtonMap* own = saved.at(settings::Layer{Kind::Game, game.id});
    expect(own != nullptr && own->sticks().size() == 1 && !own->stick(gamepad::Stick::Left) &&
               rig.editor.forGame(game).stickMice().empty() && !rig.row("button.l3").changed,
           "the game takes its stick back, and keeps that on disk");
    expect(rig.editor.runItem("game:stick.left"), "its picker again");
    rig.choose("Remove override");
    expect(rig.row("button.l3").value == "Mouse, 150%", "without its own, every game's applies");

    rig.focus("button.r1");
    rig.editor.act(Button::A);
    rig.choose("Left click");
    expect(
        rig.row("button.r1").value == "Left click" &&
            rig.row("button.r1").source.starts_with("R1 presses the mouse's left button, set for "),
        "R1 can press the mouse's left button");
    expect(rig.editor.forGame(game).clicks() ==
               std::map<Button, input::MouseButton>{{Button::R1, input::MouseButton::Left}},
           "in the game");
}

void thePresetMakesAMouseGame(const fs::path& dir) {
    Rig rig{dir};
    const library::Game game = romGame("rom:/r/Kirby.gba");
    rig.editor.openGame(game);
    expect(rig.editor.runItem("mousePreset"), "the card offers the mouse game preset");
    expect(rig.row("button.l3").value == "Mouse, 100%" &&
               rig.row("button.r1").value == "Left click" &&
               rig.row("button.l1").value == "Right click",
           "the left stick is the mouse, R1 clicks and L1 right-clicks");
    expect(std::ranges::none_of(rig.page.items(),
                                [](const ui::MappingItem& item) {
                                    return item.id == "mousePreset";
                                }),
           "and the preset, in force, is not offered again");
    const input::MappingScopes saved = rig.onDisk();
    expect(saved.maps().size() == 1 && saved.at(settings::Layer{Kind::Game, game.id}) != nullptr &&
               *saved.at(settings::Layer{Kind::Game, game.id}) == input::mouseGamePreset(),
           "kept for the game alone");
}

void aHostsGameHasItsMouse(const fs::path& dir) {
    Rig rig{dir};
    rig.mouse = false;
    library::Game game = romGame("rom:/r/Kirby.gba");
    const auto says = [&rig, &game] {
        rig.editor.openGame(game);
        expect(rig.editor.runItem("button.r1") && rig.editor.runItem("game:button.r1"),
               "R1 is on the page");
        rig.choose("Left click");
        const bool caveat =
            rig.row("button.r1").source.find("cannot be moved") != std::string::npos;
        rig.editor.close();
        return caveat;
    };
    expect(says(), "where no game's mouse can be moved, the page says a click stays a button");
    game.source = library::Source::Remote;
    expect(!says(), "but a host's game takes its mouse with its other controls");
}

void aPressWorksThePage(const fs::path& dir) {
    Rig rig{dir};
    const ui::Rect frame{0.0f, 0.0f, 1280.0f, 800.0f};
    const float dp = 1.5f;
    const auto press = [&rig, &frame, dp](const ui::Rect& on) {
        rig.editor.follow(rig.page.press(gpu2d::Point{on.centreX(), on.centreY()}, frame, dp));
    };
    const auto itemAt = [&rig](std::string_view id) {
        const auto& items = rig.page.items();
        return static_cast<std::size_t>(std::ranges::find(items, id, &ui::MappingItem::id) -
                                        items.begin());
    };
    const library::Game game = romGame("rom:/r/Kirby.gba");
    rig.editor.openGame(game);
    press(rig.page.layout(frame, dp).slots[itemAt("button.y")].chip);
    expect(rig.page.focusName() == "button.y" && rig.page.panelRows().at(1).id == "game:button.y",
           "a press on Y shows Y's bindings");
    press(rig.page.layout(frame, dp).panel.value().rows.at(1));
    expect(rig.page.mode() == ui::MappingMode::Picking, "a press on a binding opens its picker");
    const std::vector<ui::MappingChoice>& choices = rig.page.picker().choices;
    const auto lt = static_cast<std::size_t>(
        std::ranges::find(choices, "LT", &ui::MappingChoice::label) - choices.begin());
    press(rig.page.layout(frame, dp).popover.value().tiles.at(lt < choices.size() ? lt : 0));
    expect(rig.page.mode() == ui::MappingMode::Panel && !rig.editor.forGame(game).empty(),
           "a press on a tile picks it");
    rig.editor.follow(rig.page.press(gpu2d::Point{1.0f, 1.0f}, frame, dp));
    expect(!rig.page.isOpen(), "and a press beside the card closes it");
}

void mouseModeIsForTheGamePlayed(const fs::path& dir) {
    Rig rig{dir};
    std::optional<bool> on;
    std::vector<std::string> said;
    app::MappingEditor editor{
        rig.page,
        settings::MappingStore{rig.file},
        rig.sounds,
        rig.shortcuts,
        rig.shellChords,
        app::MappingEditor::Hooks{.say =
                                      [&said](const std::string& text, bool) {
                                          said.push_back(text);
                                      },
                                  .changed =
                                      [] {
                                      },
                                  .emulators =
                                      [] {
                                          return std::vector<app::MappingEditor::Emulator>{};
                                      },
                                  .levelName =
                                      [](const settings::Layer& level) {
                                          return level.id;
                                      },
                                  .mouseMode =
                                      [&on] {
                                          return on;
                                      },
                                  .setMouseMode =
                                      [&on](bool chosen) {
                                          on = chosen;
                                      }}};
    const std::string row = editor.settingsRows().back().id;
    expect(row == "mapping.mouseMode" && app::MappingEditor::owns(row),
           "Settings has a mouse mode row");
    editor.runSetting(row, 0);
    expect(!on && said.size() == 1, "with no game it says to start one");
    on = false;
    editor.runSetting(row, 0);
    expect(on == true, "in a game it turns on");
    editor.runSetting(row, 0);
    expect(on == false, "and off");
}

void m1AimsWithTheGyro(const fs::path& dir) {
    Rig rig{dir, gamepad::allyBackButtons};
    const library::Game game = romGame("rom:/r/Kirby.gba");
    rig.editor.openGlobal();
    expect(std::ranges::none_of(rig.page.items(),
                                [](const ui::MappingItem& item) {
                                    return item.id == "gyro";
                                }),
           "with no button aiming there is no gyro speed");
    rig.focus("button.r4");
    rig.editor.act(Button::A);
    rig.choose("Gyro as mouse while held");
    expect(rig.row("button.r4").value == "Gyro mouse, 100%" && rig.row("button.r4").changed &&
               rig.row("button.r4").source ==
                   "M1 moves the mouse with the gyro while held, set for All games",
           "M1 aims with the gyro for every game, at 100%");
    expect(rig.row("gyro").value == "100%" && rig.row("gyro").label == "Gyro mouse speed",
           "and the gyro speed shows beside it");
    expect(rig.editor.forGame(game).gyroMice() ==
               std::map<Button, input::GyroMouse>{{Button::R4, input::GyroMouse{100}}},
           "a game plays with it");

    rig.focus("gyro");
    rig.editor.act(Button::A);
    expect(rig.page.state() == "picking" && rig.current() == "100%" &&
               rig.page.picker().choices.size() == input::mouseSpeeds.size(),
           "A on the speed puts up the speeds, on the one in force");
    rig.choose("150%");
    expect(rig.row("gyro").value == "150%" && rig.row("button.r4").value == "Gyro mouse, 150%",
           "the speed is kept with the button");
    const input::MappingScopes saved = rig.onDisk();
    const input::ButtonMap* kept = saved.at(settings::Layer{});
    expect(kept != nullptr &&
               kept->output(Button::R4) == input::ButtonOutput{input::GyroMouse{150}},
           "and on disk");

    expect(rig.editor.runItem("button.r4") && rig.panelRow("global:gyro").value == "150%",
           "the speed is among the button's own bindings");
    expect(rig.editor.runItem("global:gyro") && rig.page.state() == "picking" &&
               rig.current() == "150%",
           "and is picked from there");
    rig.choose("200%");
    expect(rig.row("button.r4").value == "Gyro mouse, 200%", "for that level");
    static_cast<void>(rig.editor.runItem("global:gyro"));
    rig.choose("150%");
    rig.editor.act(Button::B);

    rig.focus("button.l4");
    rig.editor.act(Button::A);
    rig.choose("Gyro as mouse while held");
    expect(rig.row("button.l4").value == "Gyro mouse, 150%",
           "a second aiming button takes the speed in force");

    rig.gyro = false;
    rig.editor.close();
    rig.editor.openGame(game);
    expect(
        rig.row("button.r4")
                .source.ends_with(" · no controller connected has a gyro, so it moves nothing") &&
            rig.row("gyro").source.ends_with("so it moves nothing"),
        "without a gyro connected, the page says it moves nothing");
    rig.focus("gyro");
    rig.editor.act(Button::A);
    rig.choose("50%");
    const input::MappingScopes savedForGame = rig.onDisk();
    const input::ButtonMap* own = savedForGame.at(settings::Layer{Kind::Game, game.id});
    expect(own != nullptr &&
               own->gyroMice() ==
                   std::map<Button, input::GyroMouse>{{Button::L4, input::GyroMouse{50}},
                                                      {Button::R4, input::GyroMouse{50}}} &&
               rig.editor.forGame(romGame("rom:/r/Other.gba")).gyroMice().at(Button::R4) ==
                   input::GyroMouse{150},
           "a game's own speed is set at its level, every game keeping theirs");
    rig.focus("button.r4");
    rig.editor.act(Button::A);
    rig.editor.act(Button::A);
    expect(rig.current() == "Gyro as mouse while held" && rig.page.tabName() == "Mouse",
           "M1's picker opens on the gyro mouse it sends");
    rig.choose("Remove override");
    expect(rig.row("button.r4").value == "Gyro mouse, 150%",
           "Remove gives the game the button as every game has it");
}

} // namespace

int main() try {
    try {
        const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "mapping_editor"};
        aGameGetsItsOwnMapping(scratch.path() / "game");
        anEmulatorsMappingIsSharedAndCopied(scratch.path() / "emulator");
        eachLevelIsSetFromThePanel(scratch.path() / "levels");
        aChordIsHeardThenGivenAnOutput(scratch.path() / "chord");
        aButtonsPanelMakesAndTurnsOffItsChords(scratch.path() / "panel");
        steamInputRefusesTheMapping(scratch.path() / "steam");
        settingsControlsHoldsTheOtherScopes(scratch.path() / "settings");
        anAllyNamesItsTwoBackButtons(scratch.path() / "ally");
        theLeftStickIsTheMouse(scratch.path() / "stick");
        thePresetMakesAMouseGame(scratch.path() / "preset");
        aHostsGameHasItsMouse(scratch.path() / "hosts-mouse");
        aPressWorksThePage(scratch.path() / "press");
        mouseModeIsForTheGamePlayed(scratch.path() / "mode");
        m1AimsWithTheGyro(scratch.path() / "gyro");
        guideChordsAreSetOnTheSameCard(scratch.path() / "guide");
        anAllysGesturesAreSetThere(scratch.path() / "gestures");
        std::printf("mapping_editor: all checks passed\n");
        return 0;
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
} catch (...) {
    return opensu::test::escaped();
}
