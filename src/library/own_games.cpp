#include "own_games.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "game_folder.hpp"
#include "game_identify.hpp"
#include "launch/command.hpp"
#include "lucent/log.h"
#include "lutris_games.hpp"
#include "named_art.hpp"
#include "shell_word.hpp"
#include "store_builds.hpp"
#include "titles.hpp"

namespace opensu::library::own {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

bool executable(const fs::path& file) {
    return !launch::resolveExecutable(file.string(), {}).empty();
}

/// The interpreter a script's `#!` line names, with its one argument; `sh` when it names none.
std::vector<std::string> interpreterOf(const fs::path& script) {
    std::ifstream in{script};
    std::string line;
    if (!std::getline(in, line) || !line.starts_with("#!")) {
        return {"sh"};
    }
    std::vector<std::string> words;
    std::string word;
    for (const char c : line.substr(2)) {
        if (c == ' ' || c == '\t' || c == '\r') {
            if (!word.empty()) {
                words.push_back(std::move(word));
                word.clear();
            }
        } else {
            word += c;
        }
    }
    if (!word.empty()) {
        words.push_back(std::move(word));
    }
    return words.empty() ? std::vector<std::string>{"sh"} : words;
}

std::string originKey(Origin origin) {
    switch (origin) {
    case Origin::SteamShortcut:
        return "steam-shortcut";
    case Origin::Lutris:
        return "lutris";
    case Origin::Folder:
        return "folder";
    case Origin::File:
        break;
    }
    return "file";
}

Origin originOf(const std::string& key) {
    if (key == "steam-shortcut") {
        return Origin::SteamShortcut;
    }
    if (key == "folder") {
        return Origin::Folder;
    }
    return key == "lutris" ? Origin::Lutris : Origin::File;
}

/// The command a shell's `line` ends in, without the `exec` and the variables before it.
std::vector<std::string> lastCommandOf(std::string_view line) {
    constexpr std::array<std::string_view, 5> separators{"&&", "||", ";", "|", "&"};
    std::vector<std::string> last;
    bool ended = false;
    for (std::string& word : shellWords(line)) {
        if (std::ranges::find(separators, word) != separators.end()) {
            ended = true;
            continue;
        }
        if (std::exchange(ended, word.ends_with(';'))) {
            last.clear();
        }
        if (last.empty() && (word == "exec" || word.find('=') != std::string::npos)) {
            continue;
        }
        last.push_back(ended ? word.substr(0, word.size() - 1) : std::move(word));
    }
    return last;
}

/// The line `command` gives a shell to run (`sh -c LINE`); empty when it runs no shell so.
std::string shellLineOf(const std::vector<std::string>& command) {
    constexpr std::array<std::string_view, 4> shells{"sh", "bash", "dash", "zsh"};
    const std::string program = folder::programOf(command).filename().string();
    if (std::ranges::find(shells, program) == shells.end()) {
        return {};
    }
    const auto option = std::ranges::find_if(command, [](const std::string& word) {
        return word.starts_with('-') && !word.starts_with("--") && word.ends_with('c');
    });
    return option == command.end() || option + 1 == command.end() ? std::string{} : *(option + 1);
}

/// What a running `command` is found by: the app id of a `flatpak run`, whose processes carry
/// it in their `/.flatpak-info` and not the word flatpak; for a shell given a line, what the line
/// ends in, as the shell's own name is in many processes; otherwise the program's file name.
std::string processHintOf(std::vector<std::string> command) {
    if (std::vector<std::string> last = lastCommandOf(shellLineOf(command)); !last.empty()) {
        command = std::move(last);
    }
    std::string program = folder::programOf(command).filename().string();
    if (program != "flatpak" || command.size() < 2 || command[1] != "run") {
        return program;
    }
    const auto app =
        std::ranges::find_if(command.begin() + 2, command.end(), [](const std::string& word) {
            return !word.starts_with('-');
        });
    return app == command.end() ? program : *app;
}

/// Runs a shortcut's `command`.
void commandLaunch(const Entry& entry, Game& game) {
    game.processHint = processHintOf(entry.command);
    game.launch = LaunchSpec{.program = entry.command.front(),
                             .args = {entry.command.begin() + 1, entry.command.end()},
                             .workingDirectory = entry.workingDirectory};
}

/// The pictures by the key each is kept under.
template <class Named> auto picturesOf(Named& pictures) {
    return std::array{std::pair{"cover", &pictures.cover}, std::pair{"wide", &pictures.wide},
                      std::pair{"logo", &pictures.logo}};
}

/// The picture `file` that `title`'s shortcut names, when it is there.
fs::path present(const fs::path& file, const std::string& title) {
    std::error_code error;
    if (file.empty() || fs::is_regular_file(file, error)) {
        return file;
    }
    lucent::warn("library", "{}: its picture {} is not there", title, file.string());
    return {};
}

/// Gives `entry` what `shortcut` says of the port both start.
void takeDeclaration(Entry& entry, const Entry& shortcut) {
    if (!shortcut.boxArt.empty()) {
        entry.boxArt = shortcut.boxArt;
    }
    entry.portLabel = shortcut.portLabel;
    entry.portGames = shortcut.portGames;
    entry.pictures = shortcut.pictures;
}

/// Adds `game` of a games folder to `entries`: as the player's entry for it starts it, as each of
/// them where several start its program, and not at all when `entries` has it.
void addFound(Entry game, const std::vector<Entry>& applications, std::vector<Entry>& entries) {
    const auto add = [&entries](Entry one) {
        // Shortcuts sharing an interpreter are different games.
        const bool known = std::ranges::any_of(entries, [&one](const Entry& kept) {
            return kept.file == one.file && (one.command.empty() || kept.command == one.command);
        });
        if (!known) {
            entries.push_back(std::move(one));
        }
    };
    std::vector<const Entry*> starts;
    if (game.command.empty()) {
        for (const Entry& app : applications) {
            if (app.file == game.file) {
                starts.push_back(&app);
            }
        }
        if (starts.empty() && !game.folder.empty()) {
            // Or an entry runs another program in the game's folder.
            const auto app = std::ranges::find_if(applications, [&game](const Entry& app) {
                return app.file.parent_path() == game.folder;
            });
            if (app != applications.end()) {
                starts.push_back(&*app);
            }
        }
    }
    if (starts.empty()) {
        add(std::move(game));
        return;
    }
    for (const Entry* app : starts) {
        Entry one = game;
        if (starts.size() > 1) {
            one.id += "#" + titleKey(app->title);
        }
        one.file = app->file;
        one.title = app->title;
        one.icon = app->icon;
        one.iconIndex = app->iconIndex;
        one.command = app->command;
        one.workingDirectory = app->workingDirectory;
        takeDeclaration(one, *app);
        if (!app->steamAppId.empty()) {
            one.steamAppId = app->steamAppId;
        }
        add(std::move(one));
    }
}

/// The launch of a file of `kind`; `unavailable` says why there is none.
void fileLaunch(const Entry& entry, Kind kind, Game& game) {
    const std::string name = entry.file.filename().string();
    LaunchSpec launch{.program = entry.file.string(),
                      .args = entry.args,
                      .workingDirectory = entry.workingDirectory.empty() ? entry.file.parent_path()
                                                                         : entry.workingDirectory,
                      .environment = entry.environment};
    switch (kind) {
    case Kind::Windows:
        game.windowsInstall = !windowsBuildsNative;
        break;
    case Kind::Script:
        if (!executable(entry.file)) {
            std::vector<std::string> interpreter = interpreterOf(entry.file);
            launch.program = interpreter.front();
            interpreter.erase(interpreter.begin());
            interpreter.push_back(entry.file.string());
            launch.args.insert(launch.args.begin(), interpreter.begin(), interpreter.end());
        }
        break;
    case Kind::AppImage:
    case Kind::Native:
        game.appImage = kind == Kind::AppImage;
        if (!executable(entry.file)) {
            game.unavailable =
                name + " is not executable; make it executable (chmod +x) to play it";
            return;
        }
        break;
    }
    game.processHint = name;
    game.launch = std::move(launch);
}

/// Adds the `applications` that say they are games and are not among `entries` yet, whatever way
/// those start them. One whose program is gone is left over from an uninstall.
void addDeclared(const std::vector<Entry>& applications, std::vector<Entry>& entries) {
    for (const Entry& app : applications) {
        const bool gone =
            folder::isShortcut(app.file) && folder::programOf(app.command).is_absolute();
        const bool listed = std::ranges::any_of(entries, [&app](const Entry& kept) {
            return (kept.file == app.file && kept.command == app.command) ||
                   titleKey(kept.title) == titleKey(app.title);
        });
        if (app.saysGame && !gone && !listed) {
            entries.push_back(app);
        }
    }
}

} // namespace

std::optional<Kind> kindOf(const fs::path& file) {
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
        return std::nullopt;
    }
    const std::string extension = lowered(file.extension().string());
    if (extension == ".exe") {
        return Kind::Windows;
    }
    if (extension == ".sh") {
        return Kind::Script;
    }
    if (extension == ".appimage") {
        return Kind::AppImage;
    }
    return executable(file) ? std::optional{Kind::Native} : std::nullopt;
}

std::string refusal(const fs::path& file) {
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
        return file.filename().string() + " is not a file";
    }
    if (!kindOf(file)) {
        return file.filename().string() + " is not a program " OPENSU_DISPLAY_NAME
                                          " can start: pick an "
                                          "executable, a .sh script, an AppImage, "
                                          "a Windows .exe or a shortcut to one";
    }
    return {};
}

fs::path recordsFile(const fs::path& dataDir) {
    return dataDir / "own-games.json";
}

Records::Records(fs::path file) : file_{std::move(file)} {
}

Records::Document Records::read() const {
    Document read;
    std::error_code ec;
    if (!fs::exists(file_, ec)) {
        return read;
    }
    std::ifstream in{file_};
    const json document = json::parse(in, nullptr, false);
    if (!document.is_object() || !document.contains("games") || !document["games"].is_array()) {
        throw std::runtime_error{file_.string() + " is not a list of games"};
    }
    read.next = document.value("next", 1LL);
    for (const json& game : document["games"]) {
        if (!game.is_object() || !game.contains("id") || !game.contains("title")) {
            continue;
        }
        Entry entry{.id = game.value("id", ""),
                    .title = game.value("title", ""),
                    .file = game.value("file", ""),
                    .args = game.value("args", std::vector<std::string>{}),
                    .workingDirectory = game.value("workingDirectory", ""),
                    .origin = originOf(game.value("origin", "")),
                    .originId = game.value("originId", ""),
                    .steamAppId = game.value("steamAppId", ""),
                    .icon = game.value("icon", ""),
                    .iconIndex = game.value("iconIndex", 0),
                    .command = game.value("command", std::vector<std::string>{}),
                    .boxArt = game.value("boxArt", ""),
                    .portLabel = game.value("portLabel", ""),
                    .portGames = game.value("portGames", "")};
        for (const auto& [name, file] : picturesOf(entry.pictures)) {
            *file = game.value(name, "");
        }
        read.entries.push_back(std::move(entry));
    }
    return read;
}

std::vector<Entry> Records::all() const {
    return read().entries;
}

std::optional<Entry> Records::find(std::string_view id) const {
    const std::vector<Entry> entries = all();
    const auto found = std::ranges::find(entries, id, &Entry::id);
    return found == entries.end() ? std::nullopt : std::optional{*found};
}

std::optional<Entry> pickedEntry(const fs::path& file, std::string& refused) {
    if (folder::isShortcut(file)) {
        std::optional<Entry> shortcut = folder::shortcutEntry(file);
        if (!shortcut) {
            refused = file.filename().string() + " does not start a game " OPENSU_DISPLAY_NAME
                                                 " can find";
            return std::nullopt;
        }
        shortcut->origin = Origin::File;
        shortcut->originId.clear();
        return shortcut;
    }
    if (std::string why = refusal(file); !why.empty()) {
        refused = std::move(why);
        return std::nullopt;
    }
    return Entry{.id = {}, .title = {}, .file = file};
}

std::string Records::add(Entry entry) const {
    Document document = read();
    entry.id = std::to_string(document.next++);
    document.entries.push_back(std::move(entry));
    write(document);
    return document.entries.back().id;
}

bool Records::remove(std::string_view id) const {
    Document document = read();
    if (std::erase_if(document.entries, [id](const Entry& entry) {
            return entry.id == id;
        }) == 0) {
        return false;
    }
    write(document);
    return true;
}

bool Records::setFile(std::string_view id, const fs::path& file) const {
    Document document = read();
    const auto found = std::ranges::find(document.entries, id, &Entry::id);
    if (found == document.entries.end()) {
        return false;
    }
    found->file = file;
    write(document);
    return true;
}

bool Records::rename(std::string_view id, const std::string& title) const {
    Document document = read();
    const auto found = std::ranges::find(document.entries, id, &Entry::id);
    if (found == document.entries.end()) {
        return false;
    }
    found->title = title;
    write(document);
    return true;
}

void Records::write(const Document& document) const {
    json games = json::array();
    for (const Entry& entry : document.entries) {
        json game = {{"id", entry.id},
                     {"title", entry.title},
                     {"file", entry.file.string()},
                     {"origin", originKey(entry.origin)}};
        if (!entry.args.empty()) {
            game["args"] = entry.args;
        }
        if (!entry.workingDirectory.empty()) {
            game["workingDirectory"] = entry.workingDirectory.string();
        }
        if (!entry.originId.empty()) {
            game["originId"] = entry.originId;
        }
        if (!entry.steamAppId.empty()) {
            game["steamAppId"] = entry.steamAppId;
        }
        if (!entry.icon.empty()) {
            game["icon"] = entry.icon.string();
            game["iconIndex"] = entry.iconIndex;
        }
        if (!entry.command.empty()) {
            game["command"] = entry.command;
        }
        if (!entry.boxArt.empty()) {
            game["boxArt"] = entry.boxArt;
        }
        for (const auto& [name, file] : picturesOf(entry.pictures)) {
            if (!file->empty()) {
                game[name] = file->string();
            }
        }
        if (!entry.portLabel.empty()) {
            game["portLabel"] = entry.portLabel;
        }
        if (!entry.portGames.empty()) {
            game["portGames"] = entry.portGames;
        }
        games.push_back(std::move(game));
    }
    std::string error;
    if (!fileio::writeWhole(
            file_, json{{"next", document.next}, {"games", std::move(games)}}.dump(2), error)) {
        throw std::runtime_error{error};
    }
}

bool nativeOwn(const Game& game) noexcept {
    return game.source == Source::Own && !game.windowsInstall && game.winePrefix.empty();
}

std::string programOf(const Game& game) {
    if (!nativeOwn(game) || !game.appImage) {
        return {};
    }
    std::string program = identify::programName(game.file);
    return titleKey(program) == titleKey(game.title) ? std::string{} : program;
}

Game gameOf(const Entry& entry) {
    Game game;
    game.id = key(Source::Own) + ":" + entry.id;
    game.source = Source::Own;
    game.sourceId = entry.id;
    game.title = entry.title;
    game.file = entry.file;
    game.artworkKey = entry.steamAppId;
    game.boxArt = entry.boxArt;
    game.declares = {
        .game = namedArtTitle(entry.boxArt), .label = entry.portLabel, .games = entry.portGames};
    game.artwork = present(entry.pictures.cover, entry.title);
    game.ownCover = !game.artwork.empty();
    game.artworkWide = present(entry.pictures.wide, entry.title);
    game.logo = present(entry.pictures.logo, entry.title);
    game.iconSource = entry.icon;
    game.iconIndex = entry.iconIndex;
    game.installed = true;
    game.fromGameFolder = entry.origin == Origin::Folder;
    game.installFolder = entry.folder;
    game.fromLutris = entry.origin == Origin::Lutris || !entry.lutrisProgram.empty();
    game.winePrefix = entry.winePrefix;
    if (game.fromLutris && entry.file.empty()) {
        game.processHint = entry.lutrisProgram;
        game.launch =
            LaunchSpec{.program = "lutris", .args = {"lutris:rungameid/" + entry.originId}};
        return game;
    }
    std::error_code error;
    if (!fs::is_regular_file(entry.file, error)) {
        game.unavailable =
            entry.file.string() + " is not there any more; pick its file again with Change file";
        return game;
    }
    const std::optional<Kind> kind = kindOf(entry.file);
    if (!entry.command.empty()) {
        commandLaunch(entry, game);
        game.appImage = kind == Kind::AppImage;
        return game;
    }
    if (!kind) {
        game.unavailable = refusal(entry.file);
        return game;
    }
    fileLaunch(entry, *kind, game);
    return game;
}

void Provider::takeFromLutris(std::vector<Entry>& entries) const {
    std::vector<Entry> known;
    try {
        known = lutrisGames(lutris_);
    } catch (const std::exception& error) {
        // The games still list; only what Lutris knows of them is missing.
        lucent::warn("own-games", "Lutris's games: {}", error.what());
    }
    const auto imported = [&entries](const std::string& lutrisId) {
        return std::ranges::any_of(entries, [&lutrisId](const Entry& entry) {
            return entry.origin == Origin::Lutris && entry.originId == lutrisId;
        });
    };
    std::erase_if(entries, [&](Entry& entry) {
        Entry* lutris = nullptr;
        if (entry.origin == Origin::Lutris) {
            const auto found = std::ranges::find(known, entry.originId, &Entry::originId);
            lutris = found == known.end() ? nullptr : &*found;
            if (lutris == nullptr) {
                entry.file.clear();
                return false;
            }
        } else if (entry.origin == Origin::Folder && !entry.file.empty()) {
            // A games-folder exe Lutris has runs as Lutris runs it, in the prefix with its saves.
            const auto found = std::ranges::find(known, entry.file, &Entry::lutrisExe);
            if (found == known.end()) {
                return false;
            }
            if (imported(found->originId)) {
                return true;
            }
            lutris = &*found;
            entry.originId = lutris->originId;
        } else {
            return false;
        }
        entry.file = lutris->file;
        entry.args = lutris->args;
        entry.workingDirectory = lutris->workingDirectory;
        entry.lutrisProgram = lutris->lutrisProgram;
        entry.winePrefix = lutris->winePrefix;
        entry.environment = lutris->environment;
        if (entry.steamAppId.empty()) {
            entry.steamAppId = lutris->steamAppId;
        }
        return false;
    });
}

std::vector<Game> Provider::list(const std::stop_token& /*stop*/) {
    std::vector<Entry> entries = records_.all();
    for (Entry& entry : entries) {
        // A shortcut says how its game starts now, not when it was added.
        if (entry.origin != Origin::File || !folder::isShortcut(entry.file)) {
            continue;
        }
        if (std::optional<Entry> now = folder::shortcutEntry(entry.file)) {
            entry.file = std::move(now->file);
            entry.args = std::move(now->args);
            entry.command = std::move(now->command);
            entry.workingDirectory = std::move(now->workingDirectory);
            takeDeclaration(entry, *now);
        }
    }
    std::vector<Entry> found = folder::flatpakGames(flatpakExports_);
    for (const fs::path& gameFolder : gameFolders_) {
        std::ranges::move(folder::scan(gameFolder), std::back_inserter(found));
    }
    const std::vector<Entry> applications = folder::applicationEntries(applications_);
    for (Entry& game : entries) {
        // Two entries of one program are two games: neither speaks for the program alone.
        const auto speaks = [&game](const Entry& app) {
            return !game.file.empty() && app.file == game.file &&
                   (game.command.empty() || app.command == game.command);
        };
        if (std::ranges::count_if(applications, speaks) == 1) {
            takeDeclaration(game, *std::ranges::find_if(applications, speaks));
        }
    }
    for (Entry& game : found) {
        addFound(std::move(game), applications, entries);
    }
    addDeclared(applications, entries);
    if (entries.empty()) {
        throw SourceAbsent{"no games added"};
    }
    const bool askLutris = std::ranges::any_of(entries, [](const Entry& entry) {
        return entry.origin == Origin::Lutris ||
               (entry.origin == Origin::Folder && kindOf(entry.file) == Kind::Windows);
    });
    if (askLutris) {
        takeFromLutris(entries);
    }
    std::vector<Game> games;
    games.reserve(entries.size());
    for (const Entry& entry : entries) {
        games.push_back(gameOf(entry));
    }
    return splitPorts(std::move(games), ports_);
}

} // namespace opensu::library::own
