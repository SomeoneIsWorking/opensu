// The control channel's routing, with a fake shell and a fake sign-in.
#include <nlohmann/json.hpp>

#include "control_channel.hpp"
#include "control_token.hpp"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using lucent::http::Request;
using lucent::http::Response;
using opensu::app::ControlAnswer;
using opensu::app::ControlChannel;
using opensu::app::ControlCommand;
using opensu::app::ControlTarget;
using opensu::app::FrameKind;
using opensu::app::FramePixels;
using opensu::app::PointerInjection;
using opensu::app::RecordRequest;
using opensu::app::RecordStarted;
using opensu::app::RecordTotals;
using opensu::app::ShellSnapshot;
using opensu::app::SignInResult;
using opensu::app::SignInService;
using opensu::app::Store;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

class FakeShell final : public ControlTarget {
  public:
    [[nodiscard]] ShellSnapshot snapshot() const override {
        return state;
    }
    void typeText(std::string text) override {
        typed.push_back(std::move(text));
    }
    void setClipboard(std::string text) override {
        clipboard = std::move(text);
    }
    void inject(const std::vector<opensu::gamepad::Button>& buttons, opensu::input::Device device,
                std::chrono::milliseconds hold, bool stick) override {
        held.push_back(buttons);
        sticks.push_back(stick);
        holds.push_back(hold);
        pressed.insert(pressed.end(), buttons.begin(), buttons.end());
        devices.push_back(device);
    }
    void injectKey(opensu::input::Combo combo) override {
        keys.push_back(combo);
    }
    void injectPointer(PointerInjection pointer) override {
        pointers.push_back(pointer);
    }
    bool capRemoteLink(std::uint64_t bitsPerSecond) override {
        linkCaps.push_back(bitsPerSecond);
        return capsLink;
    }
    void endRemotePlay() override {
        ++remoteEnds;
    }
    [[nodiscard]] bool captureFrame(FrameKind /*kind*/, FramePixels& /*frame*/) override {
        return false;
    }
    [[nodiscard]] std::optional<RecordStarted> startRecord(RecordRequest request) override {
        records.push_back(std::move(request));
        if (recording) {
            return std::nullopt;
        }
        recording = true;
        return RecordStarted{1920, 1080, records.back().fps, 7};
    }
    [[nodiscard]] std::optional<RecordTotals> stopRecord() override {
        if (!recording) {
            return std::nullopt;
        }
        recording = false;
        return RecordTotals{120, 3, ""};
    }
    [[nodiscard]] ControlAnswer run(ControlCommand command) override {
        commands.push_back(command);
        return answer;
    }
    void requestClose() override {
    }
    void requestCatalogReload(std::string toast) override {
        reloads.push_back(std::move(toast));
    }

    std::vector<std::string> reloads;
    std::vector<ControlCommand> commands;
    ControlAnswer answer;
    std::vector<std::string> typed;
    std::string clipboard;
    std::vector<opensu::input::Combo> keys;
    std::vector<PointerInjection> pointers;
    std::vector<std::uint64_t> linkCaps;
    bool capsLink{true};
    int remoteEnds{0};
    std::vector<RecordRequest> records;
    bool recording{false};
    std::vector<opensu::gamepad::Button> pressed;
    std::vector<std::vector<opensu::gamepad::Button>> held;
    std::vector<opensu::input::Device> devices;
    std::vector<bool> sticks;
    std::vector<std::chrono::milliseconds> holds;
    ShellSnapshot state;
};

class FakeSignIn final : public SignInService {
  public:
    [[nodiscard]] bool awaitsCode(Store store) const override {
        return awaited == store;
    }
    [[nodiscard]] SignInResult complete(Store store, std::string_view code) override {
        completed.emplace_back(store, std::string{code});
        return {completeOk, completeOk ? "signed in" : "refused"};
    }

    std::optional<Store> awaited;
    bool completeOk{true};
    std::vector<std::pair<Store, std::string>> completed;
};

Request post(std::string target, std::string body = {}) {
    return Request{
        .method = "POST", .target = std::move(target), .headers = {}, .body = std::move(body)};
}

void testToken() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0, "word"};
    Request launch = post("/game/launch", "Hades");
    expect(channel.handle(launch).status == 403 && shell.commands.empty(),
           "a caller without the token starts nothing");
    launch.headers.push_back({opensu::app::controlTokenHeader, "other"});
    expect(channel.handle(launch).status == 403 && shell.commands.empty(), "nor with another");
    launch.headers.back().value = "word";
    expect(channel.handle(launch).status == 200 && shell.commands.size() == 1,
           "with it the command runs");
    Request state = post("/state");
    state.method = "GET";
    expect(channel.handle(state).status == 200, "the state is anyone's to read");
    Request settings = post("/settings");
    settings.method = "GET";
    expect(channel.handle(settings).status == 403, "the settings are not");
    expect(channel.handle(post("/signin/gog/start")).status == 403,
           "nor is opening a sign-in page");
    expect(channel.handle(post("/signin/gog", "code")).status == 403 && signIn.completed.empty(),
           "nor is signing in with a code nobody waits for");
    signIn.awaited = Store::Gog;
    expect(channel.handle(post("/signin/epic", "code")).status == 403, "nor with another store's");
    expect(channel.handle(post("/signin/gog", "code")).status == 200 &&
               signIn.completed.size() == 1,
           "the browser extension hands over the code openSU waits for");
}

void testTokenFile() {
    const std::filesystem::path dir = std::filesystem::path{OPENSU_TEST_SCRATCH} / "control-token";
    const std::filesystem::path file = opensu::app::controlTokenFile(dir, 7311);
    const std::string token = opensu::app::makeControlToken();
    opensu::app::publishControlToken(file, token);
    expect(token.size() == 32 && token != opensu::app::makeControlToken() &&
               opensu::app::readControlToken(file) == token,
           "each start has a word of its own, kept in its file");
#ifndef _WIN32
    using std::filesystem::perms;
    expect((std::filesystem::status(file).permissions() & (perms::group_all | perms::others_all)) ==
               perms::none,
           "which no other account can read");
#endif
    expect(opensu::app::readControlToken(dir / "none").empty(), "no file, no word");
}

void testStart() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};

    using Kind = ControlCommand::Kind;
    expect(channel.handle(post("/signin/gog/start")).status == 200 &&
               shell.commands.back().kind == Kind::SignInStart &&
               shell.commands.back().argument == "gog",
           "GOG's start asks the shell for its page");
    expect(channel.handle(post("/signin/epic/start")).status == 200 &&
               shell.commands.back().kind == Kind::SignInStart &&
               shell.commands.back().argument == "epic",
           "Epic's start asks the shell for its page");
    expect(shell.reloads.empty() && signIn.completed.empty(), "opening a page finishes nothing");

    shell.answer = {.status = 409, .body = "no browser"};
    expect(channel.handle(post("/signin/gog/start")).status == 409,
           "a page that cannot open is reported");
}

void testComplete() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};

    Response gog = channel.handle(post("/signin/gog", "  abc-123_X.y~\r\n"));
    expect(gog.status == 200 && signIn.completed.size() == 1 &&
               signIn.completed[0] == std::pair{Store::Gog, std::string{"abc-123_X.y~"}},
           "the code in the body, trimmed, finishes GOG's sign-in");
    expect(shell.reloads == std::vector<std::string>{"signed in"},
           "a finished sign-in reloads the catalog");
    expect(!contains(gog.body, "abc-123"), "the answer never repeats the code");

    Response epic = channel.handle(post("/signin/epic", "0123456789abcdef"));
    expect(epic.status == 200 && signIn.completed.back().first == Store::Epic,
           "the code finishes Epic's sign-in");

    signIn.completeOk = false;
    shell.reloads.clear();
    expect(channel.handle(post("/signin/gog", "rejected")).status == 502 && shell.reloads.empty(),
           "a refused code is reported and reloads nothing");
}

void testProbes() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using Kind = ControlCommand::Kind;

    shell.answer = {.status = 200, .body = "{\"launching\":\"steam:504230\"}"};
    const Response launched = channel.handle(post("/game/launch", " steam:504230\n"));
    expect(launched.status == 200 && contains(launched.body, "steam:504230"),
           "a probe answers with the shell's JSON");
    expect(shell.commands.size() == 1 && shell.commands[0].kind == Kind::LaunchGame &&
               shell.commands[0].argument == "steam:504230",
           "/game/launch hands the shell the trimmed id");
    static_cast<void>(channel.handle(post("/game/play", "steam:960090")));
    expect(shell.commands.size() == 2 && shell.commands[1].kind == Kind::PlayGame &&
               shell.commands[1].argument == "steam:960090",
           "/game/play hands the shell its game");
    static_cast<void>(channel.handle(post("/game/add", "/games/a game.exe")));
    expect(shell.commands.size() == 3 && shell.commands[2].kind == Kind::AddGame &&
               shell.commands[2].argument == "/games/a game.exe",
           "/game/add hands the shell its file");
    shell.commands.pop_back();
    shell.commands.pop_back();
    expect(channel.handle(post("/game/launch", "  ")).status == 400 && shell.commands.size() == 1,
           "a launch names its game");
    const Request getLaunch{.method = "GET", .target = "/game/launch", .headers = {}, .body = {}};
    expect(channel.handle(getLaunch).status == 400, "a probe that acts is POST only");

    shell.answer = {.status = 409, .body = "no game is running"};
    const Response close = channel.handle(post("/game/close"));
    expect(close.status == 409 && close.body == "no game is running" &&
               shell.commands.back().kind == Kind::CloseGame,
           "the shell's refusal comes back with its status and reason");

    shell.answer = {};
    expect(channel.handle(post("/details/open", "steam:3330")).status == 200 &&
               shell.commands.back().kind == Kind::OpenDetails,
           "/details/open reaches the shell");
    expect(channel.handle(post("/details/settings", "gog:1")).status == 200 &&
               shell.commands.back().kind == Kind::OpenGameSettings &&
               shell.commands.back().argument == "gog:1",
           "/details/settings reaches the shell with the game");
    expect(channel.handle(post("/install/on", "Fedora > I Am Fish")).status == 200 &&
               shell.commands.back().kind == Kind::InstallOn &&
               shell.commands.back().argument == "Fedora > I Am Fish" &&
               channel.handle(post("/install/cancel", "Fedora > I Am Fish")).status == 200 &&
               shell.commands.back().kind == Kind::InstallOnCancel &&
               channel.handle(post("/install/games", "Fedora")).status == 200 &&
               shell.commands.back().kind == Kind::InstallGames &&
               channel.handle(post("/install/on")).status == 400,
           "installing on a paired device, calling it off and its page reach the shell");
    expect(channel.handle(post("/details/row", "Dust > more > uninstall")).status == 200 &&
               shell.commands.back().kind == Kind::DetailsRow &&
               shell.commands.back().argument == "Dust > more > uninstall",
           "/details/row reaches the shell with the game and its rows");
    expect(channel.handle(post("/details/row")).status == 400,
           "/details/row needs a game and its rows");
    expect(channel.handle(post("/search")).status == 200 &&
               shell.commands.back().kind == Kind::Search && shell.commands.back().argument.empty(),
           "an empty search opens the card");
    expect(channel.handle(post("/settings/open", "Display/Interface size")).status == 200 &&
               shell.commands.back().argument == "Display/Interface size",
           "/settings/open passes the path");
    expect(channel.handle(post("/mapping/open", "guide chords")).status == 200 &&
               shell.commands.back().kind == Kind::MappingOpen &&
               shell.commands.back().argument == "guide chords",
           "/mapping/open passes what to open");
    expect(channel.handle(post("/mapping/pick", "button.r5 > Keyboard keys")).status == 200 &&
               shell.commands.back().kind == Kind::MappingPick &&
               shell.commands.back().argument == "button.r5 > Keyboard keys",
           "/mapping/pick passes the item and the tab");
    expect(channel.handle(post("/mapping/pick")).status == 400, "/mapping/pick needs an item");

    const Request getSettings{.method = "GET", .target = "/settings", .headers = {}, .body = {}};
    expect(channel.handle(getSettings).status == 200 &&
               shell.commands.back().kind == Kind::GetSettings,
           "GET /settings reads them");
    expect(channel.handle(post("/settings", "{\"uiScale\":140}")).status == 200 &&
               shell.commands.back().kind == Kind::SetSettings &&
               shell.commands.back().argument == "{\"uiScale\":140}",
           "POST /settings hands over the patch");
}

void testRefusals() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};

    for (const char* body : {"", "   ", "-x", "two words", "a;b", "a/b", "{\"code\":\"x\"}"}) {
        expect(channel.handle(post("/signin/gog", body)).status == 400,
               "a body that is not a code is refused");
    }
    expect(channel.handle(post("/signin/gog", std::string(600, 'a'))).status == 400,
           "an over-long code is refused");
    expect(signIn.completed.empty(), "a refused body reaches no store");
    expect(channel
                   .handle(Request{
                       .method = "GET", .target = "/signin/gog/start", .headers = {}, .body = {}})
                   .status == 400,
           "sign-in is POST only");
    expect(channel.handle(post("/signin/steam")).status == 404, "only GOG and Epic have sign-in");
    expect(channel.handle(post("/signin/steam/start")).status == 404,
           "only GOG and Epic have a sign-in page");
}

void testState() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    const Request get{.method = "GET", .target = "/state", .headers = {}, .body = {}};

    Response fresh = channel.handle(get);
    expect(fresh.status == 200 && contains(fresh.body, "\"section\":\"home\"") &&
               contains(fresh.body, "\"libraryMode\":\"standard\""),
           "the state names the section and Library's mode");

    shell.state.section = "library";
    shell.state.libraryMode = "carousel";
    shell.state.interfaceStyle = "showcase";
    shell.state.shelf = "ps2";
    shell.state.shelfFlat = true;
    Response library = channel.handle(get);
    expect(contains(library.body, "\"section\":\"library\"") &&
               contains(library.body, "\"libraryMode\":\"carousel\"") &&
               contains(library.body, "\"interfaceStyle\":\"showcase\"") &&
               contains(library.body, "\"shelf\":\"ps2\"") &&
               contains(library.body, "\"shelfFlat\":true"),
           "the state follows the shell");

    expect(contains(fresh.body, "\"pointing\":false"), "a fresh shell follows no pointer");
    shell.state.inputDevice = "keyboard";
    shell.state.pointing = true;
    expect(contains(channel.handle(get).body, "\"pointing\":true"),
           "the state says when a mouse or trackpad leads, which inputDevice alone does not");

    Response none = channel.handle(get);
    expect(contains(none.body, "\"downloadsOpen\":false") &&
               contains(none.body, "\"downloads\":[]") &&
               nlohmann::json::parse(none.body).is_object(),
           "no downloads is an empty list");
    shell.state.downloadsOpen = true;
    shell.state.downloads = {{.key = "steam:480",
                              .title = "Spacewar",
                              .source = "Steam",
                              .state = "downloading",
                              .percent = 42,
                              .figures = "42%  ·  1.0 GB of 2.4 GB"},
                             {.key = "emulator:mgba",
                              .title = "mGBA \"core\"",
                              .source = "Core",
                              .state = "queued",
                              .percent = std::nullopt},
                             {.key = "gog:1207",
                              .title = "Gwent",
                              .source = "GOG",
                              .state = "uninstalling",
                              .percent = std::nullopt}};
    const nlohmann::json listed = nlohmann::json::parse(channel.handle(get).body);
    expect(listed["downloadsOpen"] == true && listed["downloads"].size() == 3 &&
               listed["downloads"][0] == nlohmann::json{{"key", "steam:480"},
                                                        {"title", "Spacewar"},
                                                        {"source", "Steam"},
                                                        {"state", "downloading"},
                                                        {"figures", "42%  ·  1.0 GB of 2.4 GB"},
                                                        {"percent", 42}} &&
               listed["downloads"][1]["title"] == "mGBA \"core\"" &&
               listed["downloads"][1]["percent"].is_null() &&
               listed["downloads"][2]["state"] == "uninstalling",
           "every download is listed in order with its source, state, figures and percent");
    expect(listed["elsewhere"].empty() && listed["installers"].empty(),
           "with no paired device there is nothing to install on one");
    shell.state.elsewhere = {{.device = "Fedora",
                              .game = "steam:1472560",
                              .title = "I Am Fish",
                              .state = "downloading",
                              .percent = 42,
                              .note = "",
                              .away = false}};
    shell.state.installers = {{.device = "Fedora", .games = 1000},
                              {.device = "Ally", .games = std::nullopt}};
    const nlohmann::json there = nlohmann::json::parse(channel.handle(get).body);
    expect(there["elsewhere"].size() == 1 && there["elsewhere"][0]["device"] == "Fedora" &&
               there["elsewhere"][0]["game"] == "steam:1472560" &&
               there["elsewhere"][0]["state"] == "downloading" &&
               there["elsewhere"][0]["percent"] == 42 && there["elsewhere"][0]["away"] == false &&
               there["installers"].size() == 2 && there["installers"][0]["games"] == 1000 &&
               there["installers"][1]["games"].is_null(),
           "installs on paired devices and the devices that take them are in the state");
}

void testSearchAndText() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using opensu::gamepad::Button;

    expect(channel.handle(post("/input", "search")).status == 200 &&
               shell.pressed == std::vector<Button>{Button::Search},
           "the search button is input");
    expect(channel.handle(post("/text", "had")).status == 200 &&
               shell.typed == std::vector<std::string>{"had"},
           "text reaches the shell");
    const Request get{.method = "GET", .target = "/text", .headers = {}, .body = {}};
    expect(channel.handle(get).status != 200 && shell.typed.size() == 1, "text is POST only");
    const auto copied = channel.handle(post("/clipboard", "s3cret"));
    expect(copied.status == 200 && shell.clipboard == "s3cret" &&
               copied.body.find("s3cret") == std::string::npos,
           "the clipboard reaches the shell and is not echoed");

    shell.state.searchOpen = true;
    shell.state.searchText = "had";
    shell.state.contextMenuOpen = true;
    shell.state.iconSize = 14;
    shell.state.detailsOpen = true;
    shell.state.settingsOpen = true;
    shell.state.folderPickerOpen = true;
    shell.state.breadcrumb = "Library > GOG > Hades";
    const Response state =
        channel.handle(Request{.method = "GET", .target = "/state", .headers = {}, .body = {}});
    expect(contains(state.body, "\"searchOpen\":true") &&
               contains(state.body, "\"searchText\":\"had\"") &&
               contains(state.body, "\"contextMenuOpen\":true") &&
               contains(state.body, "\"iconSize\":14") &&
               contains(state.body, "\"detailsOpen\":true") &&
               contains(state.body, "\"settingsOpen\":true") &&
               contains(state.body, "\"folderPickerOpen\":true") &&
               contains(state.body, "\"breadcrumb\":\"Library > GOG > Hades\""),
           "the state reports the search, the menu, the icon size, the details page and the "
           "trail");
}

void testSectionButtons() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using opensu::gamepad::Button;

    for (const char* name : {"l1", "r1", "start"}) {
        expect(channel.handle(post("/input", name)).status == 200, "the dock's buttons are input");
    }
    expect(shell.pressed == std::vector<Button>{Button::L1, Button::R1, Button::Start},
           "L1, R1 and START reach the shell as those buttons");
}

void testKeyboardInput() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using opensu::input::Device;

    expect(channel.handle(post("/input", "a")).status == 200, "a pad press is input");
    expect(channel.handle(post("/input", "a keyboard")).status == 200, "a key press is input");
    expect(shell.devices == std::vector<Device>{Device::Pad, Device::KeyboardMouse},
           "the word keyboard says the press came from a key");
    expect(channel.handle(post("/input", "a mouse")).status == 400, "no other device is named");
    expect(shell.devices.size() == 2, "a refused press reaches nobody");
}

void testKeysAndVolumeState() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using opensu::input::Combo;

    expect(channel.handle(post("/key", "ctrl+Up")).status == 200 &&
               channel.handle(post("/key", "f9")).status == 200,
           "a spelled key is input");
    expect(shell.keys ==
               (std::vector<Combo>{
                   {opensu::test::need(opensu::input::comboNamed("ctrl+up"), "a key name").key,
                    true, false},
                   {opensu::test::need(opensu::input::comboNamed("f9"), "a key name").key, false,
                    false}}),
           "it reaches the shell as that combination");
    expect(channel.handle(post("/key", "ctrl+nothing")).status == 400 &&
               channel.handle(post("/key", "")).status == 400,
           "an unknown key is refused");
    expect(shell.keys.size() == 2, "a refused key reaches nobody");
    expect(channel.handle(post("/input", "l2")).status == 200, "L2 can be injected too");
    expect(channel.handle(post("/input", "guide+a")).status == 200 &&
               shell.held.back() ==
                   std::vector{opensu::gamepad::Button::Guide, opensu::gamepad::Button::A},
           "buttons joined by + are held together, a chord");
    expect(channel.handle(post("/input", "guide+nothing")).status == 400 &&
               channel.handle(post("/input", "guide+")).status == 400,
           "a chord with an unknown button is refused");
    expect(shell.holds.back() == std::chrono::milliseconds{0}, "a press is a tap by default");
    expect(channel.handle(post("/input", "guide 1500ms")).status == 200 &&
               shell.holds.back() == std::chrono::milliseconds{1500},
           "a hold in milliseconds keeps the button down that long");
    expect(channel.handle(post("/input", "up+right+a stick 400ms")).status == 200 &&
               shell.sticks.back() && shell.holds.back() == std::chrono::milliseconds{400},
           "the word stick says the directions are the left stick's");
    expect(channel.handle(post("/input", "a 200ms keyboard")).status == 200 &&
               shell.holds.back() == std::chrono::milliseconds{200} &&
               shell.devices.back() == opensu::input::Device::KeyboardMouse,
           "a hold and the keyboard together");
    const std::size_t injected = shell.held.size();
    expect(channel.handle(post("/input", "guide 10001ms")).status == 400 &&
               channel.handle(post("/input", "guide 5s")).status == 400 &&
               channel.handle(post("/input", "guide ms")).status == 400 &&
               shell.held.size() == injected,
           "a hold past the longest, or in another unit, is refused and injects nothing");

    shell.state.volumePercent = 45;
    shell.state.volumeMuted = true;
    shell.state.volumeShown = true;
    shell.state.uiScale = 125;
    shell.state.capturingShortcut = true;
    shell.state.chordHint = "guide";
    const Response state =
        channel.handle(Request{.method = "GET", .target = "/state", .headers = {}, .body = {}});
    expect(contains(state.body, "\"volumePercent\":45") &&
               contains(state.body, "\"volumeMuted\":true") &&
               contains(state.body, "\"volumeShown\":true") &&
               contains(state.body, "\"uiScale\":125") &&
               contains(state.body, "\"capturingShortcut\":true") &&
               contains(state.body, "\"chordHint\":\"guide\""),
           "the state reports the volume, the scale, the shortcut capture and the chord list");
}

void testPointer() {
    FakeShell shell;
    FakeSignIn signIn;
    ControlChannel channel{shell, signIn, 0};
    using Kind = PointerInjection::Kind;
    using PointerButton = PointerInjection::Button;
    const auto at = [](Kind kind, float x, float y, PointerButton button = PointerButton::Left,
                       float wheel = 0.0f, float sideways = 0.0f) {
        return PointerInjection{
            .kind = kind, .x = x, .y = y, .button = button, .wheel = wheel, .sideways = sideways};
    };

    expect(channel.handle(post("/pointer", "move 640 400")).status == 200 &&
               channel.handle(post("/pointer", " click 12.5 30\n")).status == 200 &&
               channel.handle(post("/pointer", "tap 7 8")).status == 200 &&
               channel.handle(post("/pointer", "wheel 640 400 -2")).status == 200 &&
               channel.handle(post("/pointer", "wheel 640 400 0 0.25")).status == 200 &&
               channel.handle(post("/pointer", "down 5 6 right")).status == 200 &&
               channel.handle(post("/pointer", "up 5 6 middle")).status == 200 &&
               channel.handle(post("/pointer", "nudge -12 3")).status == 200 &&
               channel.handle(post("/pointer", "finger-down 1 500")).status == 200 &&
               channel.handle(post("/pointer", "finger-move 90 500")).status == 200 &&
               channel.handle(post("/pointer", "finger-up 90 500")).status == 200,
           "a move, a click, a wheel, a button held and a finger's swipe are input");
    expect(shell.pointers ==
               std::vector<PointerInjection>{
                   at(Kind::Move, 640.0f, 400.0f), at(Kind::Click, 12.5f, 30.0f),
                   at(Kind::Tap, 7.0f, 8.0f),
                   at(Kind::Wheel, 640.0f, 400.0f, PointerButton::Left, -2.0f),
                   at(Kind::Wheel, 640.0f, 400.0f, PointerButton::Left, 0.0f, 0.25f),
                   at(Kind::Down, 5.0f, 6.0f, PointerButton::Right),
                   at(Kind::Up, 5.0f, 6.0f, PointerButton::Middle), at(Kind::Nudge, -12.0f, 3.0f),
                   at(Kind::FingerDown, 1.0f, 500.0f), at(Kind::FingerMove, 90.0f, 500.0f),
                   at(Kind::FingerUp, 90.0f, 500.0f)},
           "each reaches the shell as that event, in window pixels");
    for (const char* refused :
         {"", "move", "move 1", "move 1 2 3", "click x 2", "wheel 1 2", "wheel 1 2 up",
          "wheel 1 2 3 left", "drag 1 2", "move 1 2px", "down 1 2", "up 1 2 side", "nudge 1",
          "finger-down 1", "finger 1 2"}) {
        expect(channel.handle(post("/pointer", refused)).status == 400,
               "a body that is not one of the pointer's events is refused");
    }
    const Request get{.method = "GET", .target = "/pointer", .headers = {}, .body = {}};
    expect(channel.handle(get).status != 200, "the pointer is POST only");
    expect(shell.pointers.size() == 11, "a refused pointer reaches nobody");

    expect(channel.handle(post("/remote/link", "60000000\n")).status == 200 &&
               channel.handle(post("/remote/link", "0")).status == 200 &&
               channel.handle(post("/remote/link", "fast")).status == 400 &&
               channel.handle(post("/remote/link", "-1")).status == 400,
           "a remote link cap is bits a second");
    expect(shell.linkCaps == std::vector<std::uint64_t>{60000000, 0},
           "each cap reaches the shell, a refused one none");
    shell.capsLink = false;
    expect(channel.handle(post("/remote/link", "15000000")).status == 409,
           "a run that takes no cap says so rather than answering it was applied");
    expect(channel.handle(post("/remote/end", "")).status == 200 && shell.remoteEnds == 1,
           "POST /remote/end ends remote play");

    expect(channel.handle(post("/record", "fast /tmp/x")).status == 400 &&
               channel.handle(post("/record", "60")).status == 400 &&
               channel.handle(post("/record", "0 /tmp/x")).status == 400 && shell.records.empty(),
           "a record is FPS PATH, 1 to 240 frames a second");
    const Response started = channel.handle(post("/record", "60 /run/user/1/shell.fifo\n"));
    expect(started.status == 200 && contains(started.body, "\"width\":1920") &&
               contains(started.body, "\"fps\":60") &&
               contains(started.body, "\"startedMicros\":7"),
           "a record begun says its frame size, rate and start");
    expect(shell.records.size() == 1 && shell.records[0].path == "/run/user/1/shell.fifo",
           "the path reaches the shell");
    expect(channel.handle(post("/record", "30 /tmp/other")).status == 409,
           "a second record while one runs is refused");
    const Response stopped = channel.handle(post("/record/stop"));
    expect(stopped.status == 200 && contains(stopped.body, "\"frames\":120") &&
               contains(stopped.body, "\"repeated\":3"),
           "an ended record says what it wrote");
    expect(channel.handle(post("/record/stop")).status == 409, "ending none is refused");

    shell.state.screen = "dialog";
    shell.state.screenFocus = "dialog/1";
    const Response state =
        channel.handle(Request{.method = "GET", .target = "/state", .headers = {}, .body = {}});
    expect(contains(state.body, "\"screen\":\"dialog\"") &&
               contains(state.body, "\"screenFocus\":\"dialog/1\""),
           "the state reports the toolkit's top screen and its focus");
}

void testAgentsNotAllowed() {
    FakeShell shell;
    FakeSignIn signIn;
    bool allowed = false;
    ControlChannel channel{shell, signIn, 0, "word", [&allowed] {
                               return allowed;
                           }};
    const auto withWord = [](Request request) {
        request.headers.push_back({opensu::app::controlTokenHeader, "word"});
        return request;
    };
    Request state = post("/state");
    state.method = "GET";
    const Response refused = channel.handle(state);
    expect(refused.status == 403 && contains(refused.body, "does not allow agents"),
           "with agents not allowed not even the state is answered");
    expect(channel.handle(withWord(post("/game/launch", "Hades"))).status == 403 &&
               channel.handle(withWord(post("/input", "a"))).status == 403 &&
               channel.handle(withWord(post("/settings", "{\"agentAccess\":true}"))).status ==
                   403 &&
               shell.commands.empty() && shell.pressed.empty(),
           "the token opens nothing, the switch itself included");
    expect(channel.handle(withWord(post("/game/play", "steam:1"))).status == 200 &&
               channel.handle(post("/game/play", "steam:1")).status == 403,
           "the player's own shortcut still plays, with the token");
    signIn.awaited = Store::Gog;
    expect(channel.handle(post("/signin/gog", "code")).status == 200,
           "the store's code openSU waits for still arrives");
    allowed = true;
    expect(channel.handle(state).status == 200, "allowed again, the state is answered");
}

void run() {
    testAgentsNotAllowed();
    testPointer();
    testKeysAndVolumeState();
    testState();
    testKeyboardInput();
    testSearchAndText();
    testSectionButtons();
    testStart();
    testComplete();
    testRefusals();
    testProbes();
}

} // namespace

int main() try {
    try {
        testToken();
        testTokenFile();
        run();
    } catch (const std::exception& error) {
        std::fprintf(stderr, "FAIL: unhandled exception: %s\n", error.what());
        return 1;
    }
    std::printf("control channel: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
