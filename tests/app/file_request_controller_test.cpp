// What programs ask the player for, on the file chooser over a real folder tree: whose request it
// is and where it starts, the choice by pad, several files, filters, a name to save under and the
// question before it replaces a file, what only Windows games ask, the queue, a cancel, a request
// taken back, the card that outlives the shell closing its screens, and all of it for the player of
// a game streamed to another openSU.
#include "file_request_controller.hpp"

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <string>
#include <vector>

#include "audio/sdl_sound_player.hpp"
#include "host_files.hpp"
#include "support/fake_interface_text.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using gpu2d::ui::Action;
using host::FileRequest;
using test::expect;
using Kind = FileRequest::Kind;

constexpr launch::ProcessId gameProcess = 7;

class FakeRequests final : public host::FileRequests {
  public:
    void ask(FileRequest request) {
        pending_.push_back(std::move(request));
    }
    void takeBack(std::uint64_t id) {
        std::erase_if(pending_, [id](const FileRequest& request) {
            return request.id == id;
        });
    }

    [[nodiscard]] std::vector<std::string> environment(host::ProgramRuns /*runs*/) const override {
        return {};
    }
    void service() override {
    }
    [[nodiscard]] const std::vector<FileRequest>& pending() const override {
        return pending_;
    }
    void choose(std::uint64_t id, const host::FileChoice& choice) override {
        chosen[id] = choice;
        takeBack(id);
    }
    void cancel(std::uint64_t id) override {
        cancelled.push_back(id);
        takeBack(id);
    }

    std::map<std::uint64_t, host::FileChoice> chosen;
    std::vector<std::uint64_t> cancelled;

  private:
    std::vector<FileRequest> pending_;
};

struct Rig {
    explicit Rig(const fs::path& root)
        : guests{[this](const std::string& /*peerId*/, const lan::wire::FileAsk& ask,
                        const std::function<void(std::string)>& refused) {
              if (const auto why = there.asked(host, lan::wire::readFileAsk(write(ask)).value())) {
                  refused(*why);
              }
              return true;
          }},
          controller{requests,
                     paths,
                     guests,
                     {.home = root / "home", .mountDirs = {root / "media"}},
                     [root](launch::ProcessId process) {
                         return process == gameProcess
                                    ? std::optional{app::FileRequestController::Asker{
                                          .title = "Kart World", .folder = root / "game"}}
                                    : std::nullopt;
                     },
                     [this] {
                         return playedFrom;
                     }} {
    }

    void ask(FileRequest request) {
        requests.ask(std::move(request));
        turn();
    }
    /// One turn of the loop, past any fade.
    void turn() {
        controller.service();
        ui.frame(1.0);
    }
    /// Turns of both openSUs, enough for a step to go there and its answer to come back.
    void turnBoth() {
        for (int turns = 0; turns < 3; ++turns) {
            there.service(streaming ? host.id : std::string{});
            thereUi.frame(1.0);
            turn();
        }
    }
    void press(Action action) {
        ui.navigator.act(action);
        turn();
    }
    void pressOn(std::string_view id) {
        expect(ui.navigator.focus(id), "the row is on the card");
        ui.frame(1.0);
        press(Action::Accept);
    }

    test::InterfaceRig ui;
    ui::Chrome chrome{.width = 1280.0f};
    audio::SdlSoundPlayer sounds;
    app::PathEditor paths{ui.navigator, chrome, sounds};
    FakeRequests requests;
    /// The openSU whose player plays the game here, and its card.
    std::string playedFrom;
    bool streaming{true};
    lan::Peer host{.id = "host", .name = "Den"};
    test::InterfaceRig thereUi;
    app::HostFiles there{
        thereUi.navigator, chrome, sounds,
        app::HostFiles::Hooks{
            .step =
                [this](const std::string& /*hostId*/, const lan::wire::FileStep& step,
                       const app::HostFiles::Answered& answered) {
                    std::string why;
                    const auto reply =
                        guests.step({.id = "guest", .name = "Couch"},
                                    lan::wire::readFileStep(write(step)).value(), why);
                    answered(reply ? lan::wire::readFileReply(write(*reply)) : std::nullopt, why);
                    return true;
                },
            .say =
                [](const std::string& /*text*/, bool /*error*/) {
                }}};
    app::GuestFiles guests;
    app::FileRequestController controller;
};

void startsWhereItShould(const fs::path& root) {
    Rig rig{root};
    rig.ask({.id = 1, .kind = Kind::Folder, .title = "Your data", .process = gameProcess});
    expect(rig.paths.active() && rig.paths.request().title == "Your data" &&
               rig.paths.request().note == "Kart World asks for a folder",
           "the card names the game");
    expect(rig.paths.folders().current() == root / "game", "with no folder asked, the game's");
    const std::vector<app::PathEditor::Place>& places = rig.paths.request().places;
    expect(places.size() == 3 && places[0].folder == root / "game" &&
               places[1].folder == root / "home" && places[2].name == "Stick",
           "the game's folder, home and the drive that is plugged in are a step away");
    rig.pressOn("folders/places");
    rig.press(Action::Down);
    rig.press(Action::Accept);
    expect(rig.paths.folders().current() == root / "home" &&
               rig.paths.typed() == (root / "home").string() &&
               rig.ui.navigator.focused() == "folders/places",
           "Go to shows the place and keeps the focus");
    rig.press(Action::Menu);
    expect(rig.requests.chosen.at(1).paths == std::vector{root / "home"} && !rig.paths.active(),
           "Start takes the folder and the card goes");

    rig.ask({.id = 2, .kind = Kind::Open});
    expect(rig.paths.request().title == "Choose a file" &&
               rig.paths.request().note == "A program asks for a file" &&
               rig.paths.folders().current() == root / "home",
           "a stranger's request starts at home");
    rig.press(Action::Back);
    rig.ask({.id = 3, .folder = root / "home" / "Pictures", .process = gameProcess});
    expect(rig.paths.folders().current() == root / "home" / "Pictures",
           "the folder the program names wins");
}

void severalFilesAndFilters(const fs::path& root) {
    Rig rig{root};
    const fs::path pictures = root / "home" / "Pictures";
    rig.ask({.id = 1,
             .several = true,
             .folder = pictures,
             .filters = {{.name = "Pictures",
                          .accepts =
                              [](const fs::path& file) {
                                  return file.extension() == ".png";
                              }},
                         {.name = "All files", .accepts = [](const fs::path&) {
                              return true;
                          }}}});
    expect(rig.paths.folders().files().size() == 2, "the filter hides the rest");
    rig.press(Action::Menu);
    expect(rig.paths.active(), "Start takes nothing while nothing is ticked");
    rig.pressOn("folders/file/b.png");
    rig.pressOn("folders/file/a.png");
    rig.paths.filterBy(1);
    rig.turn();
    rig.pressOn("folders/file/list.txt");
    rig.pressOn("folders/file/a.png");
    rig.press(Action::Menu);
    expect(rig.requests.chosen.at(1).paths ==
                   std::vector{pictures / "b.png", pictures / "list.txt"} &&
               rig.requests.chosen.at(1).filter == 1,
           "Start takes what is ticked, with the filter it was left on");
}

void savingAsksBeforeItReplaces(const fs::path& root) {
    Rig rig{root};
    const fs::path pictures = root / "home" / "Pictures";
    rig.ask({.id = 1, .kind = Kind::Save, .folder = pictures, .name = "a.png"});
    expect(rig.paths.name() == "a.png", "the proposed name stands");
    rig.press(Action::Accept);
    expect(rig.requests.chosen.empty() && rig.ui.navigator.screens().size() == 2,
           "a file that exists is asked about");
    rig.press(Action::Back);
    expect(rig.paths.active() && rig.requests.cancelled.empty(), "B goes back to the name");
    rig.paths.nameIt("Pictures/new.png");
    rig.paths.take();
    expect(!rig.paths.refusal().empty(), "a name with a folder in it is refused");
    rig.paths.nameIt("new.png");
    rig.paths.take();
    expect(rig.requests.chosen.at(1).paths == std::vector{pictures / "new.png"},
           "a new name is saved at once");

    rig.turn();
    rig.ask({.id = 2, .kind = Kind::SaveInto, .folder = pictures, .names = {"a.png", "z.png"}});
    rig.press(Action::Accept);
    expect(rig.requests.chosen.at(2).paths ==
               std::vector{pictures / "a (2).png", pictures / "z.png"},
           "several files never replace one");
}

void whatWindowsGamesAsk(const fs::path& root) {
    Rig rig{root};
    const fs::path pictures = root / "home" / "Pictures";
    const auto all = [](const fs::path&) {
        return true;
    };
    rig.ask({.id = 1,
             .kind = Kind::Save,
             .folder = pictures,
             .name = "slot",
             .filters = {{.name = "Saves", .accepts = all, .extension = "sav"},
                         {.name = "All", .accepts = all}},
             .extension = "bin",
             .windowsNames = true});
    rig.paths.nameIt("what?");
    rig.paths.take();
    expect(!rig.paths.refusal().empty() && rig.requests.chosen.empty(),
           "a name Windows cannot use is refused");
    rig.paths.nameIt("slot");
    rig.paths.take();
    expect(rig.requests.chosen.at(1).paths == std::vector{pictures / "slot.sav"},
           "a name without an extension gets its filter's");
    rig.turn();

    rig.ask({.id = 2,
             .kind = Kind::Save,
             .folder = pictures,
             .name = "a",
             .extension = "png",
             .asksReplace = false});
    rig.press(Action::Accept);
    expect(rig.requests.chosen.at(2).paths == std::vector{pictures / "a.png"},
           "or the request's, and nobody asks when the game asks by itself");
    rig.turn();

    rig.ask(
        {.id = 3, .kind = Kind::Open, .folder = pictures, .mustExist = false, .asksCreate = true});
    rig.paths.type((pictures / "new.txt").string());
    rig.paths.submitTyped();
    rig.turn();
    expect(rig.requests.chosen.count(3) == 0 && rig.ui.navigator.screens().size() == 2,
           "a file that is not there yet is asked about");
    rig.press(Action::Accept);
    expect(rig.requests.chosen.at(3).paths == std::vector{pictures / "new.txt"},
           "and given once the player says so");
}

void requestsWaitTheirTurn(const fs::path& root) {
    Rig rig{root};
    rig.requests.ask({.id = 1, .title = "First"});
    rig.ask({.id = 2, .title = "Second"});
    expect(rig.controller.shown()->id == 1 && rig.controller.waiting() == 1, "one at a time");
    rig.press(Action::Back);
    expect(rig.requests.cancelled == std::vector<std::uint64_t>{1}, "B tells the first program");
    rig.turn();
    expect(rig.paths.request().title == "Second" && rig.controller.waiting() == 0,
           "then the second shows");
    rig.requests.takeBack(2);
    rig.turn();
    expect(!rig.paths.active() && rig.controller.shown() == nullptr &&
               rig.requests.cancelled.size() == 1,
           "a request taken back takes its card along");
}

void theCardOutlivesTheScreensUnderIt(const fs::path& root) {
    Rig rig{root};
    rig.ask({.id = 1, .kind = Kind::Folder});
    rig.paths.enter(root / "home" / "Pictures");
    rig.ui.navigator.clear();
    rig.turn();
    expect(rig.paths.active() && rig.requests.cancelled.empty() &&
               rig.paths.folders().current() == root / "home" / "Pictures",
           "the card is back where the player left it");
}

void askedWhereTheGameIsPlayed(const fs::path& root) {
    Rig rig{root};
    rig.playedFrom = "guest";
    const fs::path pictures = root / "home" / "Pictures";
    rig.requests.ask({.id = 1, .kind = Kind::Folder, .process = gameProcess});
    rig.turnBoth();
    expect(!rig.paths.active() && rig.there.active(), "the player is asked where they play");
    expect(rig.there.card().note == "Kart World asks for a folder on Den" &&
               rig.there.card().folder == (root / "game").string(),
           "and sees whose folders they are");
    rig.there.enter(pictures);
    rig.turnBoth();
    expect(rig.there.card().folder == pictures.string(), "a folder opens there");
    rig.thereUi.navigator.clear();
    rig.turnBoth();
    expect(rig.there.active(), "the card comes back after the shell closed its screens");
    rig.there.take();
    rig.turnBoth();
    expect(rig.requests.chosen.at(1).paths == std::vector{pictures} && !rig.there.active(),
           "the game gets that folder and the card goes");

    rig.requests.ask(
        {.id = 2, .kind = Kind::Save, .folder = pictures, .name = "a.png", .process = gameProcess});
    rig.turnBoth();
    rig.there.take();
    rig.turnBoth();
    expect(rig.thereUi.navigator.screens().size() == 2 && rig.requests.chosen.count(2) == 0,
           "a file that exists is asked about there");
    rig.thereUi.navigator.act(Action::Accept);
    rig.turnBoth();
    expect(rig.requests.chosen.at(2).paths == std::vector{pictures / "a.png"},
           "and saved over once the player says so");

    rig.requests.ask({.id = 3, .process = gameProcess});
    rig.turnBoth();
    rig.there.cancel();
    rig.turnBoth();
    expect(rig.requests.cancelled == std::vector<std::uint64_t>{3} && !rig.there.active(),
           "a cancel there reaches the game");

    rig.requests.ask({.id = 4, .process = gameProcess});
    rig.turnBoth();
    rig.requests.takeBack(4);
    rig.turnBoth();
    expect(!rig.there.active(), "a request taken back takes the card there along");
}

void askedHereWhenThePlayerLeaves(const fs::path& root) {
    Rig rig{root};
    rig.playedFrom = "guest";
    rig.requests.ask({.id = 1, .process = gameProcess});
    rig.turnBoth();
    rig.playedFrom.clear();
    rig.streaming = false;
    rig.turnBoth();
    expect(rig.paths.active() && !rig.there.active(), "the player here is asked instead");
    rig.press(Action::Back);

    rig.playedFrom = "guest";
    rig.requests.ask({.id = 2, .process = gameProcess});
    rig.turnBoth();
    expect(rig.paths.active(), "so are they when the other openSU does not take it");
    rig.press(Action::Back);

    rig.streaming = true;
    rig.requests.ask({.id = 3});
    rig.turnBoth();
    expect(rig.paths.active() && !rig.there.active(),
           "a program that is not the game asks the player here");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "file_request_controller";
    fs::remove_all(root);
    for (const char* folder : {"game", "home/Pictures", "media/Stick/files", "media/empty"}) {
        fs::create_directories(root / folder);
    }
    for (const char* file : {"a.png", "b.png", "list.txt"}) {
        std::ofstream{root / "home" / "Pictures" / file} << file;
    }
    startsWhereItShould(root);
    severalFilesAndFilters(root);
    savingAsksBeforeItReplaces(root);
    whatWindowsGamesAsk(root);
    requestsWaitTheirTurn(root);
    theCardOutlivesTheScreensUnderIt(root);
    askedWhereTheGameIsPlayed(root);
    askedHereWhenThePlayerLeaves(root);
    fs::remove_all(root);
    std::printf("file_request_controller: all checks passed\n");
    return 0;
} catch (...) {
    return test::escaped();
}
