#include "steam.hpp"
#include "fileio/atomic_write.hpp"
#include "fileio/read_whole.hpp"
#include "game_builds.hpp"
#include "steam_compat.hpp"
#include "steam_host.hpp"
#include "store_builds.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <map>
#include <numeric>
#include <ranges>
#include <set>
#include <span>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>
#include <vector>

#include <nlohmann/json.hpp>

#include "lucent/log.h"

#include "vdf/node.hpp"

namespace opensu::library::steam {
namespace {

namespace fs = std::filesystem;
using vdf::Node;

/// Whether `folder` holds a program the game could start from: an .exe, a script or a file
/// marked executable, or a macOS .app, within the depth game builds put them (an Unreal game's
/// is four folders down). Steam's own uninstall can leave a folder of saves and caches behind,
/// which is no install. A folder too big to look through in full counts as holding one.
bool holdsProgram(const fs::path& folder) {
    constexpr int maxDepth = 4;
    constexpr int maxEntries = 20000;
    std::error_code ec;
    fs::recursive_directory_iterator it{folder, fs::directory_options::skip_permission_denied, ec};
    int seen = 0;
    for (; !ec && it != fs::recursive_directory_iterator{}; it.increment(ec)) {
        if (++seen > maxEntries) {
            return true;
        }
        const fs::directory_entry& entry = *it;
        std::string extension = entry.path().extension().string();
        std::ranges::transform(extension, extension.begin(), [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        std::error_code typeError;
        if (entry.is_directory(typeError)) {
            if (extension == ".app") {
                return true;
            }
            if (it.depth() + 1 >= maxDepth) {
                it.disable_recursion_pending();
            }
            continue;
        }
        if (!entry.is_regular_file(typeError)) {
            continue;
        }
        if (extension == ".exe" || extension == ".sh" || extension == ".x86_64" ||
            extension == ".x86") {
            return true;
        }
        const fs::perms perms = entry.status(typeError).permissions();
        if (!typeError && (perms & fs::perms::owner_exec) != fs::perms::none) {
            return true;
        }
    }
    return false;
}

/// Artwork candidates, tried in order. Steam stores portrait art under one name
/// and, since 2023, landscape hero art under another; older caches hold only the
/// legacy grid images.
constexpr std::array<std::string_view, 8> portraitCandidates{
    "appcache/librarycache/{}/library_600x900.jpg",
    "appcache/librarycache/{}/library_600x900.png",
    "appcache/librarycache/{}/*/library_600x900.jpg",
    "appcache/librarycache/{}/*/library_600x900.png",
    "appcache/librarycache/{}_600x900.jpg",
    "config/grid/{}p.jpg",
    "config/grid/{}.jpg",
    "config/grid/{}p.png",
};

constexpr std::array<std::string_view, 6> wideCandidates{
    "appcache/librarycache/{}_library_hero.jpg",   "appcache/librarycache/{}_library_hero.png",
    "appcache/librarycache/{}/library_hero.jpg",   "appcache/librarycache/{}/library_hero.png",
    "appcache/librarycache/{}/*/library_hero.jpg", "appcache/librarycache/{}/*/library_hero.png",
};

constexpr std::array<std::string_view, 3> logoCandidates{
    "appcache/librarycache/{}_logo.png",
    "appcache/librarycache/{}/logo.png",
    "appcache/librarycache/{}/*/logo.png",
};

/// What a user's configuration says about one app.
struct PlayRecord {
    std::chrono::system_clock::time_point lastPlayed{};
    int playtimeMinutes{0};
    bool favourite{false};
};

/// True when the path exists and is a directory, with symlinks resolved so
/// artwork lookups do not depend on which path was discovered.
std::optional<fs::path> existingDirectory(const fs::path& path) {
    std::error_code ec;
    fs::path resolved = fs::weakly_canonical(path, ec);
    if (ec || !fs::is_directory(resolved, ec)) {
        return std::nullopt;
    }
    return resolved;
}

/// True when the directory holds both halves of a Steam install.
bool isInstallRoot(const fs::path& path) {
    return fs::is_directory(path / "steamapps") && fs::is_directory(path / "config");
}

/// The first candidate that is a readable file.
/// The file a candidate names, where a `*` component stands for any one folder (Steam's current
/// cache keeps each image in a hashed folder of its own).
std::optional<fs::path> matchOne(const fs::path& candidate) {
    std::error_code ec;
    fs::path prefix;
    for (auto part = candidate.begin(); part != candidate.end(); ++part) {
        if (*part != "*") {
            prefix /= *part;
            continue;
        }
        fs::path rest;
        for (auto tail = std::next(part); tail != candidate.end(); ++tail) {
            rest /= *tail;
        }
        for (const fs::directory_entry& entry : fs::directory_iterator{prefix, ec}) {
            if (std::optional<fs::path> found = matchOne(entry.path() / rest)) {
                return found;
            }
        }
        return std::nullopt;
    }
    if (fs::is_regular_file(candidate, ec)) {
        return candidate;
    }
    return std::nullopt;
}

fs::path firstExisting(const fs::path& root, std::span<const std::string_view> patterns,
                       std::string_view appId) {
    for (const std::string_view view : patterns) {
        const std::size_t slot = view.find("{}");
        if (slot == std::string_view::npos) {
            continue;
        }
        std::string filled{view.substr(0, slot)};
        filled.append(appId);
        filled.append(view.substr(slot + 2));
        if (std::optional<fs::path> found = matchOne(root / filled)) {
            return *found;
        }
    }
    return {};
}

/// Steam's own components are not games. App manifests carry no tool-versus-game
/// marker; that lives in appinfo.vdf (`common/type`, `steam_appinfo`), not read
/// here yet, so these are matched by the directory names Steam installs its
/// components under. Narrow and documented rather than silent, and recorded as a
/// stopgap in docs/project-state.md.
bool isSteamComponent(const std::string& installDir) {
    constexpr std::string_view prefixes[]{
        "Proton ", "SteamLinuxRuntime", "Steamworks Shared", "Steam Controller Configs", "SteamVR",
    };
    for (const std::string_view prefix : prefixes) {
        if (installDir.rfind(prefix, 0) == 0) {
            return true;
        }
    }
    return false;
}

/// Steam's own install flag, authoritative even when the game directory has been
/// moved or is a symlink.
/// StateFlags bits: the app is fully installed; an update must be applied before it runs.
constexpr unsigned long long kFullyInstalled = 4;
constexpr unsigned long long kUpdateRequired = 2;

/// Whether Steam's StateFlags `flags` carry `bit`.
bool hasStateFlag(long long flags, unsigned long long bit) {
    return (static_cast<unsigned long long>(flags) & bit) != 0;
}

bool stateFlagsInstalled(const Node& state) {
    const std::optional<long long> flags = state.integer({"StateFlags"});
    return flags.has_value() && hasStateFlag(*flags, kFullyInstalled);
}

/// StateUpdateRequired: Steam has a newer build (TargetBuildID) to apply over buildid.
bool stateFlagsUpdatePending(const Node& state) {
    const std::optional<long long> flags = state.integer({"StateFlags"});
    return flags.has_value() && hasStateFlag(*flags, kUpdateRequired);
}

/// The app ids in the Favorites collection of current Steam clients, which keep the player's
/// collections in `config/cloudstorage/cloud-storage-namespace-1.json` under
/// `user-collections.favorite` (pairs of key and entry; the entry's `value` is itself JSON).
std::vector<std::string> cloudFavourites(const fs::path& userDir) {
    std::ifstream file{userDir / "config" / "cloudstorage" / "cloud-storage-namespace-1.json"};
    if (!file) {
        return {};
    }
    const nlohmann::json entries = nlohmann::json::parse(file, nullptr, false);
    if (!entries.is_array()) {
        return {};
    }
    for (const nlohmann::json& pair : entries) {
        if (!pair.is_array() || pair.size() != 2 || pair[0] != "user-collections.favorite" ||
            !pair[1].is_object() || pair[1].value("is_deleted", false) ||
            !pair[1].contains("value") || !pair[1]["value"].is_string()) {
            continue;
        }
        const nlohmann::json collection =
            nlohmann::json::parse(pair[1]["value"].get<std::string>(), nullptr, false);
        std::vector<std::string> ids;
        if (collection.is_object() && collection.contains("added") &&
            collection["added"].is_array()) {
            for (const nlohmann::json& id : collection["added"]) {
                if (id.is_number_unsigned()) {
                    ids.push_back(std::to_string(id.get<std::uint64_t>()));
                }
            }
        }
        return ids;
    }
    return {};
}

/// Merges every user profile's app data. Later profiles win, which matches how
/// Steam treats a shared machine.
std::map<std::string, PlayRecord, std::less<>> loadUserData(const fs::path& root) {
    // Keyed by app id, because an app appears under both Apps and Favorites and
    // the two must merge rather than overwrite each other.
    std::map<std::string, PlayRecord, std::less<>> records;

    std::error_code ec;
    fs::directory_iterator entries{root / "userdata", ec};
    if (ec) {
        return records;
    }

    for (const fs::directory_entry& entry : entries) {
        if (!entry.is_directory()) {
            continue;
        }
        const std::string name = entry.path().filename().string();
        // "0" and "ac" are Steam's own bookkeeping directories.
        if (name == "0" || name == "ac") {
            continue;
        }
        for (const std::string& appId : cloudFavourites(entry.path())) {
            records[appId].favourite = true;
        }
        const std::optional<Node> doc = vdf::parseFile(entry.path() / "config" / "localconfig.vdf");
        if (!doc) {
            continue;
        }
        // The whole document is wrapped in this key.
        const Node& user = doc->block({"UserLocalConfigStore"}).value_or(*doc);

        if (const std::optional<Node> apps = user.block({"Software", "Valve", "Steam", "Apps"})) {
            for (const std::string& appId : apps->keys()) {
                const std::optional<Node> app = apps->block({appId});
                if (!app) {
                    continue;
                }
                PlayRecord record;
                if (const std::optional<std::string> raw = app->str({"LastPlayed"})) {
                    long long seconds = 0;
                    const auto [ptr, conv] =
                        std::from_chars(raw->data(), raw->data() + raw->size(), seconds);
                    if (conv == std::errc{} && ptr == raw->data() + raw->size() && seconds > 0) {
                        record.lastPlayed = std::chrono::system_clock::from_time_t(
                            static_cast<std::time_t>(seconds));
                    }
                }
                if (const std::optional<long long> minutes = app->integer({"Playtime"});
                    minutes && *minutes > 0) {
                    record.playtimeMinutes = static_cast<int>(*minutes);
                }
                if (app->block({"Categories"}).value_or(Node{}).has({"Favorites"})) {
                    record.favourite = true;
                }
                PlayRecord& stored = records[appId];
                stored.lastPlayed = record.lastPlayed;
                stored.playtimeMinutes = record.playtimeMinutes;
                stored.favourite = stored.favourite || record.favourite;
            }
        }

        if (const std::optional<Node> favourites =
                user.block({"Software", "Valve", "Steam", "Favorites"})) {
            for (const std::string& appId : favourites->keys()) {
                records[appId].favourite = true;
            }
        }
    }
    return records;
}

/// The app id from a manifest filename, ordered numerically so the catalog is
/// stable regardless of directory order.
std::string appIdOf(const fs::path& manifest) {
    std::string name = manifest.filename().string();
    constexpr std::string_view prefix{"appmanifest_"};
    if (name.starts_with(prefix)) {
        name.erase(0, prefix.size());
    }
    if (name.ends_with(".acf")) {
        name.erase(name.size() - 4);
    }
    return name;
}

bool lessByAppId(const fs::path& a, const fs::path& b) {
    return appIdOf(a) < appIdOf(b);
}

/// A library folder and the Steam install root it was found under.
struct LibraryLocation {
    const fs::path& root;
    const fs::path& path;
};

/// Reads one app manifest. Returns nothing when the manifest is unreadable or
/// carries no name.
std::optional<Game> readManifest(const LibraryLocation& library, const fs::path& manifestPath,
                                 const std::map<std::string, PlayRecord, std::less<>>& play) {
    const std::optional<Node> doc = vdf::parseFile(manifestPath);
    if (!doc) {
        return std::nullopt;
    }
    const std::optional<Node> state = doc->block({"AppState"});
    if (!state) {
        return std::nullopt;
    }
    const std::optional<std::string> name = state->str({"name"});
    if (!name || name->empty()) {
        return std::nullopt;
    }

    std::string appId = appIdOf(manifestPath);
    if (const std::optional<long long> declared = state->integer({"appid"});
        declared && *declared != 0) {
        appId = std::to_string(*declared);
    }
    const std::string installDir = state->str({"installdir"}).value_or("");
    if (isSteamComponent(installDir)) {
        return std::nullopt;
    }

    // Installed is the game's program being in its folder: a folder deleted by hand, or one
    // Steam's uninstall left holding only saves and caches, is a game to install again whatever
    // the manifest says, and one with its program is installed even while Steam's flags are
    // mid-update.
    bool installed = stateFlagsInstalled(*state);
    if (!installDir.empty()) {
        const fs::path folder = library.path / "steamapps" / "common" / installDir;
        std::error_code ec;
        installed = fs::is_directory(folder, ec) && holdsProgram(folder);
    }

    Game game;
    // The id prefix is a stable key, not the display label, and matches the
    // other sources' lowercase scheme.
    game.id = "steam:" + appId;
    game.source = Source::Steam;
    game.sourceId = appId;
    game.title = *name;
    game.installed = installed;
    game.updateAvailable = installed && stateFlagsUpdatePending(*state);
    if (installed && !installDir.empty()) {
        game.installFolder = library.path / "steamapps" / "common" / installDir;
    }
    game.launch = LaunchSpec{.program = "steam", .args = {"-applaunch", appId}};
    game.processHint = processHint(appId, installDir);

    if (const auto found = play.find(appId); found != play.end()) {
        const PlayRecord& record = found->second;
        game.playtimeMinutes = record.playtimeMinutes;
        game.favourite = record.favourite;
        if (record.lastPlayed != std::chrono::system_clock::time_point{}) {
            game.lastPlayed = record.lastPlayed;
        }
    }

    game.artwork = firstExisting(library.root, portraitCandidates, appId);
    game.artworkWide = firstExisting(library.root, wideCandidates, appId);
    game.logo = firstExisting(library.root, logoCandidates, appId);
    return game;
}

/// Reads every app manifest in one library folder.
std::vector<Game> readLibrary(const fs::path& root, const fs::path& libraryPath,
                              const std::map<std::string, PlayRecord, std::less<>>& play) {
    std::vector<fs::path> manifests;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{libraryPath / "steamapps", ec}) {
        if (!entry.is_regular_file()) {
            continue;
        }
        // Steam reads only `appmanifest_<appid>.acf`; a `.tmp` it left from a write is no install.
        const std::string name = entry.path().filename().string();
        if (name.starts_with("appmanifest_") && name.ends_with(".acf")) {
            manifests.push_back(entry.path());
        }
    }
    if (ec) {
        return {};
    }
    std::ranges::sort(manifests, lessByAppId);

    std::vector<Game> games;
    for (const fs::path& manifest : manifests) {
        if (std::optional<Game> game =
                readManifest(LibraryLocation{root, libraryPath}, manifest, play)) {
            games.push_back(std::move(*game));
        }
    }
    return games;
}

/// Drops folders with no steamapps directory, then returns one entry per
/// distinct path and per distinct content id. Steam keeps entries for drives
/// that are not mounted, and a stale one must never win over a mounted one that
/// holds the games.
std::vector<LibraryFolder> presentFolders(const std::vector<LibraryFolder>& candidates) {
    std::vector<LibraryFolder> out;
    std::vector<fs::path> seenPaths;
    std::vector<std::string> seenIds;

    for (const LibraryFolder& folder : candidates) {
        if (std::ranges::find(seenPaths, folder.path) != seenPaths.end()) {
            continue;
        }
        if (!fs::is_directory(folder.path / "steamapps")) {
            continue;
        }
        seenPaths.push_back(folder.path);
        if (!folder.contentId.empty()) {
            if (std::ranges::find(seenIds, folder.contentId) != seenIds.end()) {
                continue;
            }
            seenIds.push_back(folder.contentId);
        }
        out.push_back(folder);
    }
    return out;
}

/// The extra libraries Steam records, accepting both layouts.
std::vector<LibraryFolder> readExtraFolders(const fs::path& root) {
    const std::optional<Node> doc = vdf::parseFile(root / "steamapps" / "libraryfolders.vdf");
    if (!doc) {
        return {};
    }
    for (std::string_view key : {"libraryfolders", "LibraryFolders"}) {
        const std::optional<Node> block = doc->block({key});
        if (!block) {
            continue;
        }
        std::vector<LibraryFolder> folders;
        for (const std::string& entry : block->keys()) {
            const std::optional<vdf::Node::Value> value = block->find(entry);
            if (!value) {
                continue;
            }
            LibraryFolder folder;
            if (const std::string* text = std::get_if<std::string>(&*value); text != nullptr) {
                // Legacy layout: "1" "/mnt/games/SteamLibrary".
                folder.path = *text;
            } else if (const Node* child = std::get_if<Node>(&*value); child != nullptr) {
                // Current layout: "1" { "path" "..." "contentid" "..." }.
                folder.path = child->str({"path"}).value_or("");
                folder.contentId = child->str({"contentid"}).value_or("");
                if (const std::optional<Node> apps = child->block({"apps"})) {
                    for (const std::string& app : apps->keys()) {
                        const long long bytes = apps->integer({app}).value_or(0);
                        folder.apps[app] = static_cast<std::uint64_t>(std::max(bytes, 0LL));
                    }
                }
            }
            if (folder.path.empty()) {
                continue;
            }
            if (std::optional<fs::path> resolved = existingDirectory(folder.path)) {
                folder.path = *resolved;
            }
            folders.push_back(std::move(folder));
        }
        return folders;
    }
    return {};
}

} // namespace

Library Library::discover(const fs::path& home, const std::vector<fs::path>& explicitRoots) {
    std::vector<fs::path> candidates = explicitRoots;
    if (candidates.empty()) {
        candidates = standardRoots(home);
    }

    Library library;
    std::vector<fs::path> seen;
    for (const fs::path& candidate : candidates) {
        const std::optional<fs::path> resolved = existingDirectory(candidate);
        if (!resolved) {
            continue;
        }
        if (std::ranges::find(seen, *resolved) != seen.end()) {
            continue;
        }
        if (!isInstallRoot(*resolved)) {
            continue;
        }
        seen.push_back(*resolved);
        library.roots_.push_back(*resolved);
    }
    return library;
}

std::vector<LibraryFolder> Library::libraryFolders() const {
    std::vector<LibraryFolder> folders;
    for (const fs::path& root : roots_) {
        // The install root always comes first so its own manifests win.
        folders.push_back(LibraryFolder{.path = root});
        const std::size_t rootAt = folders.size() - 1;
        for (LibraryFolder& extra : readExtraFolders(root)) {
            // Windows' registry spells the root "c:/program files (x86)/steam".
            std::error_code ec;
            if (extra.path != root && !fs::equivalent(extra.path, root, ec)) {
                folders.push_back(std::move(extra));
            } else {
                folders[rootAt].apps = std::move(extra.apps);
            }
        }
    }
    return presentFolders(folders);
}

std::optional<fs::path> Library::manifestOf(std::string_view appId) const {
    const std::string file = "appmanifest_" + std::string{appId} + ".acf";
    for (const LibraryFolder& folder : libraryFolders()) {
        std::error_code ec;
        if (fs::is_regular_file(folder.path / "steamapps" / file, ec)) {
            return folder.path / "steamapps" / file;
        }
    }
    return std::nullopt;
}

namespace {

/// The AppState block of the app's manifest in `library`.
std::optional<Node> appState(const Library& library, std::string_view appId) {
    const std::optional<fs::path> manifest = library.manifestOf(appId);
    const std::optional<Node> doc = manifest ? vdf::parseFile(*manifest) : std::nullopt;
    return doc ? doc->block({"AppState"}) : std::nullopt;
}

} // namespace

bool Library::installed(std::string_view appId) const {
    const std::optional<Node> state = appState(*this, appId);
    return state && stateFlagsInstalled(*state) && !stateFlagsUpdatePending(*state);
}

std::optional<AppUpdate> Library::update(std::string_view appId) const {
    const std::optional<Node> state = appState(*this, appId);
    if (!state) {
        return std::nullopt;
    }
    return AppUpdate{.pending = stateFlagsUpdatePending(*state),
                     .result = state->integer({"UpdateResult"}).value_or(0)};
}

std::vector<Game> Library::list() const {
    if (roots_.empty()) {
        throw SourceAbsent{"no Steam installation found"};
    }

    std::vector<Game> games;
    std::vector<std::string> seen;
    std::vector<std::string> problems;

    for (const fs::path& root : roots_) {
        const std::map<std::string, PlayRecord, std::less<>> play = loadUserData(root);
        for (const LibraryFolder& folder : libraryFolders()) {
            std::vector<Game> found;
            try {
                found = readLibrary(root, folder.path, play);
            } catch (const std::exception& error) {
                problems.push_back(folder.path.string() + ": " + error.what());
                continue;
            }
            for (Game& game : found) {
                // One app id is one tile, even when Steam lists the same app in
                // two library folders.
                if (std::ranges::find(seen, game.id) != seen.end()) {
                    continue;
                }
                seen.push_back(game.id);
                games.push_back(std::move(game));
            }
        }
    }

    if (games.empty() && !problems.empty()) {
        throw std::runtime_error{std::accumulate(problems.begin(), problems.end(), std::string{},
                                                 [](const std::string& acc, const std::string& p) {
                                                     return acc.empty() ? p : acc + "; " + p;
                                                 })};
    }
    for (const std::string& problem : problems) {
        lucent::warn("steam", "library folder unreadable: {}", problem);
    }
    return games;
}

Provider::Provider(Library library, fumarole::Installs fumarole, bool steamClient,
                   bool throughFumarole, std::filesystem::path ownedKept, const CopyPicks* picks)
    : library_{std::move(library)}, fumarole_{std::move(fumarole)}, steamClient_{steamClient},
      throughFumarole_{throughFumarole}, ownedKept_{std::move(ownedKept)}, picks_{picks} {
}

bool Provider::refusing() const {
    return refusedUntil_ && std::chrono::steady_clock::now() < *refusedUntil_;
}

std::optional<Notice> Provider::notice() const {
    return notice_;
}

bool Provider::hasFriends() const {
    return throughFumarole_ && !fumarole_.program.empty();
}

void Provider::waitAfter(const fumarole::SignInRefused& refused) {
    refusedUntil_ = std::chrono::steady_clock::now() + refusedRetryAfter;
    notice_ = Notice{.text = refused.what(), .signInAgain = refused.signInAgain()};
    lucent::warn("library", "{} fumarole is asked again in {} min", refused.what(),
                 std::chrono::duration_cast<std::chrono::minutes>(refusedRetryAfter).count());
}

std::optional<std::chrono::seconds> Provider::listAgainIn() const {
    if (refusedUntil_) {
        return std::max(std::chrono::seconds{1},
                        std::chrono::ceil<std::chrono::seconds>(*refusedUntil_ -
                                                                std::chrono::steady_clock::now()));
    }
    if (ownedStale_) {
        return ownedRetryAfter;
    }
    return std::nullopt;
}

void Provider::askAnew() {
    ownedAnew_ = true;
    updatesAnew_ = true;
}

void Provider::askLibrary(const std::string& listing) {
    refusedUntil_.reset();
    notice_.reset();
    try {
        fumarole::AccountLibrary library = fumarole_.library();
        owned_ = std::move(library.owned);
        ownedStale_ = false;
        updates_ = std::move(library.updates);
        updatesAnew_ = false;
        updatesListing_ = listing;
        updatesAsked_ = std::chrono::steady_clock::now();
        std::string error;
        if (!ownedKept_.empty() && !fileio::writeWhole(ownedKept_, library.ownedList, error)) {
            lucent::warn("library", "cannot keep fumarole's list of owned games: {}", error);
        }
        return;
    } catch (const fumarole::SignedOut&) {
        owned_.reset();
        ownedStale_ = false;
        std::error_code removed;
        fs::remove(ownedKept_, removed);
        throw;
    } catch (const fumarole::SignInRefused& refused) {
        ownedStale_ = true;
        waitAfter(refused);
    } catch (const fumarole::TooOld& old) {
        ownedStale_ = true;
        notice_ = Notice{.text = old.what()};
        lucent::warn("library", "{}", old.what());
    } catch (const std::runtime_error& error) {
        ownedStale_ = true;
        lucent::warn("library", "{}; the last list is kept and asked for again in {} s",
                     error.what(), ownedRetryAfter.count());
    }
    if (owned_) {
        return;
    }
    owned_.emplace();
    if (ownedKept_.empty()) {
        return;
    }
    std::string error;
    if (const std::optional<std::string> kept = fileio::readWhole(ownedKept_, error)) {
        try {
            owned_ = fumarole::parseOwned(*kept);
        } catch (const std::runtime_error& unreadable) {
            lucent::warn("library", "the kept list of owned games is unreadable: {}",
                         unreadable.what());
        }
    }
}

namespace {

/// Whether two folders are the same however each is spelt (`/home` is `/var/home` on Bazzite).
bool sameFolder(const fs::path& a, const fs::path& b) {
    std::error_code error;
    return fs::weakly_canonical(a, error) == fs::weakly_canonical(b, error);
}

/// fumarole's update check is asked again after this long, so updates released since show up.
constexpr auto updateCheckAge = std::chrono::minutes{30};

} // namespace

void Provider::markUpdates(std::vector<Game>& games, const std::string& listing) {
    const auto now = std::chrono::steady_clock::now();
    const bool due = updatesAnew_ || !updates_ || listing != updatesListing_ ||
                     now - updatesAsked_ >= updateCheckAge;
    if (due && !refusing()) {
        try {
            if (std::optional<std::vector<fumarole::InstallUpdate>> checked = fumarole_.updates()) {
                updates_ = std::move(*checked);
            }
            // A failed check keeps the last one and is not asked again until the next is due.
            updatesAnew_ = false;
            updatesListing_ = listing;
            updatesAsked_ = now;
            if (std::exchange(refusedUntil_, std::nullopt)) {
                notice_.reset();
            }
        } catch (const fumarole::SignInRefused& refused) {
            // Still due, once the wait is over.
            waitAfter(refused);
        }
    }
    // `install` is a `Game` or the `BuildInstall` of its other build.
    const auto mark = [this](const std::string& appId, auto& install) {
        install.updateAvailable = false;
        if (!updates_) {
            return;
        }
        for (const fumarole::InstallUpdate& update : *updates_) {
            if (update.appId != appId || !sameFolder(update.folder, install.installFolder)) {
                continue;
            }
            install.updateAvailable = install.updateAvailable || update.behind;
            if (install.fromFumarole) {
                install.routes = update.routes;
            }
        }
    };
    for (Game& game : games) {
        if (!game.installed) {
            game.updateAvailable = false;
            continue;
        }
        mark(game.sourceId, game);
        if (game.otherBuild) {
            mark(game.sourceId, *game.otherBuild);
        }
    }
}

namespace {

/// `game` is played from `copy`, fumarole's install of it; what Steam knows of the game stays.
void runFumaroles(Game& game, Game copy) {
    if (copy.otherBuild) {
        game.otherBuild = std::move(copy.otherBuild);
    }
    startFrom(game, takeInstall(copy));
}

/// fumarole has `copy` of `game` in a folder of its own beside Steam's install. Where Steam
/// installs only this OS's own build, fumarole's Windows one is no second copy but the game's other
/// build. Returns whether fumarole has the build Steam has as well.
bool besideSteams(Game& game, Game& copy) {
    if (fumaroleOwnOs.empty()) {
        return true;
    }
    if (copy.windowsInstall) {
        game.otherBuild = takeInstall(copy);
        return false;
    }
    if (copy.otherBuild) {
        game.otherBuild = std::exchange(copy.otherBuild, std::nullopt);
    }
    return true;
}

} // namespace

std::vector<Game> Provider::list(const std::stop_token& /*stop*/) {
    std::string listing;
    std::vector<Game> fumarole = fumarole_.games(&listing);
    std::vector<Game> games;
    bool steamHere = true;
    try {
        games = library_.list();
    } catch (const SourceAbsent&) {
        steamHere = false;
        if (fumarole_.program.empty()) {
            throw;
        }
    }
    // fumarole is the store with no Steam here, or when Steam is added through it: every owned
    // game it can install is listed.
    const bool ownedListed = !fumarole_.program.empty() && (!steamHere || throughFumarole_);
    const bool anew = ownedListed && std::exchange(ownedAnew_, false);
    if (ownedListed && (anew || ((!owned_ || ownedStale_) && !refusing()))) {
        askLibrary(listing);
    }
    if (ownedListed && owned_) {
        for (const Game& game : *owned_) {
            const auto made = std::ranges::find(fumarole, game.id, &Game::id);
            const auto known = std::ranges::find(games, game.id, &Game::id);
            // An install says nothing of the builds there are besides it.
            if (made != fumarole.end()) {
                made->builds = game.builds;
            }
            if (known != games.end()) {
                known->builds = game.builds;
            } else if (made == fumarole.end()) {
                games.push_back(game);
            }
        }
    }
    for (Game& installed : fumarole) {
        const auto known = std::ranges::find(games, installed.id, &Game::id);
        if (known != games.end() && known->installed &&
            sameFolder(known->installFolder, installed.installFolder)) {
            // One install both have; where fumarole updated it, Steam's manifest may still say it
            // is behind.
            known->updateAvailable = false;
            if (installed.otherBuild) {
                known->otherBuild = std::exchange(installed.otherBuild, std::nullopt);
            }
            if (installed.fromFumarole && steamClient_) {
                known->steamAndFumarole = true;
                if (picks_ != nullptr && picks_->fumarole(known->id)) {
                    runFumaroles(*known, std::move(installed));
                }
            }
        } else if (!installed.fromFumarole) {
            // A build fumarole cannot run here is a game only through Steam's own record.
        } else if (known == games.end()) {
            games.push_back(std::move(installed));
        } else if (!known->installed) {
            runFumaroles(*known, std::move(installed));
        } else if (besideSteams(*known, installed)) {
            known->steamAndFumarole = true;
            if (picks_ != nullptr && picks_->fumarole(known->id)) {
                runFumaroles(*known, std::move(installed));
            }
        }
    }
    if (!steamClient_ && !fumarole_.program.empty()) {
        const auto steamInstalled = [](const Game& game) {
            return game.installed && !game.fromFumarole && !game.installFolder.empty();
        };
        // Off macOS an install is the game's Windows build or this OS's own.
        std::set<std::string, std::less<>> windows;
        if (fumaroleOwnOs.empty()) {
            std::vector<std::string> ids;
            for (const Game& game : games) {
                if (steamInstalled(game)) {
                    ids.push_back(game.sourceId);
                }
            }
            windows = windowsBuilds(library_, ids);
        }
        for (Game& game : games) {
            if (steamInstalled(game)) {
                fumarole::launchThrough(game, fumarole_.program, windows.contains(game.sourceId));
            }
        }
    }
    // Where fumarole is the store, its update check says what needs an update, not the Steam
    // client's records, which only that client keeps current.
    if (ownedListed) {
        markUpdates(games, listing);
    }
    return games;
}

} // namespace opensu::library::steam