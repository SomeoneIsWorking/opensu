#include "retro_session.hpp"

#include <charconv>
#include <fstream>
#include <iterator>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "launch/process_table.hpp"
#include "lucent/http_client.h"
#include "lucent/log.h"

namespace opensu::app {
namespace {

constexpr std::string_view controlPrefix = "retro-";
/// A core that is still loading has no options to give.
constexpr std::chrono::seconds definitionsRetry{1};

/// The control file as JSON; null when it is missing or not whole.
nlohmann::json readControl(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return nullptr;
    }
    const std::string text{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
    return nlohmann::json::parse(text, nullptr, false);
}

/// The player's Rotate screen choice in a control file's `control`.
std::optional<bool> turnedIn(const nlohmann::json& control) {
    if (!control.is_object() || !control.contains("turned") || !control["turned"].is_boolean()) {
        return std::nullopt;
    }
    return control["turned"].get<bool>();
}

/// The shell a control file's name (`retro-<pid>-<launch>.json`) gives; 0 when it gives none.
launch::ProcessId shellOf(std::string_view name) {
    name.remove_prefix(controlPrefix.size());
    launch::ProcessId shell = 0;
    std::from_chars(name.data(), name.data() + name.size(), shell);
    return shell;
}

/// The settings file beside control file `control`.
std::filesystem::path settingsBeside(const std::filesystem::path& control) {
    std::filesystem::path file = control;
    file.replace_extension(".settings.json");
    return file;
}

} // namespace

RetroSession::RetroSession(std::filesystem::path directory) : directory_{std::move(directory)} {
}

std::string RetroSession::begin() {
    const std::lock_guard lock{mutex_};
    file_ = directory_ / (std::string{controlPrefix} + std::to_string(launch::ownProcessId()) +
                          "-" + std::to_string(launches_++) + ".json");
    port_.reset();
    definitions_.clear();
    askDefinitionsAt_ = {};
    std::error_code error;
    std::filesystem::remove(file_, error);
    std::filesystem::remove(settingsBeside(file_), error);
    return std::string{variable} + "=" + file_.string();
}

bool RetroSession::anotherShellRuns(launch::ProcessId shell) {
    return launch::table::available() &&
           launch::table::programOf(shell) == launch::table::programOf(launch::ownProcessId());
}

void RetroSession::closeLeftovers(const std::function<bool(launch::ProcessId)>& shellRuns) {
    const std::lock_guard lock{mutex_};
    const std::string own =
        std::string{controlPrefix} + std::to_string(launch::ownProcessId()) + "-";
    std::error_code error;
    std::vector<std::filesystem::path> leftovers;
    for (const auto& entry : std::filesystem::directory_iterator{directory_, error}) {
        const std::string name = entry.path().filename().string();
        if (name.starts_with(controlPrefix) && !name.starts_with(own) && name.ends_with(".json") &&
            !name.ends_with(".settings.json") && !shellRuns(shellOf(name))) {
            leftovers.push_back(entry.path());
        }
    }
    for (const std::filesystem::path& file : leftovers) {
        const nlohmann::json control = readControl(file);
        if (control.is_object() && control.contains("port") &&
            control["port"].is_number_unsigned()) {
            const auto at = control["port"].get<std::uint16_t>();
            lucent::http::FetchResult result;
            std::string failure;
            const bool saved = lucent::http::post_loopback(at, "/suspend", {}, result, failure) &&
                               result.status == 200;
            const bool quit = lucent::http::post_loopback(at, "/quit", {}, result, failure) &&
                              result.status == 200;
            lucent::info("retro",
                         "a game left running by an earlier " OPENSU_DISPLAY_NAME " ({}): {}, {}",
                         file.filename().string(), saved ? "saved" : "not saved",
                         quit ? "closed" : "not answering");
        }
        std::filesystem::remove(file, error);
        std::filesystem::remove(settingsBeside(file), error);
    }
}

std::filesystem::path RetroSession::settingsFile() {
    const std::lock_guard lock{mutex_};
    return file_.empty() ? std::filesystem::path{} : settingsBeside(file_);
}

std::string RetroSession::end() {
    const std::lock_guard lock{mutex_};
    if (file_.empty()) {
        return {};
    }
    const nlohmann::json control = readControl(file_);
    std::string failure;
    if (control.is_object() && control.contains("error") && control["error"].is_string()) {
        failure = control["error"].get<std::string>();
    }
    turned_ = turnedIn(control);
    std::error_code error;
    std::filesystem::remove(file_, error);
    std::filesystem::remove(settingsBeside(file_), error);
    file_.clear();
    port_.reset();
    definitions_.clear();
    askDefinitionsAt_ = {};
    return failure;
}

std::optional<bool> RetroSession::screenTurned() {
    const std::lock_guard lock{mutex_};
    return file_.empty() ? std::exchange(turned_, std::nullopt) : turnedIn(readControl(file_));
}

std::optional<std::uint16_t> RetroSession::port() {
    const std::lock_guard lock{mutex_};
    if (!port_ && !file_.empty()) {
        const nlohmann::json control = readControl(file_);
        if (control.is_object() && control.contains("port") &&
            control["port"].is_number_unsigned()) {
            port_ = control["port"].get<std::uint16_t>();
        }
    }
    return port_;
}

std::optional<std::uint16_t> RetroSession::netplayPort() {
    const std::lock_guard lock{mutex_};
    if (file_.empty()) {
        return std::nullopt;
    }
    const nlohmann::json control = readControl(file_);
    if (!control.is_object() || !control.contains("netplayPort") ||
        !control["netplayPort"].is_number_unsigned()) {
        return std::nullopt;
    }
    return control["netplayPort"].get<std::uint16_t>();
}

std::optional<RetroSession::Status> RetroSession::status() {
    const std::optional<std::uint16_t> at = port();
    if (!at) {
        return std::nullopt;
    }
    lucent::http::FetchResult result;
    std::string error;
    if (!lucent::http::get_loopback(*at, "/status", result, error) || result.status != 200) {
        return std::nullopt;
    }
    const nlohmann::json body = nlohmann::json::parse(result.body, nullptr, false);
    if (!body.is_object()) {
        return std::nullopt;
    }
    Status status{.core = body.value("core", std::string{}),
                  .rom = body.value("rom", std::string{}),
                  .frame = body.value("frame", std::uint64_t{0}),
                  .hasState = body.value("hasState", false),
                  .panel = body.value("panel", std::string{}),
                  .pictureWidth = body.value("pictureWidth", 0U),
                  .pictureHeight = body.value("pictureHeight", 0U),
                  .pictureAspect = body.value("pictureAspect", 0.0F),
                  .pictureNearest = body.value("pictureNearest", false),
                  .shown = body.value("shown", false),
                  .resumedFrom = std::nullopt,
                  .resumeRefused = body.value("resumeRefused", std::string{})};
    if (body.contains("resumedFrom") && body["resumedFrom"].is_number_integer()) {
        status.resumedFrom = std::chrono::system_clock::time_point{
            std::chrono::seconds{body["resumedFrom"].get<std::int64_t>()}};
    }
    return status;
}

void RetroSession::relay(const std::string& route, const std::string& body) {
    if (const std::string refused = post(route, body); !refused.empty()) {
        lucent::debug("retro", "{} not taken: {}", route, refused);
    }
}

std::string RetroSession::post(std::string_view target, const std::string& body) {
    const std::optional<std::uint16_t> at = port();
    if (!at) {
        return "the game has no control channel";
    }
    lucent::http::FetchResult result;
    std::string error;
    if (!lucent::http::post_loopback(*at, target, body, result, error)) {
        lucent::warn("retro", "POST {} to the runner failed: {}", target, error);
        return "the game does not answer";
    }
    if (result.status != 200) {
        return result.body.empty() ? "the game refused (" + std::to_string(result.status) + ")"
                                   : result.body;
    }
    return {};
}

std::optional<std::string> RetroSession::get(std::string_view target) {
    const std::optional<std::uint16_t> at = port();
    if (!at) {
        return std::nullopt;
    }
    lucent::http::FetchResult result;
    std::string error;
    if (!lucent::http::get_loopback(*at, target, result, error) || result.status != 200) {
        return std::nullopt;
    }
    return result.body;
}

std::optional<std::string> RetroSession::frame() {
    return get("/frame.png");
}

std::vector<RetroSession::CoreOption> RetroSession::options() {
    std::vector<CoreOption> out;
    const std::optional<std::string> body = get("/options");
    if (!body) {
        return out;
    }
    const nlohmann::json list = nlohmann::json::parse(*body, nullptr, false);
    if (!list.is_array()) {
        return out;
    }
    for (const nlohmann::json& entry : list) {
        if (!entry.is_object()) {
            continue;
        }
        CoreOption option{.definition = {.key = entry.value("key", std::string{}),
                                         .label = entry.value("label", std::string{}),
                                         .help = entry.value("info", std::string{}),
                                         .fallback = entry.value("default", std::string{}),
                                         .category = entry.value("category", std::string{})},
                          .value = entry.value("value", std::string{})};
        const nlohmann::json values = entry.value("values", nlohmann::json::array());
        const nlohmann::json labels = entry.value("labels", nlohmann::json::array());
        for (std::size_t at = 0; values.is_array() && at < values.size(); ++at) {
            if (!values[at].is_string()) {
                continue;
            }
            const std::string value = values[at].get<std::string>();
            const bool labelled = labels.is_array() && at < labels.size() && labels[at].is_string();
            option.definition.values.push_back(
                settings::SettingChoice{value, labelled ? labels[at].get<std::string>() : value});
        }
        if (option.definition.fallback.empty() && !option.definition.values.empty()) {
            option.definition.fallback = option.definition.values.front().key;
        }
        if (!option.definition.key.empty()) {
            out.push_back(std::move(option));
        }
    }
    return out;
}

std::vector<settings::CoreOptionDefinition> RetroSession::optionDefinitions() {
    if (!port()) {
        return {};
    }
    std::filesystem::path launch;
    {
        const std::lock_guard lock{mutex_};
        const auto now = std::chrono::steady_clock::now();
        if (!definitions_.empty() || now < askDefinitionsAt_) {
            return definitions_;
        }
        askDefinitionsAt_ = now + definitionsRetry;
        launch = file_;
    }
    std::vector<settings::CoreOptionDefinition> read;
    for (CoreOption& option : options()) {
        read.push_back(std::move(option.definition));
    }
    const std::lock_guard lock{mutex_};
    if (launch == file_) {
        definitions_ = read;
    }
    return read;
}

std::string RetroSession::setOption(const std::string& key, const std::string& value) {
    return post("/option", nlohmann::json{{"key", key}, {"value", value}}.dump());
}

std::string RetroSession::saveState() {
    return post("/state/save");
}

std::string RetroSession::loadState() {
    return post("/state/load");
}

std::string RetroSession::native() {
    return post("/native");
}

std::string RetroSession::reset() {
    return post("/reset");
}

std::string RetroSession::suspend() {
    return post("/suspend");
}

std::string RetroSession::hold(bool held) {
    return post(held ? "/hold" : "/release");
}

std::string RetroSession::setVideo(const settings::VideoSettings& video) {
    return post("/video", settings::videoJson(video));
}

RetroSession::Outcome RetroSession::perform(Command command) {
    std::string refused;
    std::string done;
    switch (command) {
    case Command::SaveState:
        refused = saveState();
        done = "State saved";
        break;
    case Command::LoadState:
        refused = loadState();
        done = "State loaded";
        break;
    case Command::Reset:
        refused = reset();
        done = "Game reset";
        break;
    case Command::TurnScreen:
        refused = post("/turn");
        done = "Screen rotated";
        break;
    }
    return refused.empty() ? Outcome{std::move(done), false} : Outcome{std::move(refused), true};
}

} // namespace opensu::app
