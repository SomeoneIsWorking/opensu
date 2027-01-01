#include "game_folder.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <fstream>
#include <iterator>
#include <ranges>
#include <set>
#include <string>
#include <system_error>
#include <utility>

#include "fileio/host_path.hpp"
#include "game_identify.hpp"
#include "ini_file.hpp"
#include "lucent/log.h"
#include "mac_bundle.hpp"
#include "net/web_client.hpp"
#include "shell_link.hpp"
#include "shell_word.hpp"
#include "titles.hpp"

namespace opensu::library::folder {
namespace {

namespace fs = std::filesystem;
using fileio::pathOnHost;
using own::Entry;

/// Whole words that say a file is no game.
constexpr std::array<std::string_view, 17> toolWords{
    "install",     "installer",     "installation", "setup",           "uninstall",
    "uninstaller", "uninst",        "redist",       "redistributable", "redistributables",
    "prereq",      "prerequisites", "directx",      "dotnet",          "updater",
    "patcher",     "autoupdate"};
/// What a tool's `titleKey` holds anywhere.
constexpr std::array<std::string_view, 15> toolParts{
    "crashreport", "crashhandler", "crashsender",   "crashpad",  "crashdump",
    "bugreport",   "errorreport",  "easyanticheat", "battleye",  "vcredist",
    "dxsetup",     "dxwebsetup",   "dotnetfx",      "ue4prereq", "beservice"};
/// Inno Setup names its uninstallers this and a number: `unins000`, `unins001`.
constexpr std::string_view innoUninstaller = "unins";
/// Store clients and game launchers, as whole `titleKey`s: each only starts other games.
constexpr std::array<std::string_view, 23> storeClients{"steam",
                                                        "opensu",
                                                        "steamwebhelper",
                                                        "epicgameslauncher",
                                                        "epicgames",
                                                        "galaxyclient",
                                                        "goggalaxy",
                                                        "battlenet",
                                                        "origin",
                                                        "eadesktop",
                                                        "eaapp",
                                                        "ubisoftconnect",
                                                        "upc",
                                                        "uplay",
                                                        "rockstargameslauncher",
                                                        "rockstarlauncher",
                                                        "launcher",
                                                        "heroic",
                                                        "lutris",
                                                        "playnite",
                                                        "itch",
                                                        "amazongames",
                                                        "prismlauncher"};
/// URL schemes that open a page rather than start a game.
constexpr std::array<std::string_view, 5> pageSchemes{"http", "https", "ftp", "mailto", "about"};

template <std::size_t N>
bool among(const std::array<std::string_view, N>& names, std::string_view name) {
    return std::ranges::find(names, name) != names.end();
}

std::string lowered(std::string text) {
    std::ranges::transform(text, text.begin(), [](unsigned char c) {
        return static_cast<char>(std::tolower(c));
    });
    return text;
}

std::string extensionOf(const fs::path& file) {
    return lowered(file.extension().string());
}

/// `name`'s words: runs of letters and digits, a capital starting a new one ("UnityCrashHandler").
std::vector<std::string> wordsOf(std::string_view name) {
    std::vector<std::string> words;
    std::string word;
    char before = '\0';
    for (const char c : name) {
        const auto u = static_cast<unsigned char>(c);
        if (std::isalnum(u) == 0) {
            if (!word.empty()) {
                words.push_back(std::exchange(word, {}));
            }
        } else {
            if (std::isupper(u) != 0 && std::islower(static_cast<unsigned char>(before)) != 0) {
                words.push_back(std::exchange(word, {}));
            }
            word += static_cast<char>(std::tolower(u));
        }
        before = c;
    }
    if (!word.empty()) {
        words.push_back(std::move(word));
    }
    return words;
}

/// `line` as words: spaces separate them, double quotes hold them together.
std::vector<std::string> splitCommand(std::string_view line) {
    std::vector<std::string> words;
    std::string word;
    bool quoted = false;
    bool started = false;
    for (const char c : line) {
        if (c == '"') {
            quoted = !quoted;
            started = true;
        } else if ((c == ' ' || c == '\t') && !quoted) {
            if (started) {
                words.push_back(std::exchange(word, {}));
                started = false;
            }
        } else {
            word += c;
            started = true;
        }
    }
    if (started) {
        words.push_back(std::move(word));
    }
    return words;
}

/// Whether `file` starts as a program does: an ELF header, or a `#!` line. A drive without Unix
/// modes marks every file executable, so the bit alone says nothing.
bool looksRunnable(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    std::array<char, 4> head{};
    in.read(head.data(), head.size());
    if (in.gcount() < 4) {
        return false;
    }
    const std::string_view start{head.data(), head.size()};
    return start.starts_with("#!") || start == "\x7F"
                                               "ELF";
}

/// Whether `file` is a Linux game's own program, not a library or data with an execute bit.
bool isLinuxProgram(const fs::path& file) {
    const std::string extension = extensionOf(file);
    if (extension == ".appimage" || extension == ".sh") {
        return true;
    }
    return extension.empty() && own::kindOf(file).has_value() && looksRunnable(file);
}

/// A program's entry, named by the clues around it inside `folder`.
Entry programEntry(const fs::path& file, const fs::path& folder) {
    const identify::Clues clues = identify::cluesOf(file, folder);
    return Entry{.id = idOf(file),
                 .title = clues.names.empty() ? file.stem().string() : clues.names.front().name,
                 .file = file,
                 .origin = own::Origin::Folder,
                 .originId = file.string(),
                 .steamAppId = clues.steamAppId};
}

std::string urlPath(std::string_view url) {
    constexpr std::string_view scheme = "file:///";
    std::string decoded = net::percentDecode(url.substr(scheme.size()));
#ifndef _WIN32
    decoded.insert(0, "/");
#endif
    return decoded;
}

/// The number at the end of a `steam://rungameid/<n>` link; empty for any other.
std::string steamAppOf(std::string_view url) {
    constexpr std::string_view prefix = "steam://rungameid/";
    if (!url.starts_with(prefix)) {
        return {};
    }
    const std::string id{url.substr(prefix.size())};
    return isSteamAppId(id) ? id : std::string{};
}

/// What opens `url` here.
std::vector<std::string> openerOf(const std::string& url) {
#ifdef _WIN32
    return {"explorer.exe", url};
#elif defined(__APPLE__)
    return {"open", url};
#else
    return {"xdg-open", url};
#endif
}

std::optional<Entry> urlEntry(const fs::path& file) {
    const std::string url = iniValue(file, "InternetShortcut", "URL").value_or("");
    const std::size_t colon = url.find(':');
    if (colon == std::string::npos || among(pageSchemes, lowered(url.substr(0, colon)))) {
        return std::nullopt;
    }
    Entry entry{.id = idOf(file),
                .title = file.stem().string(),
                .file = file,
                .origin = own::Origin::Folder,
                .originId = file.string()};
    if (const std::string icon = iniValue(file, "InternetShortcut", "IconFile").value_or("");
        !icon.empty()) {
        entry.icon = pathOnHost(icon);
    }
    const std::string index = iniValue(file, "InternetShortcut", "IconIndex").value_or("");
    std::from_chars(index.data(), index.data() + index.size(), entry.iconIndex);
    if (url.starts_with("file:///")) {
        entry.file = pathOnHost(urlPath(url));
        if (!own::kindOf(entry.file)) {
            return std::nullopt;
        }
        return entry;
    }
    entry.steamAppId = steamAppOf(url);
    entry.command = openerOf(url);
    return entry;
}

std::optional<Entry> linkEntry(const fs::path& file) {
    const std::optional<ShellLink> link = readShellLink(file);
    if (!link || link->target.empty()) {
        return std::nullopt;
    }
    const fs::path target = pathOnHost(link->target);
    if (!own::kindOf(target) || notAGame(target.stem().string())) {
        return std::nullopt;
    }
    return Entry{.id = idOf(file),
                 .title = file.stem().string(),
                 .file = target,
                 .args = splitCommand(link->arguments),
                 .workingDirectory = link->workingDirectory.empty()
                                         ? fs::path{}
                                         : pathOnHost(link->workingDirectory),
                 .origin = own::Origin::Folder,
                 .originId = file.string(),
                 .icon = link->iconLocation.empty() ? fs::path{} : pathOnHost(link->iconLocation),
                 .iconIndex = link->iconIndex};
}

/// `value` with the escapes a desktop entry's strings are written in read.
std::string desktopString(std::string_view value) {
    std::string text;
    for (std::size_t at = 0; at < value.size(); ++at) {
        if (value[at] != '\\' || at + 1 == value.size()) {
            text += value[at];
            continue;
        }
        switch (const char escaped = value[++at]) {
        case 's':
            text += ' ';
            break;
        case 'n':
            text += '\n';
            break;
        case 't':
            text += '\t';
            break;
        case 'r':
            text += '\r';
            break;
        case '\\':
            text += '\\';
            break;
        default:
            text += '\\';
            text += escaped;
        }
    }
    return text;
}

/// The command of `file`'s `Exec` line: its field codes filled in where they stand for the entry,
/// left out where they stand for files to open.
std::vector<std::string> execCommand(const fs::path& file, std::string_view exec,
                                     std::string_view name) {
    std::vector<std::string> command;
    for (const std::string& word : shellWords(desktopString(exec))) {
        std::string filled;
        for (std::size_t at = 0; at < word.size(); ++at) {
            if (word[at] != '%' || at + 1 == word.size()) {
                filled += word[at];
                continue;
            }
            switch (word[++at]) {
            case '%':
                filled += '%';
                break;
            case 'k':
                filled += file.string();
                break;
            case 'c':
                filled += name;
                break;
            default:
                break;
            }
        }
        if (!filled.empty() || word.empty()) {
            command.push_back(std::move(filled));
        }
    }
    return command;
}

/// A port's `label` when it is short enough to show; empty for one that is not.
std::string labelOf(std::string label) {
    const auto letters = std::ranges::count_if(label, [](char c) {
        return (static_cast<unsigned char>(c) & 0xC0U) != 0x80U;
    });
    return static_cast<std::size_t>(letters) > portLabelMost ? std::string{} : std::move(label);
}

/// The pictures `value` gives for their keys, a relative one being in `folder`.
template <class Value> own::Pictures picturesOf(const Value& value, const fs::path& folder) {
    const auto file = [&](std::string_view key) {
        const std::string named = value(key);
        return named.empty() ? fs::path{} : (folder / named).lexically_normal();
    };
    return {.cover = file(coverKey), .wide = file(wideKey), .logo = file(logoKey)};
}

/// `text`, a file or `<slug>:<file>` for each game with `;` between, with every file absolute, a
/// relative one from `folder`; one from the home folder (`~/`) stays so.
std::string modFilesOf(std::string_view text, const fs::path& folder) {
    std::string files;
    for (std::size_t start = 0; start < text.size();) {
        const std::size_t end = std::min(text.find(';', start), text.size());
        const std::string_view one = text.substr(start, end - start);
        start = end + 1;
        const std::size_t colon = one.find(':');
        const std::size_t path = colon == std::string_view::npos ? 0 : colon + 1;
        const std::string_view file = one.substr(path);
        if (!file.empty()) {
            files += (files.empty() ? "" : ";") + std::string{one.substr(0, path)} +
                     (file.starts_with("~/") ? std::string{file}
                                             : (folder / file).lexically_normal().string());
        }
    }
    return files;
}

std::optional<Entry> desktopEntry(const fs::path& file) {
    const auto value = [&file](std::string_view key) {
        return iniValue(file, "Desktop Entry", key).value_or("");
    };
    if (value("Type") != "Application" || value("NoDisplay") == "true" ||
        value("Hidden") == "true") {
        return std::nullopt;
    }
    std::vector<std::string> command = execCommand(file, value("Exec"), value("Name"));
    if (command.empty()) {
        return std::nullopt;
    }
    // The game is the program it runs; the entry itself only when that is no file.
    const fs::path program = programOf(command);
    std::error_code error;
    const bool runsFile = program.is_absolute() && fs::is_regular_file(program, error);
    Entry entry{.id = idOf(file),
                .title = value("Name").empty() ? file.stem().string() : value("Name"),
                .file = runsFile ? program : file,
                .workingDirectory = fs::path{value("Path")},
                .origin = own::Origin::Folder,
                .originId = file.string(),
                .icon = fs::path{value("Icon")},
                .command = std::move(command),
                .boxArt = value(boxArtKey).empty() ? value(formerBoxArtKey) : value(boxArtKey),
                .portLabel = labelOf(desktopString(value(portLabelKey))),
                .portGames = value(portGamesKey),
                .portOnline = value(portOnlineKey)};
    entry.modFiles = modFilesOf(desktopString(value(modsKey)), entry.file.parent_path());
    entry.pictures = picturesOf(
        [&value](std::string_view key) {
            return desktopString(value(key));
        },
        entry.file.parent_path());
    for (const std::string& word : entry.command) {
        if (std::string app = steamAppOf(word); !app.empty()) {
            entry.steamAppId = std::move(app);
        }
    }
    return entry;
}

/// How well `file` stands for the game in `subfolder`: its name the folder's beats the larger.
std::pair<bool, std::uintmax_t> scoreOf(const fs::path& file, const fs::path& subfolder) {
    std::error_code error;
    const std::uintmax_t size = fs::file_size(file, error);
    const std::string stem = titleKey(file.stem().string());
    return {!stem.empty() && titleKey(subfolder.filename().string()).starts_with(stem),
            error ? 0 : size};
}

/// The program that stands for the game in `subfolder`; none when it holds no game.
std::optional<fs::path> programIn(const fs::path& subfolder, Host host) {
    std::optional<fs::path> best;
    std::error_code error;
    for (const fs::directory_entry& entry : fs::directory_iterator{subfolder, error}) {
        const fs::path& file = entry.path();
        std::error_code type;
        const bool program =
            (own::isWindowsProgram(file) || (host == Host::Linux && isLinuxProgram(file))) &&
            entry.is_regular_file(type);
        if (!program || notAGame(file.stem().string())) {
            continue;
        }
        if (!best || scoreOf(file, subfolder) > scoreOf(*best, subfolder)) {
            best = file;
        }
    }
    return best;
}

std::optional<Entry> bundleEntry(const fs::path& app) {
    const MacBundle bundle{app};
    fs::path executable = bundle.executable();
    if (!own::kindOf(executable)) {
        return std::nullopt;
    }
    return Entry{.id = idOf(app),
                 .title = bundle.title(),
                 .file = std::move(executable),
                 .origin = own::Origin::Folder,
                 .originId = app.string(),
                 .icon = bundle.iconFile(),
                 .boxArt = bundle.value(boxArtKey),
                 .portLabel = labelOf(bundle.value(portLabelKey)),
                 .portGames = bundle.value(portGamesKey),
                 .portOnline = bundle.value(portOnlineKey),
                 .modFiles = modFilesOf(bundle.value(modsKey), app / "Contents" / "Resources"),
                 .pictures = picturesOf(
                     [&bundle](std::string_view key) {
                         return bundle.value(key);
                     },
                     app / "Contents" / "Resources")};
}

/// Adds `entry` unless another way to the same file was found first.
void keep(std::vector<Entry>& games, std::set<fs::path>& started, std::optional<Entry> entry) {
    if (!entry || (entry->command.empty() && !started.insert(entry->file).second)) {
        return;
    }
    // A shortcut's command may name a program that the scan reaches on its own.
    for (const std::string& word : entry->command) {
        started.emplace(word);
    }
    games.push_back(*std::move(entry));
}

/// `folder`'s visible files and folders, sorted, so a scan comes out the same each time.
std::vector<fs::directory_entry> listed(const fs::path& folder) {
    std::vector<fs::directory_entry> entries;
    std::error_code error;
    for (const fs::directory_entry& entry :
         fs::directory_iterator{folder, fs::directory_options::skip_permission_denied, error}) {
        if (!entry.path().filename().string().starts_with('.')) {
            entries.push_back(entry);
        }
    }
    if (error) {
        lucent::warn("own-games", "games folder {}: {}", folder.string(), error.message());
    }
    std::ranges::sort(entries, {}, [](const fs::directory_entry& entry) {
        return entry.path();
    });
    return entries;
}

bool isDirectory(const fs::directory_entry& entry) {
    std::error_code error;
    return entry.is_directory(error);
}

void scanMac(const fs::path& folder, std::vector<Entry>& games, std::set<fs::path>& started) {
    const auto bundles = [&](const fs::path& within) {
        for (const fs::directory_entry& entry : listed(within)) {
            if (extensionOf(entry.path()) == ".app" && !notAGame(entry.path().stem().string())) {
                keep(games, started, bundleEntry(entry.path()));
            }
        }
    };
    bundles(folder);
    for (const fs::directory_entry& entry : listed(folder)) {
        if (isDirectory(entry) && extensionOf(entry.path()) != ".app") {
            bundles(entry.path());
        }
    }
}

} // namespace

std::string idOf(const fs::path& found) {
    constexpr std::uint64_t offsetBasis = 14695981039346656037ULL;
    constexpr std::uint64_t prime = 1099511628211ULL;
    std::uint64_t hash = offsetBasis;
    for (const char c : found.generic_string()) {
        hash = (hash ^ static_cast<unsigned char>(c)) * prime;
    }
    std::array<char, 16> digits{};
    const auto end = std::to_chars(digits.data(), digits.data() + digits.size(), hash, 16);
    return "folder-" + std::string{digits.data(), end.ptr};
}

Host thisHost() noexcept {
#ifdef _WIN32
    return Host::Windows;
#elif defined(__APPLE__)
    return Host::Mac;
#else
    return Host::Linux;
#endif
}

bool notAGame(std::string_view name) {
    const std::string key = titleKey(name);
    if (among(storeClients, key)) {
        return true;
    }
    if (key.size() > innoUninstaller.size() && key.starts_with(innoUninstaller) &&
        std::ranges::all_of(key.substr(innoUninstaller.size()), [](unsigned char c) {
            return std::isdigit(c) != 0;
        })) {
        return true;
    }
    if (std::ranges::any_of(toolParts, [&key](std::string_view part) {
            return key.find(part) != std::string::npos;
        })) {
        return true;
    }
    return std::ranges::any_of(wordsOf(name), [](const std::string& word) {
        return among(toolWords, word);
    });
}

bool isShortcut(const fs::path& file) {
    const std::string extension = extensionOf(file);
    return extension == ".lnk" || extension == ".url" || extension == ".desktop";
}

std::optional<Entry> shortcutEntry(const fs::path& file) {
    if (notAGame(file.stem().string())) {
        return std::nullopt;
    }
    const std::string extension = extensionOf(file);
    if (extension == ".lnk") {
        return linkEntry(file);
    }
    if (extension == ".url") {
        return urlEntry(file);
    }
    return extension == ".desktop" ? desktopEntry(file) : std::nullopt;
}

/// Whether the `.desktop` entry `file` is in the Game category and not the Emulator one.
bool listsAsGame(const fs::path& file) {
    const std::string categories = iniValue(file, "Desktop Entry", "Categories").value_or("");
    bool game = false;
    for (const auto part : std::views::split(categories, ';')) {
        const std::string_view category{part.begin(), part.end()};
        if (category == "Emulator") {
            return false;
        }
        game = game || category == "Game";
    }
    return game;
}

/// Whether `command` has a store client start one of its games, as the shortcuts it makes do.
bool startedByStore(const std::vector<std::string>& command) {
    constexpr std::array<std::string_view, 3> schemes{"steam:", "lutris:", "heroic:"};
    return std::ranges::any_of(command, [&schemes](const std::string& word) {
        return std::ranges::any_of(schemes, [&word](std::string_view scheme) {
            return word.starts_with(scheme);
        });
    });
}

fs::path programOf(const std::vector<std::string>& command) {
    auto word = command.begin();
    if (word != command.end() && fs::path{*word}.filename() == "env") {
        ++word;
        while (word != command.end() && word->find('=') != std::string::npos) {
            ++word;
        }
    }
    return word == command.end() ? fs::path{} : fs::path{*word};
}

fs::path applicationsOf(const fs::path& xdgDataHome) {
    return xdgDataHome / "applications";
}

std::vector<Entry> applicationEntries(const fs::path& applications) {
    std::vector<Entry> entries;
    std::error_code error;
    if (!fs::is_directory(applications, error)) {
        return entries;
    }
    for (const fs::directory_entry& entry : listed(applications)) {
        if (extensionOf(entry.path()) != ".desktop") {
            continue;
        }
        if (std::optional<Entry> app = desktopEntry(entry.path())) {
            app->saysGame = !app->boxArt.empty() || !app->portLabel.empty() ||
                            !app->portGames.empty() || !app->portOnline.empty() ||
                            !app->modFiles.empty() || app->pictures != own::Pictures{} ||
                            (listsAsGame(entry.path()) && !notAGame(app->title) &&
                             !startedByStore(app->command));
            entries.push_back(*std::move(app));
        }
    }
    return entries;
}

namespace {

/// A Flatpak's entry as a game. One with a `Gamepad` action is started by it, under the entry's own
/// name: a launcher's controller mode is a game where its desktop one is not. Its id is that
/// action's, `<entry>.Gamepad.desktop`, as when Prism Launcher had the mode as an entry of its own.
std::optional<Entry> flatpakGame(const fs::path& file) {
    std::optional<Entry> game = desktopEntry(file);
    if (!game) {
        return std::nullopt;
    }
    const std::string exec = iniValue(file, "Desktop Action Gamepad", "Exec").value_or("");
    std::vector<std::string> command = execCommand(file, exec, game->title);
    if (command.empty()) {
        return notAGame(game->title) ? std::nullopt : game;
    }
    game->command = std::move(command);
    game->id = idOf(file.parent_path() / (file.stem().string() + ".Gamepad.desktop"));
    return game;
}

} // namespace

std::vector<fs::path> flatpakExports(const fs::path& xdgDataHome) {
    return {xdgDataHome / "flatpak" / "exports" / "share", "/var/lib/flatpak/exports/share"};
}

std::vector<Entry> flatpakGames(const std::vector<fs::path>& exports) {
    std::vector<Entry> games;
    std::set<fs::path> apps;
    for (const fs::path& share : exports) {
        const fs::path applications = share / "applications";
        std::error_code error;
        if (!fs::is_directory(applications, error)) {
            continue;
        }
        for (const fs::directory_entry& entry : listed(applications)) {
            const fs::path& file = entry.path();
            if (extensionOf(file) != ".desktop" || apps.contains(file.filename()) ||
                !listsAsGame(file)) {
                continue;
            }
            if (std::optional<Entry> game = flatpakGame(file)) {
                apps.insert(file.filename());
                games.push_back(*std::move(game));
            }
        }
    }
    return games;
}

std::optional<Entry> gameIn(const fs::path& folder, Host host) {
    if (host == Host::Mac) {
        return bundleEntry(folder);
    }
    const std::optional<fs::path> program = programIn(folder, host);
    return program ? std::optional{programEntry(*program, folder.parent_path())} : std::nullopt;
}

std::vector<Entry> scan(const fs::path& folder, Host host) {
    std::vector<Entry> games;
    std::set<fs::path> started;
    if (host == Host::Mac) {
        scanMac(folder, games, started);
        return games;
    }
    const std::vector<fs::directory_entry> entries = listed(folder);
    for (const fs::directory_entry& entry : entries) {
        const std::string extension = extensionOf(entry.path());
        if (host == Host::Windows ? extension == ".lnk" || extension == ".url"
                                  : extension == ".desktop") {
            keep(games, started, shortcutEntry(entry.path()));
        }
    }
    for (const fs::directory_entry& entry : entries) {
        const fs::path& file = entry.path();
        if (host == Host::Linux && !isDirectory(entry) && isLinuxProgram(file) &&
            !notAGame(file.stem().string())) {
            keep(games, started, programEntry(file, folder));
        }
    }
    for (const fs::directory_entry& entry : entries) {
        if (!isDirectory(entry) || notAGame(entry.path().filename().string())) {
            continue;
        }
        if (const std::optional<fs::path> program = programIn(entry.path(), host)) {
            Entry game = programEntry(*program, folder);
            game.folder = entry.path();
            keep(games, started, std::move(game));
        }
    }
    return games;
}

} // namespace opensu::library::folder
