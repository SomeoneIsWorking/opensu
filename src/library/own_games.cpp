#include "own_games.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "game_folder.hpp"
#include "game_identify.hpp"
#include "home_path.hpp"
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

/// How the `.exe` files Lutris had start in a games folder, in the records.
constexpr const char* folderStartsKey = "folderStarts";
/// Set on an imported game whose start is in the records; the ones from before say only its id.
constexpr const char* startKeptKey = "startKept";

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
    entry.portOnline = shortcut.portOnline;
    entry.modFiles = shortcut.modFiles;
    entry.pictures = shortcut.pictures;
}

/// Adds `game` of a games folder to `entries`: as the player's entry for it starts it, as each of
/// them where several start its program, and not at all when `entries` has it.
/// Adds to `found` the games of `starts` that lie deeper in `gameFolder` than its scan reads, each
/// where nothing was found in the same subfolder.
void addDeeper(const fs::path& gameFolder, const std::vector<Entry>& starts,
               std::vector<Entry>& found) {
    for (const Entry& start : starts) {
        const fs::path within = start.file.lexically_relative(gameFolder);
        if (std::distance(within.begin(), within.end()) < 3 || *within.begin() == "..") {
            continue;
        }
        const fs::path subfolder = gameFolder / *within.begin();
        std::error_code error;
        if (fs::is_regular_file(start.file, error) &&
            std::ranges::find(found, subfolder, &Entry::folder) == found.end()) {
            found.push_back(Entry{.id = folder::idOf(start.file),
                                  .title = start.title,
                                  .file = start.file,
                                  .origin = Origin::Folder,
                                  .originId = start.file.string(),
                                  .folder = subfolder});
        }
    }
}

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

/// Has `entry` start as `lutris`, the same game in Lutris, does; its own Steam app stays.
void takeStart(Entry& entry, const Entry& lutris) {
    entry.file = lutris.file;
    entry.args = lutris.args;
    entry.workingDirectory = lutris.workingDirectory;
    entry.winePrefix = lutris.winePrefix;
    entry.environment = lutris.environment;
    if (entry.steamAppId.empty()) {
        entry.steamAppId = lutris.steamAppId;
    }
}

/// `lutris`'s games; nothing when it is not here or cannot be read, which is logged.
std::optional<std::vector<Entry>> readLutris(const lutris::Folders& lutris) {
    try {
        return lutrisGames(lutris);
    } catch (const std::runtime_error& error) {
        lucent::warn("own-games", "Lutris's games: {}", error.what());
        return std::nullopt;
    }
}

/// `entry` as the records keep it.
json jsonOf(const Entry& entry) {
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
    if (!entry.portOnline.empty()) {
        game["portOnline"] = entry.portOnline;
    }
    if (!entry.modFiles.empty()) {
        game["modFiles"] = entry.modFiles;
    }
    if (!entry.winePrefix.empty()) {
        game["winePrefix"] = entry.winePrefix.string();
    }
    if (!entry.environment.empty()) {
        game["environment"] = entry.environment;
    }
    if (entry.origin == Origin::Lutris && !entry.startUnknown) {
        game[startKeptKey] = true;
    }
    return game;
}

/// The entry `game` keeps.
Entry entryOf(const json& game) {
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
                .winePrefix = game.value("winePrefix", ""),
                .environment = game.value("environment", std::vector<std::string>{}),
                .boxArt = game.value("boxArt", ""),
                .portLabel = game.value("portLabel", ""),
                .portGames = game.value("portGames", ""),
                .portOnline = game.value("portOnline", ""),
                .modFiles = game.value("modFiles", "")};
    for (const auto& [name, file] : picturesOf(entry.pictures)) {
        *file = game.value(name, "");
    }
    entry.startUnknown = entry.origin == Origin::Lutris && !game.value(startKeptKey, false);
    return entry;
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

bool isWindowsProgram(const fs::path& file) {
    return lowered(file.extension().string()) == ".exe";
}

std::optional<Kind> kindOf(const fs::path& file) {
    std::error_code error;
    if (!fs::is_regular_file(file, error)) {
        return std::nullopt;
    }
    if (isWindowsProgram(file)) {
        return Kind::Windows;
    }
    const std::string extension = lowered(file.extension().string());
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
        read.entries.push_back(entryOf(game));
    }
    if (document.contains(folderStartsKey) && document[folderStartsKey].is_array()) {
        std::vector<Entry>& starts = read.folderStarts.emplace();
        for (const json& start : document[folderStartsKey]) {
            starts.push_back(entryOf(start));
        }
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

template <typename Change> bool Records::edit(Change change) const {
    const std::lock_guard lock{writing_};
    Document document = read();
    if (!change(document)) {
        return false;
    }
    write(document);
    return true;
}

template <typename Change> bool Records::editEntry(std::string_view id, Change change) const {
    return edit([id, &change](Document& document) {
        const auto found = std::ranges::find(document.entries, id, &Entry::id);
        if (found == document.entries.end()) {
            return false;
        }
        change(*found);
        return true;
    });
}

std::string Records::add(Entry entry) const {
    edit([&entry](Document& document) {
        entry.id = std::to_string(document.next++);
        document.entries.push_back(entry);
        return true;
    });
    return entry.id;
}

bool Records::remove(std::string_view id) const {
    return edit([id](Document& document) {
        return std::erase_if(document.entries, [id](const Entry& entry) {
                   return entry.id == id;
               }) > 0;
    });
}

bool Records::setFile(std::string_view id, const fs::path& file) const {
    return editEntry(id, [&file](Entry& entry) {
        entry.file = file;
        entry.startUnknown = false;
    });
}

bool Records::rename(std::string_view id, const std::string& title) const {
    return editEntry(id, [&title](Entry& entry) {
        entry.title = title;
    });
}

Records::Kept Records::keepLutris(const lutris::Folders& lutris) const {
    const auto keptOf = [](Document document) {
        return Kept{.entries = std::move(document.entries),
                    .folderStarts =
                        std::move(document.folderStarts).value_or(std::vector<Entry>{})};
    };
    Document document = read();
    if (document.folderStarts && std::ranges::none_of(document.entries, &Entry::startUnknown)) {
        return keptOf(std::move(document));
    }
    const std::optional<std::vector<Entry>> known = readLutris(lutris);
    if (!known) {
        return keptOf(std::move(document));
    }
    const auto take = [&known, &document](Document& now) {
        bool changed = false;
        for (Entry& entry : now.entries) {
            const auto found = std::ranges::find(*known, entry.originId, &Entry::originId);
            if (entry.startUnknown && found != known->end()) {
                takeStart(entry, *found);
                entry.startUnknown = false;
                changed = true;
                lucent::info("own-games", "{} is kept as Lutris had it: {} in {}", entry.title,
                             entry.file.string(), entry.winePrefix.string());
            }
        }
        if (!now.folderStarts) {
            now.folderStarts = *known;
            std::erase_if(*now.folderStarts, [](const Entry& start) {
                return !isWindowsProgram(start.file);
            });
            changed = true;
        }
        document = now;
        return changed;
    };
    try {
        edit(take);
    } catch (const std::runtime_error& error) {
        // This listing has them all the same, and the next one writes them.
        lucent::warn("own-games", "Lutris's games are not written down: {}", error.what());
    }
    return keptOf(std::move(document));
}

void Records::write(const Document& document) const {
    json kept = {{"next", document.next}, {"games", json::array()}};
    for (const Entry& entry : document.entries) {
        kept["games"].push_back(jsonOf(entry));
    }
    if (document.folderStarts) {
        kept[folderStartsKey] = json::array();
        for (const Entry& start : *document.folderStarts) {
            kept[folderStartsKey].push_back(jsonOf(start));
        }
    }
    std::string error;
    if (!fileio::writeWhole(file_, kept.dump(2), error)) {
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
    game.declares = {.game = namedArtTitle(entry.boxArt),
                     .label = entry.portLabel,
                     .games = entry.portGames,
                     .online = entry.portOnline,
                     .mods = entry.modFiles};
    game.artwork = present(entry.pictures.cover, entry.title);
    game.ownCover = !game.artwork.empty();
    game.artworkWide = present(entry.pictures.wide, entry.title);
    game.logo = present(entry.pictures.logo, entry.title);
    game.iconSource = entry.icon;
    game.iconIndex = entry.iconIndex;
    game.installed = true;
    game.fromGameFolder = entry.origin == Origin::Folder;
    game.installFolder = entry.folder;
    game.winePrefix = entry.winePrefix;
    if (entry.startUnknown) {
        game.unavailable = entry.title + " was imported from Lutris, which no longer says how it "
                                         "starts; pick its file with Change file";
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

std::vector<Game> Provider::list(const std::stop_token& /*stop*/) {
    auto [entries, folderStarts] = records_.keepLutris(lutris_);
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
        addDeeper(gameFolder, folderStarts, found);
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
    for (Entry& entry : entries) {
        const auto start = std::ranges::find(folderStarts, entry.file, &Entry::file);
        if (entry.origin == Origin::Folder && entry.command.empty() &&
            start != folderStarts.end()) {
            takeStart(entry, *start);
        }
    }
    std::vector<Game> games;
    games.reserve(entries.size());
    for (const Entry& entry : entries) {
        games.push_back(gameOf(entry));
    }
    games = splitPorts(std::move(games), ports_);
    for (Game& game : games) {
        game.modRules = fromHome(game.modRules.string(), home_);
    }
    return games;
}

} // namespace opensu::library::own
