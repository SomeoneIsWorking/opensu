// The pad's keyboard over a game: what the wheel and the grid type goes to the game, which keeps
// the text, and is echoed on the preview line; Delete, the caret and Start are the game's
// Backspace, arrows and Return; it closes with Start, with B on an empty line, when a screen opens
// over it and when the game ends. Its settings open and close over a field or a game with the text
// kept.
#include <cstdio>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "gpu2d/ui/layout.hpp"
#include "gpu2d/ui/screen.hpp"
#include "gpu2d/ui/widgets.hpp"

#include "keyboard_pad.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using gamepad::Button;
using test::expect;

class FakeTyping final : public app::GameTyping {
  public:
    bool type(std::string_view text) override {
        sent.push_back(std::string{text});
        return true;
    }
    void erase() override {
        sent.emplace_back("<erase>");
    }
    void enter() override {
        sent.emplace_back("<enter>");
    }
    void caret(bool left) override {
        sent.emplace_back(left ? "<left>" : "<right>");
    }

    std::vector<std::string> sent;
};

class CoverPage final : public gpu2d::ui::Screen {
  public:
    CoverPage() : Screen{"cover", "Cover"} {
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget>
    build(const gpu2d::ui::Theme& /*theme*/) override {
        return std::make_unique<gpu2d::ui::Column>();
    }
};

class FieldPage final : public gpu2d::ui::Screen {
  public:
    FieldPage() : Screen{"field", "Field"} {
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget>
    build(const gpu2d::ui::Theme& /*theme*/) override {
        auto column = std::make_unique<gpu2d::ui::Column>();
        column->add<gpu2d::ui::TextField>("field", "Field", "", [](const std::string&) {
        });
        return column;
    }
    [[nodiscard]] std::string initialFocus() const override {
        return "field";
    }
};

/// Search's shape: a field over a result.
class SearchPage final : public gpu2d::ui::Screen {
  public:
    explicit SearchPage(int& picked) : Screen{"search", "Search"}, picked_{picked} {
    }
    [[nodiscard]] std::unique_ptr<gpu2d::ui::Widget>
    build(const gpu2d::ui::Theme& /*theme*/) override {
        auto column = std::make_unique<gpu2d::ui::Column>();
        column->add<gpu2d::ui::TextField>("field", "Search", text, [this](const std::string& now) {
            text = now;
        });
        column->add<gpu2d::ui::Button>("result", "Result", [this] {
            ++picked_;
        });
        return column;
    }
    [[nodiscard]] std::string initialFocus() const override {
        return "field";
    }

    std::string text;

  private:
    int& picked_;
};

struct Rig {
    test::InterfaceRig ui;
    ui::OnScreenKeyboard keyboard;
    audio::SdlSoundPlayer sounds;
    input::LastDevice device;
    app::KeyboardPad pad{keyboard, ui.navigator, device, sounds};
    FakeTyping game;
};

std::string previewOf(const Rig& rig) {
    return rig.keyboard.preview().value_or("<none>");
}

void theWheelTypesIntoTheGame() {
    Rig rig;
    rig.pad.openOverGame(rig.game);
    expect(rig.pad.isOpen() && rig.pad.overGame() && previewOf(rig).empty(),
           "it opens over the game with an empty preview line");
    rig.pad.stick(ui::Direction::Up, true);
    rig.pad.act(Button::A);
    const std::string typed(1, ui::daisyCharacter(ui::DaisySet::Letters, 0, ui::DaisyFace::A));
    expect(rig.game.sent == std::vector<std::string>{typed} && previewOf(rig) == typed,
           "a petal's character goes to the game and shows on the preview line");
    rig.pad.stick(ui::Direction::Up, false);
    rig.pad.act(Button::Y);
    rig.pad.act(Button::L1);
    expect(rig.game.sent.size() == 3 && rig.game.sent[1] == " " && rig.game.sent[2] == "<erase>" &&
               previewOf(rig) == typed,
           "Y is a space and LB the game's Backspace, the preview following");
    rig.pad.act(Button::Left);
    rig.pad.act(Button::Select);
    rig.pad.act(Button::A);
    expect(rig.game.sent.back() == "<left>" && rig.game.sent.size() == 4,
           "the d-pad moves the game's caret; Clear and Paste have nothing to act on");
    rig.pad.follow(true);
    expect(rig.pad.isOpen(), "a frame over the running game keeps it up");
    rig.pad.act(Button::Start);
    expect(rig.game.sent.back() == "<enter>" && !rig.pad.isOpen() && !rig.pad.overGame() &&
               !rig.keyboard.preview(),
           "Start is the game's Return and closes it");
}

void theGridClosesOnAnEmptyLine() {
    Rig rig;
    rig.keyboard.setStyle(input::KeyboardStyle::Regular);
    rig.pad.openOverGame(rig.game);
    rig.pad.act(Button::A);
    expect(rig.game.sent == std::vector<std::string>{"1"} && previewOf(rig) == "1",
           "the grid's first key types into the game");
    rig.pad.act(Button::B);
    expect(rig.game.sent.back() == "<erase>" && previewOf(rig).empty() && rig.pad.isOpen(),
           "B deletes what it typed");
    rig.pad.act(Button::B);
    expect(!rig.pad.isOpen() && rig.game.sent.size() == 2, "B on an empty line closes it");
}

void itClosesWhenAScreenOpensOrTheGameEnds() {
    Rig rig;
    rig.pad.openOverGame(rig.game);
    rig.ui.navigator.push(std::make_unique<CoverPage>());
    rig.pad.follow(true);
    expect(!rig.pad.isOpen(), "a screen over it, the Guide menu, takes the buttons back");
    rig.ui.navigator.clear();
    rig.ui.frame(1.0);
    rig.pad.openOverGame(rig.game);
    rig.pad.follow(false);
    expect(!rig.pad.isOpen() && !rig.pad.overGame(), "a game that ends takes it down");
}

void bOnAFieldTellsWhoAsked() {
    Rig rig;
    int dismissed = 0;
    rig.pad.onDismissed([&dismissed] {
        ++dismissed;
    });
    rig.ui.navigator.push(std::make_unique<FieldPage>());
    rig.ui.frame();
    rig.pad.open();
    rig.pad.act(Button::B);
    expect(!rig.pad.isOpen() && dismissed == 1, "B closes the wheel and says it was dismissed");
    rig.pad.open();
    rig.pad.act(Button::Start);
    expect(!rig.pad.isOpen() && dismissed == 1, "Done is no dismissal");
    rig.pad.openOverGame(rig.game);
    rig.pad.act(Button::B);
    expect(!rig.pad.isOpen() && dismissed == 1, "nor is B over a game");
}

void aKeyboardTypesWithoutOne() {
    Rig rig;
    rig.ui.navigator.push(std::make_unique<FieldPage>());
    rig.ui.frame();
    rig.device.noteKey();
    rig.pad.open();
    expect(!rig.pad.isOpen() && rig.ui.navigator.editing(),
           "with a keyboard in use a field is edited and no on-screen keyboard shows");
    rig.ui.navigator.edit(false);
    rig.ui.frame();
    rig.device.notePad({.button = Button::A, .pressed = true});
    rig.pad.open();
    expect(rig.pad.isOpen(), "a pad's A opens the wheel");
    rig.device.noteKey();
    rig.pad.follow(false);
    expect(!rig.pad.isOpen() && rig.ui.navigator.editing(),
           "a key put to use takes the wheel away and the field stays edited");
}

void theWheelSharesItsScreen() {
    Rig rig;
    int picked = 0;
    rig.ui.navigator.push(std::make_unique<SearchPage>(picked));
    rig.ui.frame();
    rig.pad.open();
    rig.pad.act(Button::Down);
    rig.ui.frame();
    rig.pad.follow(false);
    expect(rig.ui.navigator.focused() == "result" && rig.pad.isOpen() && rig.keyboard.lent(),
           "Down moves the focus onto the result and the wheel stays up");
    rig.pad.act(Button::A);
    expect(picked == 1 && rig.pad.isOpen(), "A picks the result while the wheel is up");
    rig.pad.stick(ui::Direction::Up, true);
    expect(rig.ui.navigator.focused() == "field", "the stick puts the focus on the field");
    rig.ui.frame();
    expect(rig.ui.navigator.editing(), "and edits it");
    rig.pad.act(Button::A);
    rig.pad.stick(ui::Direction::Up, false);
    rig.ui.frame();
    rig.pad.follow(false);
    const auto* page = dynamic_cast<const SearchPage*>(rig.ui.navigator.screens().back());
    const std::string typed(1, ui::daisyCharacter(ui::DaisySet::Letters, 0, ui::DaisyFace::A));
    expect(rig.ui.navigator.focused() == "field" && rig.ui.navigator.editing() && page != nullptr &&
               page->text == typed && !rig.keyboard.lent(),
           "pushing the stick brings the focus back to the field, which the petal types into");
    rig.pad.act(Button::Down);
    rig.ui.frame();
    rig.pad.act(Button::Up);
    rig.ui.frame();
    rig.pad.follow(false);
    expect(rig.ui.navigator.focused() == "field" && rig.ui.navigator.editing() && rig.pad.isOpen(),
           "Up from the result is the field again, edited");
    rig.pad.act(Button::Down);
    rig.ui.frame();
    rig.ui.navigator.push(std::make_unique<CoverPage>());
    rig.ui.frame();
    rig.pad.follow(false);
    expect(!rig.pad.isOpen(), "a screen over the field takes the wheel down");
}

void theGridKeepsThePad() {
    Rig rig;
    int picked = 0;
    rig.keyboard.setStyle(input::KeyboardStyle::Regular);
    rig.ui.navigator.push(std::make_unique<SearchPage>(picked));
    rig.ui.frame();
    rig.pad.open();
    for (const Button button : {Button::Down, Button::Down, Button::Right, Button::A}) {
        rig.pad.act(button);
        rig.ui.frame();
        rig.pad.follow(false);
    }
    const auto* page = dynamic_cast<const SearchPage*>(rig.ui.navigator.screens().back());
    expect(rig.ui.navigator.focused() == "field" && rig.ui.navigator.editing() && picked == 0 &&
               rig.pad.isOpen() && !rig.keyboard.lent() && page != nullptr &&
               page->text.size() == 1,
           "the grid's D-pad moves its keys and A types: the result behind gets nothing");
    rig.pad.act(Button::B);
    rig.pad.act(Button::B);
    rig.ui.frame();
    rig.pad.follow(false);
    expect(!rig.pad.isOpen(), "B on an empty line closes the grid");
    rig.ui.navigator.act(gpu2d::ui::Action::Down);
    rig.ui.frame();
    rig.ui.navigator.act(gpu2d::ui::Action::Accept);
    expect(rig.ui.navigator.focused() == "result" && picked == 1,
           "once it is closed the screen takes the pad again");
}

void theSettingsKeepTheText() {
    Rig rig;
    int picked = 0;
    std::vector<input::KeyboardChoice> kept;
    rig.pad.onChosen([&kept](const input::KeyboardChoice& choice) {
        kept.push_back(choice);
    });
    rig.ui.navigator.push(std::make_unique<SearchPage>(picked));
    rig.ui.frame();
    rig.pad.open();
    rig.pad.type("ab");
    rig.ui.frame();
    // From the screen beside the field, too.
    rig.pad.act(Button::Down);
    rig.ui.frame();
    rig.pad.act(Button::R3);
    rig.ui.frame();
    rig.pad.follow(false);
    expect(rig.keyboard.settingsOpen() && !rig.pad.takesStick() &&
               rig.ui.navigator.focused() == "field",
           "R3 opens the settings, which take the stick, with the focus on the field");
    for (const Button button : {Button::Right, Button::Down, Button::A}) {
        rig.pad.act(button);
        rig.ui.frame();
        rig.pad.follow(false);
    }
    expect(kept ==
               std::vector<input::KeyboardChoice>{
                   {.style = input::KeyboardStyle::DaisyWheel, .size = 110},
                   {.style = input::KeyboardStyle::Regular, .size = 110}},
           "each change is told to whoever keeps it");
    rig.pad.act(Button::B);
    rig.ui.frame();
    rig.pad.follow(false);
    const auto* page = dynamic_cast<const SearchPage*>(rig.ui.navigator.screens().back());
    expect(rig.pad.isOpen() && !rig.keyboard.settingsOpen() && rig.ui.navigator.editing() &&
               page != nullptr && page->text == "ab" && picked == 0,
           "B closes them onto the field, still edited with its text");
    rig.pad.act(Button::A);
    rig.ui.frame();
    page = dynamic_cast<const SearchPage*>(rig.ui.navigator.screens().back());
    expect(page != nullptr && page->text == "ab1", "and the grid types on");
}

void theSettingsOpenOverAGame() {
    Rig rig;
    rig.pad.openOverGame(rig.game);
    rig.pad.type("h");
    rig.pad.press(ui::KeyboardSettingsPart::Toggle);
    rig.pad.act(Button::Left);
    rig.pad.act(Button::Start);
    rig.pad.follow(true);
    expect(rig.pad.isOpen() && !rig.keyboard.settingsOpen() && rig.keyboard.size() == 90 &&
               rig.game.sent == std::vector<std::string>{"h"} && previewOf(rig) == "h",
           "over a game they change the keyboard, send the game nothing and keep the preview");
}

void whoeverKeepsTheChoiceIsAskedBeforeItOpens() {
    Rig rig;
    rig.pad.onOpening([&rig] {
        rig.keyboard.setStyle(input::KeyboardStyle::Regular);
    });
    rig.pad.openOverGame(rig.game);
    expect(rig.keyboard.style() == input::KeyboardStyle::Regular,
           "a style chosen as it opens is the one it opens in");
}

void aRemoteTypesOnTheGrid() {
    Rig rig;
    rig.device.noteRemote();
    rig.pad.openOverGame(rig.game);
    expect(rig.keyboard.style() == input::KeyboardStyle::Regular,
           "a remote has no stick for the wheel, so the grid opens");
    expect(rig.keyboard.choice().style == input::KeyboardStyle::DaisyWheel,
           "and the player's choice stays");
}

} // namespace

int main() try {
    theWheelSharesItsScreen();
    theGridKeepsThePad();
    theWheelTypesIntoTheGame();
    theGridClosesOnAnEmptyLine();
    itClosesWhenAScreenOpensOrTheGameEnds();
    bOnAFieldTellsWhoAsked();
    aKeyboardTypesWithoutOne();
    theSettingsKeepTheText();
    theSettingsOpenOverAGame();
    whoeverKeepsTheChoiceIsAskedBeforeItOpens();
    aRemoteTypesOnTheGrid();
    std::printf("keyboard_pad: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
