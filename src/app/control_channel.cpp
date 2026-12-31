#include "control_channel.hpp"

#include "control_token.hpp"

#include "input/key_names.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <optional>
#include <string>
#include <string_view>

#include "gpu2d/image/png_encoder.hpp"
#include "lucent/log.h"
#include "lucent/text.h"

namespace opensu::app {
namespace {

/// Why a request was refused, so a caller is told the difference between "you
/// asked for something that does not exist" and "the shell cannot do that now".
lucent::http::Response refuse(std::string reason) {
    return lucent::http::Response::text(400, "Bad Request", std::move(reason));
}

lucent::http::Response notFound(std::string_view what) {
    return lucent::http::Response::text(404, "Not Found", std::string{what});
}

lucent::http::Response serverError(std::string reason) {
    return lucent::http::Response::text(500, "Internal Server Error", std::move(reason));
}
/// A probe's answer as the caller gets it: its JSON on success, else its reason as text.
lucent::http::Response answered(ControlAnswer answer) {
    if (answer.status == 200) {
        return lucent::http::Response::json(200, "OK", std::move(answer.body));
    }
    const char* reason = answer.status == 404   ? "Not Found"
                         : answer.status == 409 ? "Conflict"
                         : answer.status == 503 ? "Service Unavailable"
                                                : "Bad Request";
    return lucent::http::Response::text(answer.status, reason, std::move(answer.body));
}
/// The probe each `POST` route names, with whether its body is required.
struct ProbeRoute {
    std::string_view path;
    ControlCommand::Kind kind;
    bool needsBody;
};
constexpr ProbeRoute probeRoutes[] = {
    {"/game/launch", ControlCommand::Kind::LaunchGame, true},
    {"/game/play", ControlCommand::Kind::PlayGame, true},
    {"/game/add", ControlCommand::Kind::AddGame, true},
    {"/game/close", ControlCommand::Kind::CloseGame, false},
    {"/game/suspend", ControlCommand::Kind::SuspendGame, true},
    {"/game/front", ControlCommand::Kind::FrontGame, true},
    {"/details/open", ControlCommand::Kind::OpenDetails, true},
    {"/details/settings", ControlCommand::Kind::OpenGameSettings, true},
    {"/details/row", ControlCommand::Kind::DetailsRow, true},
    {"/game/setting", ControlCommand::Kind::GameSetting, true},
    {"/search", ControlCommand::Kind::Search, false},
    {"/search/close", ControlCommand::Kind::SearchClose, false},
    {"/settings/open", ControlCommand::Kind::OpenSettings, true},
    {"/updates/open", ControlCommand::Kind::OpenUpdates, true},
    {"/themes/open", ControlCommand::Kind::OpenThemes, false},
    {"/friends/open", ControlCommand::Kind::OpenFriends, false},
    {"/giveaways/open", ControlCommand::Kind::OpenGiveaways, false},
    {"/install/on", ControlCommand::Kind::InstallOn, true},
    {"/install/cancel", ControlCommand::Kind::InstallOnCancel, true},
    {"/install/games", ControlCommand::Kind::InstallGames, true},
    {"/screen/pick", ControlCommand::Kind::ScreenPick, true},
    {"/look/answer", ControlCommand::Kind::LookAnswer, true},
    {"/library/add", ControlCommand::Kind::LibraryAdd, true},
    {"/library/configure", ControlCommand::Kind::LibraryConfigure, true},
    {"/wizard/pick", ControlCommand::Kind::WizardPick, true},
    {"/quick/open", ControlCommand::Kind::OpenQuickSettings, false},
    {"/quick/row", ControlCommand::Kind::QuickRow, true},
    {"/guide/pick", ControlCommand::Kind::GuidePick, true},
    {"/keyboard/type", ControlCommand::Kind::KeyboardType, true},
    {"/keyboard/settings", ControlCommand::Kind::KeyboardSettings, true},
    {"/mapping/open", ControlCommand::Kind::MappingOpen, true},
    {"/mapping/pick", ControlCommand::Kind::MappingPick, true},
    {"/browser/open", ControlCommand::Kind::BrowserOpen, true},
    {"/browser/close", ControlCommand::Kind::BrowserClose, false},
    {"/covers/web", ControlCommand::Kind::CoversWeb, false},
    {"/folder/open", ControlCommand::Kind::FolderOpen, true},
    {"/folder/pick", ControlCommand::Kind::FolderPick, true},
    {"/mods/add", ControlCommand::Kind::ModsAdd, true},
    {"/menu/pick", ControlCommand::Kind::MenuPick, true},
    {"/tab", ControlCommand::Kind::TabShow, true},
    {"/idle", ControlCommand::Kind::IdleDelays, true},
    {"/screen/off", ControlCommand::Kind::ScreenOff, false},
    {"/screen/on", ControlCommand::Kind::ScreenOn, false},
};

/// Quotes a JSON string, including the control characters a title may contain.
std::string jsonString(std::string_view text) {
    std::string out;
    out.reserve(text.size() + 2);
    out.push_back('"');
    for (const char c : text) {
        switch (c) {
        case '"':
            out.append("\\\"");
            break;
        case '\\':
            out.append("\\\\");
            break;
        case '\n':
            out.append("\\n");
            break;
        case '\r':
            out.append("\\r");
            break;
        case '\t':
            out.append("\\t");
            break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                std::array<char, 8> escape{};
                std::snprintf(escape.data(), escape.size(), "\\u%04x",
                              static_cast<unsigned char>(c));
                out.append(escape.data());
            } else {
                out.push_back(c);
            }
        }
    }
    out.push_back('"');
    return out;
}

/// `text` without the whitespace around it.
std::string_view trimmed(std::string_view text) {
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.back())) != 0) {
        text.remove_suffix(1);
    }
    while (!text.empty() && std::isspace(static_cast<unsigned char>(text.front())) != 0) {
        text.remove_prefix(1);
    }
    return text;
}

/// `move 640 400`, `click 640 400`, `tap 640 400`, `down 640 400 right`, `up 640 400 right` or
/// `wheel 640 400 -1` (with a sideways amount after it, `wheel 640 400 0 0.5`), or nothing for
/// another body.
std::optional<PointerInjection> pointerNamed(std::string_view body) {
    std::array<std::string_view, 5> words{};
    std::size_t count = 0;
    while (!body.empty() && count < words.size()) {
        const std::size_t space = body.find(' ');
        words.at(count++) = body.substr(0, space);
        body = trimmed(body.substr(std::min(space, body.size())));
    }
    if (!body.empty() || count < 3) {
        return std::nullopt;
    }
    const auto number = [](std::string_view word) -> std::optional<float> {
        float value = 0.0f;
        const auto [end, error] =
            lucent::text::from_chars_real(word.data(), word.data() + word.size(), value);
        if (word.empty() || error != std::errc{} || end != word.data() + word.size()) {
            return std::nullopt;
        }
        return value;
    };
    const std::optional<float> x = number(words[1]);
    const std::optional<float> y = number(words[2]);
    if (!x || !y) {
        return std::nullopt;
    }
    PointerInjection pointer{.kind = PointerInjection::Kind::Move, .x = *x, .y = *y};
    if (words[0] == "move" && count == 3) {
        return pointer;
    }
    if (words[0] == "nudge" && count == 3) {
        pointer.kind = PointerInjection::Kind::Nudge;
        return pointer;
    }
    if (words[0] == "click" && count == 3) {
        pointer.kind = PointerInjection::Kind::Click;
        return pointer;
    }
    if (words[0] == "tap" && count == 3) {
        pointer.kind = PointerInjection::Kind::Tap;
        return pointer;
    }
    if (count == 3 &&
        (words[0] == "finger-down" || words[0] == "finger-move" || words[0] == "finger-up")) {
        pointer.kind = words[0] == "finger-down"   ? PointerInjection::Kind::FingerDown
                       : words[0] == "finger-move" ? PointerInjection::Kind::FingerMove
                                                   : PointerInjection::Kind::FingerUp;
        return pointer;
    }
    if ((words[0] == "down" || words[0] == "up") && count == 4) {
        pointer.kind =
            words[0] == "down" ? PointerInjection::Kind::Down : PointerInjection::Kind::Up;
        if (words[3] == "left") {
            pointer.button = PointerInjection::Button::Left;
        } else if (words[3] == "middle") {
            pointer.button = PointerInjection::Button::Middle;
        } else if (words[3] == "right") {
            pointer.button = PointerInjection::Button::Right;
        } else {
            return std::nullopt;
        }
        return pointer;
    }
    if (words[0] == "wheel" && (count == 4 || count == 5)) {
        const std::optional<float> notches = number(words[3]);
        const std::optional<float> sideways = count == 5 ? number(words[4]) : 0.0f;
        if (!notches || !sideways) {
            return std::nullopt;
        }
        pointer.kind = PointerInjection::Kind::Wheel;
        pointer.wheel = *notches;
        pointer.sideways = *sideways;
        return pointer;
    }
    return std::nullopt;
}

/// `1500ms` as a hold of at most `longestHold`, or nothing for another word.
std::optional<std::chrono::milliseconds> holdNamed(std::string_view word) {
    constexpr std::string_view unit = "ms";
    if (!word.ends_with(unit)) {
        return std::nullopt;
    }
    const std::string_view digits = word.substr(0, word.size() - unit.size());
    long long count = 0;
    const auto [end, error] = std::from_chars(digits.data(), digits.data() + digits.size(), count);
    if (digits.empty() || error != std::errc{} || end != digits.data() + digits.size() ||
        std::chrono::milliseconds{count} > longestHold) {
        return std::nullopt;
    }
    return std::chrono::milliseconds{count};
}

std::string jsonSnapshot(const ShellSnapshot& snapshot) {
    std::string out{"{"};
    const auto number = [&out](std::string_view key, std::size_t value, bool last = false) {
        out.append("\"").append(key).append("\":").append(std::to_string(value));
        out.append(last ? "}" : ",");
    };
    const auto text = [&out](std::string_view key, std::string_view value, bool last = false) {
        out.append("\"").append(key).append("\":").append(jsonString(value));
        out.append(last ? "}" : ",");
    };
    const auto flag = [&out](std::string_view key, bool value, bool last = false) {
        out.append("\"").append(key).append("\":").append(value ? "true" : "false");
        out.append(last ? "}" : ",");
    };

    number("games", snapshot.games);
    number("installed", snapshot.installed);
    number("artworkPending", snapshot.artworkPending);
    number("imagesPending", snapshot.imagesPending);
    number("worstFrameUs", snapshot.worstFrameUs);
    number("framesDrawn", snapshot.framesDrawn);
    number("focusIndex", snapshot.focusIndex);
    number("page", snapshot.page);
    number("pageCount", snapshot.pageCount);
    text("focusedId", snapshot.focusedId);
    text("focusedTitle", snapshot.focusedTitle);
    text("section", snapshot.section);
    text("tabs", snapshot.tabs);
    text("interfaceStyle", snapshot.interfaceStyle);
    flag("searchOpen", snapshot.searchOpen);
    text("searchText", snapshot.searchText);
    flag("contextMenuOpen", snapshot.contextMenuOpen);
    flag("detailsOpen", snapshot.detailsOpen);
    flag("settingsOpen", snapshot.settingsOpen);
    flag("folderPickerOpen", snapshot.folderPickerOpen);
    flag("capturingShortcut", snapshot.capturingShortcut);
    text("mapping", snapshot.mapping);
    text("mappingFocus", snapshot.mappingFocus);
    text("mappingTab", snapshot.mappingTab);
    text("padCheck", snapshot.padCheck);
    number("volumePercent", snapshot.volumePercent);
    flag("volumeMuted", snapshot.volumeMuted);
    flag("volumeShown", snapshot.volumeShown);
    text("chordHint", snapshot.chordHint);
    number("uiScale", snapshot.uiScale);
    number("iconSize", snapshot.iconSize);
    text("breadcrumb", snapshot.breadcrumb);
    text("shelf", snapshot.shelf);
    flag("shelfFlat", snapshot.shelfFlat);
    text("status", snapshot.status);
    text("toast", snapshot.toast);
    flag("toastIsError", snapshot.toastIsError);
    flag("libraryLoading", snapshot.libraryLoading);
    flag("launching", snapshot.launching);
    flag("inGame", snapshot.inGame);
    flag("libraryOverGame", snapshot.libraryOverGame);
    text("gameId", snapshot.gameId);
    text("gameIds", snapshot.gameIds);
    text("suspended", snapshot.suspended);
    flag("guideMenuOpen", snapshot.guideMenuOpen);
    flag("edgeGuide", snapshot.edgeGuide);
    text("screen", snapshot.screen);
    text("screenFocus", snapshot.screenFocus);
    text("lookQuestion", snapshot.lookQuestion);
    flag("downloadsOpen", snapshot.downloadsOpen);
    out.append("\"downloads\":[");
    for (std::size_t i = 0; i < snapshot.downloads.size(); ++i) {
        const DownloadLine& line = snapshot.downloads[i];
        out.append(i == 0 ? "{" : ",{");
        text("key", line.key);
        text("title", line.title);
        text("source", line.source);
        text("state", line.state);
        text("figures", line.figures);
        out.append("\"percent\":")
            .append(line.percent ? std::to_string(*line.percent) : std::string{"null"})
            .append("}");
    }
    out.append("],\"gameWindows\":[");
    for (std::size_t i = 0; i < snapshot.gameWindows.size(); ++i) {
        const GameWindowLine& line = snapshot.gameWindows[i];
        out.append(i == 0 ? "{" : ",{");
        text("program", line.program);
        text("title", line.title);
        text("kind", line.kind);
        number("width", line.width);
        number("height", line.height);
        out.append("\"main\":").append(line.main ? "true}" : "false}");
    }
    out.append("],\"elsewhere\":[");
    for (std::size_t i = 0; i < snapshot.elsewhere.size(); ++i) {
        const ElsewhereLine& line = snapshot.elsewhere[i];
        out.append(i == 0 ? "{" : ",{");
        text("device", line.device);
        text("game", line.game);
        text("title", line.title);
        text("state", line.state);
        text("note", line.note);
        flag("away", line.away);
        out.append("\"percent\":")
            .append(line.percent ? std::to_string(*line.percent) : std::string{"null"})
            .append("}");
    }
    out.append("],\"installers\":[");
    for (std::size_t i = 0; i < snapshot.installers.size(); ++i) {
        const InstallerLine& line = snapshot.installers[i];
        out.append(i == 0 ? "{" : ",{");
        text("device", line.device);
        out.append("\"games\":")
            .append(line.games ? std::to_string(*line.games) : std::string{"null"})
            .append("}");
    }
    out.append("],");
    number("nightLightKelvin", snapshot.nightLightKelvin);
    flag("nightLightShown", snapshot.nightLightShown);
    flag("screenOff", snapshot.screenOff);
    text("steam", snapshot.steam);
    text("launchers", snapshot.launchers);
    text("inputDevice", snapshot.inputDevice);
    flag("pointing", snapshot.pointing);
    flag("lanOn", snapshot.lanOn);
    number("lanSeen", snapshot.lanSeen);
    number("lanPaired", snapshot.lanPaired);
    text("lanCode", snapshot.lanCode);
    text("onlineStep", snapshot.onlineStep);
    text("onlineCode", snapshot.onlineCode);
    text("lanImport", snapshot.lanImport);
    text("lanSaves", snapshot.lanSaves);
    text("profile", snapshot.profile);
    number("profiles", snapshot.profiles);
    text("remotePlay", snapshot.remotePlay);
    text("remotePeer", snapshot.remotePeer);
    number("remoteGuests", snapshot.remoteGuests);
    number("remoteHeld", snapshot.remoteHeld);
    text("remoteAsk", snapshot.remoteAsk);
    number("remoteRoundTripUs", snapshot.remoteRoundTripUs);
    number("remoteBytesPerSecond", snapshot.remoteBytesPerSecond);
    text("remoteVideo", snapshot.remoteVideo);
    text("remoteAudio", snapshot.remoteAudio, true);
    return out;
}

} // namespace

ControlChannel::ControlChannel(ControlTarget& target, SignInService& signIn, std::uint16_t port,
                               std::string token, std::function<bool()> agentsAllowed)
    : target_{target}, signIn_{signIn}, token_{std::move(token)},
      agentsAllowed_{std::move(agentsAllowed)},
      server_{lucent::http::ServerOptions{.port = port,
                                          .listen_scope = lucent::http::ListenScope::Loopback},
              [this](const lucent::http::Request& request) {
                  return handle(request);
              }} {
}

ControlChannel::~ControlChannel() {
    stop();
}

bool ControlChannel::start() {
    if (!server_.start()) {
        // The shell is the product. A diagnostic channel that cannot bind is an
        // error worth reporting, not a reason to refuse to start.
        lucent::error("control", "could not bind the control channel on port {}", server_.port());
        return false;
    }
    lucent::info("control", "control channel on http://127.0.0.1:{}/ (loopback only)",
                 server_.port());
    return true;
}

void ControlChannel::stop() {
    if (server_.running()) {
        server_.stop();
    }
}

std::uint16_t ControlChannel::port() const noexcept {
    return server_.port();
}

bool ControlChannel::awaited(std::string_view path) const {
    return (path == "/signin/gog" && signIn_.awaitsCode(Store::Gog)) ||
           (path == "/signin/epic" && signIn_.awaitsCode(Store::Epic));
}

bool ControlChannel::open(const lucent::http::Request& request) const {
    // The browser extension has no file to read: it is let in while openSU waits for its code, so
    // nobody else can sign the player in to an account of theirs.
    return request.path() == "/state" || awaited(request.path());
}

bool ControlChannel::playersOwn(const lucent::http::Request& request) const {
    const std::string_view path = request.path();
    return path == "/game/play" || path == "/game/add" || awaited(path);
}

lucent::http::Response ControlChannel::handle(const lucent::http::Request& request) {
    const std::string_view path = request.path();
    if (agentsAllowed_ && !agentsAllowed_() && !playersOwn(request)) {
        return lucent::http::Response::text(403, "Forbidden",
                                            "the player does not allow agents on this device now; "
                                            "only they can, in " OPENSU_DISPLAY_NAME "'s Settings");
    }
    if (!token_.empty() && !open(request) && request.header(controlTokenHeader) != token_) {
        return lucent::http::Response::text(403, "Forbidden",
                                            "the " + std::string{controlTokenHeader} +
                                                " header must hold the word in openSU's "
                                                "control token file");
    }

    if (path == "/state") {
        if (request.method != "GET") {
            return refuse("GET only");
        }
        return lucent::http::Response::json(200, "OK", jsonSnapshot(target_.snapshot()));
    }

    if (path == "/input") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // The body is the button name, so a caller can drive the shell with
        // `curl -d left`, with no JSON to parse on either side.
        const std::string_view body = trimmed(request.body);
        const std::size_t space = body.find_first_of(" \t");
        const std::string_view name = body.substr(0, space);
        // Optional words after it: `keyboard` or `remote` says what the press came from, `stick`
        // that its directions are the left stick's, and `800ms` holds the buttons that long before
        // they are released.
        input::Device device = input::Device::Pad;
        bool stick = false;
        std::chrono::milliseconds hold{0};
        std::string_view rest = trimmed(body.substr(std::min(space, body.size())));
        while (!rest.empty()) {
            const std::size_t end = std::min(rest.find_first_of(" \t"), rest.size());
            const std::string_view word = rest.substr(0, end);
            if (word == "keyboard") {
                device = input::Device::KeyboardMouse;
            } else if (word == "remote") {
                device = input::Device::Remote;
            } else if (word == "stick") {
                stick = true;
            } else if (const std::optional<std::chrono::milliseconds> held = holdNamed(word)) {
                hold = *held;
            } else {
                return refuse("the words after a button are \"keyboard\", \"remote\", \"stick\" "
                              "and a hold up to " +
                              std::to_string(longestHold.count()) + "ms");
            }
            rest = trimmed(rest.substr(end));
        }
        if (name.empty()) {
            return refuse("body must name a button: up down left right a b x y l1 r1 select start "
                          "guide search, or buttons held together: guide+a");
        }
        // `guide+a` holds Guide while A is tapped: a chord.
        std::vector<gamepad::Button> buttons;
        for (std::size_t from = 0; from != std::string_view::npos;) {
            const std::size_t plus = name.find('+', from);
            const std::string_view part = name.substr(from, plus - from);
            const gamepad::Button button = gamepad::buttonNamed(part);
            if (button == gamepad::Button::None) {
                return refuse("unknown button \"" + std::string{part} + "\"");
            }
            buttons.push_back(button);
            from = plus == std::string_view::npos ? plus : plus + 1;
        }
        target_.inject(buttons, device, hold, stick);
        lucent::info("control", "injected {}", name);
        return lucent::http::Response::json(200, "OK", "{\"injected\":" + jsonString(name) + "}");
    }

    if (path == "/key") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // A key combination as the keyboard would press it: `ctrl+up`, `shift+tab`, `f9`.
        const std::optional<input::Combo> combo = input::comboNamed(trimmed(request.body));
        if (!combo) {
            return refuse("body must name a key, with optional ctrl+ and shift+: ctrl+up, f9");
        }
        target_.injectKey(*combo);
        return lucent::http::Response::json(
            200, "OK", "{\"pressed\":" + jsonString(input::describe(*combo)) + "}");
    }

    if (path == "/pointer") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        const std::optional<PointerInjection> pointer = pointerNamed(trimmed(request.body));
        if (!pointer) {
            return refuse(
                "body must be move X Y, nudge DX DY, click X Y, tap X Y, down X Y BUTTON, "
                "up X Y BUTTON or wheel X Y NOTCHES [SIDEWAYS], BUTTON left, middle or "
                "right");
        }
        target_.injectPointer(*pointer);
        return lucent::http::Response::json(200, "OK",
                                            "{\"pointer\":" + jsonString(request.body) + "}");
    }

    if (path == "/remote/link") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // A slow link for a test run: the bits a second the guest receives, 0 for no cap.
        const std::string_view digits = trimmed(request.body);
        std::uint64_t bitsPerSecond = 0;
        const auto [end, error] =
            std::from_chars(digits.data(), digits.data() + digits.size(), bitsPerSecond);
        if (digits.empty() || error != std::errc{} || end != digits.data() + digits.size()) {
            return refuse("body must be the bits a second the link carries, 0 for no cap");
        }
        if (!target_.capRemoteLink(bitsPerSecond)) {
            return lucent::http::Response::json(409, "Conflict",
                                                "{\"error\":\"a link cap is for hidden runs\"}");
        }
        return lucent::http::Response::json(200, "OK",
                                            "{\"cap\":" + std::to_string(bitsPerSecond) + "}");
    }

    if (path == "/remote/end") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        target_.endRemotePlay();
        return lucent::http::Response::json(200, "OK", "{\"ending\":true}");
    }

    if (path == "/record") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // `FPS PATH`: the shell's frames, raw RGBA, written to PATH (a named pipe a tool encodes
        // from, or a file) at FPS a second.
        const std::string_view body = trimmed(request.body);
        const std::size_t space = body.find(' ');
        int fps = 0;
        const std::string_view digits = body.substr(0, space);
        const auto [end, error] =
            std::from_chars(digits.data(), digits.data() + digits.size(), fps);
        const std::string_view file =
            space == std::string_view::npos ? std::string_view{} : trimmed(body.substr(space + 1));
        if (error != std::errc{} || end != digits.data() + digits.size() || fps < 1 || fps > 240 ||
            file.empty()) {
            return refuse(
                "body must be FPS PATH: frames a second, 1 to 240, and the file to write");
        }
        const std::optional<RecordStarted> started =
            target_.startRecord(RecordRequest{std::filesystem::path{std::string{file}}, fps});
        if (!started) {
            return lucent::http::Response::json(409, "Conflict",
                                                "{\"error\":\"a record runs already, or no frame "
                                                "could be drawn\"}");
        }
        return lucent::http::Response::json(
            200, "OK",
            "{\"width\":" + std::to_string(started->width) + ",\"height\":" +
                std::to_string(started->height) + ",\"fps\":" + std::to_string(started->fps) +
                ",\"startedMicros\":" + std::to_string(started->startedMicros) + "}");
    }

    if (path == "/record/stop") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        const std::optional<RecordTotals> totals = target_.stopRecord();
        if (!totals) {
            return lucent::http::Response::json(409, "Conflict", "{\"error\":\"no record runs\"}");
        }
        return lucent::http::Response::json(
            200, "OK",
            "{\"frames\":" + std::to_string(totals->frames) + ",\"repeated\":" +
                std::to_string(totals->repeated) + ",\"error\":" + jsonString(totals->error) + "}");
    }

    if (path == "/text") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // What a physical keyboard would type, for the search field.
        target_.typeText(request.body);
        return lucent::http::Response::json(200, "OK",
                                            "{\"typed\":" + jsonString(request.body) + "}");
    }

    if (path == "/clipboard") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        // What a player copied elsewhere. It may stand in for a key, so it is not echoed or logged.
        target_.setClipboard(request.body);
        return lucent::http::Response::json(200, "OK", "{\"clipboard\":true}");
    }

    if (path == "/frame.png" || path == "/remote/frame.png" || path == "/frame.rgba") {
        if (request.method != "GET") {
            return refuse("GET only");
        }
        const FrameKind kind = path == "/remote/frame.png" ? FrameKind::Remote : FrameKind::Shell;
        FramePixels frame;
        if (!target_.captureFrame(kind, frame)) {
            return serverError(kind == FrameKind::Shell ? "could not render a frame"
                                                        : "no remote play picture");
        }
        if (path == "/frame.rgba") {
            // Unencoded, for a recording that grabs frames faster than PNG compresses them.
            lucent::http::Response response = lucent::http::Response::binary(
                200, "OK", "application/octet-stream",
                std::string(frame.pixels.rgba.begin(), frame.pixels.rgba.end()));
            response.headers.push_back({"X-OpenSU-Width", std::to_string(frame.pixels.width)});
            response.headers.push_back({"X-OpenSU-Height", std::to_string(frame.pixels.height)});
            return response;
        }
        // On the server's thread, so the loop does not wait for the encode.
        std::string error;
        std::string png =
            gpu2d::image::encodePng(frame.pixels.rgba, static_cast<unsigned>(frame.pixels.width),
                                    static_cast<unsigned>(frame.pixels.height), error);
        if (png.empty()) {
            return serverError("could not encode the frame: " + error);
        }
        lucent::http::Response response =
            lucent::http::Response::binary(200, "OK", "image/png", std::move(png));
        if (kind == FrameKind::Remote) {
            response.headers.push_back({"X-OpenSU-Frame", std::to_string(frame.number)});
        }
        return response;
    }

    // Probes: what the shell does by name, without walking its screens with presses.
    for (const ProbeRoute& probe : probeRoutes) {
        if (path != probe.path) {
            continue;
        }
        if (request.method != "POST") {
            return refuse("POST only");
        }
        std::string argument{trimmed(request.body)};
        if (probe.needsBody && argument.empty()) {
            return refuse("the body names what " + std::string{probe.path} + " acts on");
        }
        return answered(target_.run({.kind = probe.kind, .argument = std::move(argument)}));
    }
    if (path == "/settings") {
        if (request.method == "GET") {
            return answered(target_.run({.kind = ControlCommand::Kind::GetSettings}));
        }
        if (request.method == "POST") {
            return answered(target_.run({.kind = ControlCommand::Kind::SetSettings,
                                         .argument = std::string{trimmed(request.body)}}));
        }
        return refuse("GET or POST");
    }

    if (path == "/files/request") {
        if (request.method == "GET") {
            return answered(target_.run({.kind = ControlCommand::Kind::GetFileRequest}));
        }
        if (request.method == "POST") {
            return answered(target_.run({.kind = ControlCommand::Kind::AnswerFileRequest,
                                         .argument = std::string{trimmed(request.body)}}));
        }
        return refuse("GET or POST");
    }

    if (path == "/folders") {
        if (request.method == "GET") {
            return answered(target_.run({.kind = ControlCommand::Kind::GetFolders}));
        }
        if (request.method == "POST") {
            return answered(target_.run({.kind = ControlCommand::Kind::ChangeFolders,
                                         .argument = std::string{trimmed(request.body)}}));
        }
        return refuse("GET or POST");
    }

    if (path == "/quit") {
        if (request.method != "POST") {
            return refuse("POST only");
        }
        target_.requestClose();
        return lucent::http::Response::json(200, "OK", "{\"closing\":true}");
    }

    if (path.starts_with("/signin/")) {
        return signIn(request);
    }

    return notFound("no route " + std::string{path});
}

lucent::http::Response ControlChannel::signIn(const lucent::http::Request& request) {
    if (request.method != "POST") {
        return refuse("POST only");
    }
    std::string_view route = request.path().substr(std::string_view{"/signin/"}.size());
    const bool start = route.ends_with("/start");
    if (start) {
        route.remove_suffix(std::string_view{"/start"}.size());
    }
    Store store{};
    if (route == "gog") {
        store = Store::Gog;
    } else if (route == "epic") {
        store = Store::Epic;
    } else {
        return notFound("no store " + std::string{route});
    }
    if (start) {
        return answered(target_.run(
            {.kind = ControlCommand::Kind::SignInStart, .argument = std::string{route}}));
    }
    const std::string label{name(store)};
    const std::string_view code = trimmed(request.body);
    if (!isAuthorizationCode(code)) {
        return refuse("body must be the authorization code");
    }
    const SignInResult result = signIn_.complete(store, code);
    if (result.ok) {
        target_.requestCatalogReload(result.message);
    }
    return lucent::http::Response::json(result.ok ? 200 : 502, result.ok ? "OK" : "Bad Gateway",
                                        "{\"ok\":" + std::string{result.ok ? "true" : "false"} +
                                            ",\"store\":" + jsonString(label) +
                                            ",\"message\":" + jsonString(result.message) + "}");
}

} // namespace opensu::app