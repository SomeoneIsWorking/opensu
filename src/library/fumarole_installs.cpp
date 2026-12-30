#include "fumarole_installs.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "lucent/log.h"
#include <nlohmann/json.hpp>

#include "launch/command.hpp"
#include "library/game_builds.hpp"
#include "library/store_builds.hpp"

namespace opensu::library::fumarole {

namespace fs = std::filesystem;

namespace {

/// What went wrong in a failed fumarole run, in its own words: its last error line, else its
/// last line, else its exit status.
std::string failureOf(const std::optional<launch::Captured>& result) {
    if (!result) {
        return "fumarole could not be run";
    }
    std::string_view errors = result->errors;
    std::string_view last;
    while (!errors.empty()) {
        const std::size_t end = errors.find('\n');
        const std::string_view line = errors.substr(0, end);
        if (const std::optional<std::string> error = installFailure(line)) {
            return *error;
        }
        if (!line.empty()) {
            last = line;
        }
        errors.remove_prefix(end == std::string_view::npos ? errors.size() : end + 1);
    }
    if (!last.empty()) {
        return std::string{last};
    }
    return "fumarole exited with status " + std::to_string(result->status);
}

/// `args` run with fumarole logged on to Steam, its stderr kept apart from what it prints. Throws
/// `SignInRefused`.
std::optional<launch::Captured> loggedOn(const Installs& installs,
                                         const std::vector<std::string>& args) {
    std::optional<launch::Captured> result =
        launch::runCaptured(installs.program.string(), args, launch::CaptureErrors::Apart);
    if (result && result->status == signInsRefusedStatus) {
        throw SignInRefused{signInsRefusedWords, false};
    }
    if (result && result->status == signInEndedStatus) {
        throw SignInRefused{failureOf(result), true};
    }
    return result;
}

/// The launch options `updates --json` gives an install: `[{"key": "0", "description": ""}]`.
std::vector<StartRoute> routesIn(const nlohmann::json& options) {
    std::vector<StartRoute> routes;
    if (!options.is_array() || options.size() < 2) {
        return routes;
    }
    for (const nlohmann::json& option : options) {
        const std::string label = option.value("description", "");
        routes.push_back({.label = label.empty() ? "Play" : label,
                          .pick = {"--option", option.value("key", "")}});
    }
    return routes;
}

} // namespace

std::string olderWords(const fs::path& program) {
    return "openSU reads Steam through a program called fumarole, and the one at " +
           program.string() + " is older than this openSU. Update it.";
}

Installs Installs::find(const config::Config& config) {
    return Installs{.program = config.fumarole.empty()
                                   ? launch::resolveExecutable("fumarole", config.executablePath)
                                   : config.fumarole,
                    .dataDir = config.fumaroleDataDir};
}

std::vector<Game> Installs::games(std::string* listing) const {
    if (program.empty()) {
        return {};
    }
    const std::optional<launch::Captured> result =
        launch::runCaptured(program.string(), {"installed", "--json"});
    if (!result || result->status != 0) {
        lucent::error("library", "fumarole could not list its installs");
        return {};
    }
    if (listing != nullptr) {
        *listing = result->output;
    }
    try {
        return parseInstalled(result->output, program);
    } catch (const std::runtime_error& error) {
        lucent::error("library", "fumarole's installs list is unreadable: {}", error.what());
        return {};
    }
}

std::optional<std::vector<InstallUpdate>> Installs::updates() const {
    if (program.empty()) {
        return std::nullopt;
    }
    const std::optional<launch::Captured> result = loggedOn(*this, {"updates", "--json"});
    if (!result || result->status != 0) {
        lucent::warn("library", "fumarole could not check for updates: {}", failureOf(result));
        return std::nullopt;
    }
    try {
        return parseUpdates(result->output);
    } catch (const std::runtime_error& error) {
        lucent::error("library", "fumarole's update check is unreadable: {}", error.what());
        return std::nullopt;
    }
}

std::vector<InstallUpdate> parseUpdates(std::string_view text) {
    const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);
    if (!list.is_array()) {
        throw std::runtime_error{"not a JSON array"};
    }
    std::vector<InstallUpdate> updates;
    for (const nlohmann::json& install : list) {
        const auto app = install.find("app_id");
        const auto path = install.find("path");
        const auto behind = install.find("update");
        if (!install.is_object() || app == install.end() || !app->is_number_unsigned() ||
            path == install.end() || !path->is_string() || behind == install.end() ||
            !behind->is_boolean()) {
            continue;
        }
        updates.push_back({.appId = std::to_string(app->get<std::uint64_t>()),
                           .folder = path->get<std::string>(),
                           .behind = behind->get<bool>(),
                           .routes = routesIn(install.value("launch", nlohmann::json{}))});
    }
    return updates;
}

AccountLibrary Installs::library() const {
    if (program.empty()) {
        return {};
    }
    const std::optional<launch::Captured> result = loggedOn(*this, {"library", "--json"});
    if (result && result->status == unknownCommandStatus) {
        throw TooOld{program};
    }
    if (!result || result->status != 0) {
        if (!account()) {
            throw SignedOut{};
        }
        throw std::runtime_error{"fumarole could not list the account's games: " +
                                 failureOf(result)};
    }
    try {
        const nlohmann::json both = nlohmann::json::parse(result->output, nullptr, false);
        if (!both.is_object() || !both.contains("owned") || !both.contains("updates")) {
            throw std::runtime_error{"not an object with owned and updates"};
        }
        std::string list = both["owned"].dump();
        std::vector<Game> games = parseOwned(list);
        return AccountLibrary{.owned = std::move(games),
                              .ownedList = std::move(list),
                              .updates = parseUpdates(both["updates"].dump())};
    } catch (const std::runtime_error& error) {
        throw std::runtime_error{std::string{"fumarole's list of the account's games is "
                                             "unreadable: "} +
                                 error.what()};
    }
}

std::optional<std::string> Installs::account() const {
    if (program.empty()) {
        return std::nullopt;
    }
    std::optional<launch::Captured> status =
        launch::runCaptured(program.string(), {"auth", "--status"});
    if (!status || status->status != 0) {
        return std::nullopt;
    }
    while (!status->output.empty() && status->output.back() == '\n') {
        status->output.pop_back();
    }
    return std::move(status->output);
}

std::optional<std::string> Installs::webLogin() const {
    if (program.empty()) {
        return std::nullopt;
    }
    const std::optional<launch::Captured> result = loggedOn(*this, {"web-session"});
    if (!result || result->status != 0) {
        lucent::info("fumarole", "no Steam web login: {}", failureOf(result));
        return std::nullopt;
    }
    const nlohmann::json session = nlohmann::json::parse(result->output, nullptr, false);
    const auto login = session.is_object() ? session.find("steamLoginSecure") : session.end();
    if (!session.is_object() || login == session.end() || !login->is_string() ||
        login->get_ref<const std::string&>().empty()) {
        lucent::warn("fumarole", "web-session printed no web login");
        return std::nullopt;
    }
    return login->get<std::string>();
}

std::optional<std::string> Installs::exportedLogin(std::string& why) const {
    if (program.empty()) {
        why = "fumarole is not installed here";
        return std::nullopt;
    }
    std::optional<launch::Captured> result =
        launch::runCaptured(program.string(), {"auth", "--export"});
    if (!result || result->status != 0) {
        why = "it is not signed in to Steam";
        return std::nullopt;
    }
    while (!result->output.empty() && result->output.back() == '\n') {
        result->output.pop_back();
    }
    if (result->output.empty()) {
        why = "fumarole exported no sign-in";
        return std::nullopt;
    }
    return std::move(result->output);
}

fs::path prefixIn(const fs::path& dataDir) {
    return dataDir.empty() ? fs::path{} : dataDir / "prefix";
}

std::vector<Game> parseOwned(std::string_view text) {
    const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);
    if (!list.is_array()) {
        throw std::runtime_error{"not a JSON array"};
    }
    std::vector<Game> games;
    for (const nlohmann::json& app : list) {
        if (!app.is_object() || !app.value("app_id", nlohmann::json{}).is_number_unsigned() ||
            !app.value("name", nlohmann::json{}).is_string()) {
            continue;
        }
        const nlohmann::json systems = app.value("os", nlohmann::json::array());
        const auto has = [&systems](std::string_view os) {
            return systems.is_array() &&
                   std::ranges::any_of(systems, [os](const nlohmann::json& system) {
                       return system.is_string() && system.get<std::string>() == os;
                   });
        };
        Game game;
        game.sourceId = std::to_string(app["app_id"].get<std::uint64_t>());
        game.id = "steam:" + game.sourceId;
        game.source = Source::Steam;
        game.title = app["name"].get<std::string>();
        game.builds = {.windows = has("windows"), .linuxNative = has("linux"), .mac = has("macos")};
        game.fromFumarole = true;
        if (game.builds.windows || (!fumaroleOwnOs.empty() && hasOwnBuild(game.builds))) {
            games.push_back(std::move(game));
        }
    }
    return games;
}

std::optional<InstallProgress> installProgress(std::string_view line) {
    const nlohmann::json event = nlohmann::json::parse(line, nullptr, false);
    if (!event.is_object() || event.value("event", "") != "progress") {
        return std::nullopt;
    }
    const double total = event.value("bytes_total", 0.0);
    if (total <= 0) {
        return std::nullopt;
    }
    const double done = event.value("bytes_done", 0.0);
    InstallProgress progress{.fraction = std::clamp(done / total, 0.0, 1.0),
                             .transfer = {.done = static_cast<std::uint64_t>(done),
                                          .total = static_cast<std::uint64_t>(total)}};
    if (const double rate = event.value("bytes_per_second", 0.0); rate > 0) {
        progress.transfer.perSecond = static_cast<std::uint64_t>(rate);
        progress.transfer.secondsLeft = secondsLeftAt(progress.transfer);
    }
    return progress;
}

std::optional<std::string> parseLaunchStep(std::string_view line) {
    const nlohmann::json event = nlohmann::json::parse(line, nullptr, false);
    if (!event.is_object()) {
        return std::nullopt;
    }
    const std::string name = event.value("event", "");
    const std::string step = event.value("step", "");
    if (name == "program-not-made" || (name == "making-program" && step == "made")) {
        return "";
    }
    if (name == "windows-setup") {
        return "Setting up Windows for its first game";
    }
    if (name != "making-program") {
        return std::nullopt;
    }
    if (step != "client-files") {
        return "Steam is making this game's program · about a minute";
    }
    const auto total = event.value("bytes_total", std::uint64_t{0});
    const auto done = event.value("bytes_done", std::uint64_t{0});
    return "Downloading Steam's files" +
           (total == 0 ? std::string{} : std::format(" · {}%", done * 100 / total));
}

std::optional<std::string> installFailure(std::string_view line) {
    constexpr std::string_view marker = "[fumarole:error] ";
    const std::size_t at = line.find(marker);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    return std::string{line.substr(at + marker.size())};
}

std::vector<Game> parseInstalled(std::string_view text, const fs::path& program) {
    const nlohmann::json list = nlohmann::json::parse(text, nullptr, false);
    if (!list.is_array()) {
        throw std::runtime_error{"not a JSON array"};
    }
    std::vector<Game> games;
    for (const nlohmann::json& build : list) {
        if (!build.is_object() || !build.value("app_id", nlohmann::json{}).is_number_unsigned() ||
            build.value("state", "") != "installed") {
            continue;
        }
        const std::uint64_t appId = build["app_id"].get<std::uint64_t>();
        const std::string os = build.value("os", "");
        const std::string name = build.value("name", "");
        const fs::path path = build.value("path", "");
        const bool windows = os == "windows";
        // A build fumarole cannot run here it can still have updated in place, a Steam install's
        // included: listed as installed, not as fumarole's to launch.
        const bool runs = windows || os == fumaroleHostOs;
        std::error_code error;
        if (appId == redistributablesAppId || name.empty() || !fs::is_directory(path, error)) {
            continue;
        }
        Game game;
        game.sourceId = std::to_string(appId);
        game.id = "steam:" + game.sourceId;
        game.source = Source::Steam;
        game.title = name;
        game.installed = true;
        game.installFolder = path;
        if (runs) {
            launchThrough(game, program, windows);
            // The build this is, where fumarole keeps more than one.
            game.launch.args.insert(game.launch.args.end(), {"--os", os});
        }
        const auto kept = std::ranges::find(games, game.id, &Game::id);
        if (kept == games.end()) {
            games.push_back(std::move(game));
        } else if (runs && !kept->fromFumarole) {
            *kept = std::move(game);
        } else if (runs && kept->windowsInstall && !windows) {
            game.otherBuild = takeInstall(*kept);
            *kept = std::move(game);
        } else if (runs && windows && !kept->windowsInstall) {
            kept->otherBuild = takeInstall(game);
        }
    }
    std::ranges::sort(games, {}, &Game::id);
    return games;
}

void keepSavesHere(Game& game) {
    // After "launch" and the app id: a game's own arguments end the line.
    game.launch.args.insert(game.launch.args.begin() + 2, "--no-cloud-upload");
}

void launchThrough(Game& game, const fs::path& program, bool windows) {
    game.windowsInstall = windows;
    game.fromFumarole = true;
    game.launch = LaunchSpec{.program = program.string(),
                             .args = {"launch", game.sourceId},
                             .refusals = {{signInsRefusedStatus, signInsRefusedWords},
                                          {signInEndedStatus, signInEndedWords},
                                          {programNotMadeStatus, programNotMadeWords}}};
    if (!windows) {
        game.processHint = (game.installFolder / "").string();
        return;
    }
    game.launch.consent = LaunchConsent{
        .status = makeConsentStatus,
        .text = "Steam makes this game's program for each device. For that, about 14 MB of Steam's "
                "own files are downloaded, and Steam checks the Windows folder the game runs in. "
                "The Steam app isn't needed.",
        .agree = "Continue",
        .args = {"--make-program"}};
    game.launch.steps = LaunchSteps{.variable = "FUMAROLE_LAUNCH_STEPS", .read = parseLaunchStep};
    // Wine starts the game's programs outside fumarole's process group, named by their Windows
    // path: in the install, or in the folder of its name that holds a program Steam made.
    game.processHint = "\\" + game.installFolder.filename().string() + "\\";
}

} // namespace opensu::library::fumarole
