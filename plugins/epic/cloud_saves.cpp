#include "cloud_saves.hpp"

#include <algorithm>
#include <chrono>
#include <format>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <system_error>
#include <utility>

#include <nlohmann/json.hpp>

#include "clock/file_time.hpp"
#include "clock/iso_time.hpp"
#include "digest.hpp"
#include "fileio/atomic_write.hpp"
#include "fileio/ignoring_case.hpp"
#include "fileio/read_whole.hpp"
#include "lucent/text.h"
#include "manifest.hpp"
#include "save_build.hpp"

namespace opensu::epic {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::size_t largestAnswer = std::size_t{16} * 1024 * 1024;
/// Of one file in the cloud, and of all of a game's saves.
constexpr std::size_t largestSaves = std::size_t{1024} * 1024 * 1024;
constexpr std::string_view setEnd = ".manifest";
constexpr std::string_view setFolder = "manifests/";

std::string textAt(const json& document, const char* field) {
    const auto found = document.find(field);
    return found != document.end() && found->is_string() ? found->get<std::string>()
                                                         : std::string{};
}

std::string nameOf(std::chrono::sys_seconds at) {
    return std::format("{:%Y.%m.%d-%H.%M.%S}", at);
}

/// Whether `text` is `pattern`, whose `*` stands for any run of characters and `?` for one.
bool matches(std::string_view text, std::string_view pattern) {
    std::size_t at = 0;
    std::size_t in = 0;
    std::optional<std::size_t> star;
    std::size_t tried = 0;
    while (at < text.size()) {
        if (in < pattern.size() && pattern[in] == '*') {
            star = in++;
            tried = at;
        } else if (in < pattern.size() && (pattern[in] == '?' || pattern[in] == text[at])) {
            ++in;
            ++at;
        } else if (star) {
            in = *star + 1;
            at = ++tried;
        } else {
            return false;
        }
    }
    return pattern.find_first_not_of('*', in) == std::string_view::npos;
}

bool anyOf(const std::vector<std::string>& patterns, std::string_view path) {
    return std::ranges::any_of(patterns, [path](const std::string& pattern) {
        return (pattern.ends_with('/') && path.starts_with(pattern)) || path.ends_with(pattern) ||
               matches(path, pattern);
    });
}

/// The saves here, by path in their folder.
std::map<std::string, fs::path> savesIn(const SavePlace& place) {
    std::map<std::string, fs::path> saves;
    std::error_code ec;
    if (!fs::is_directory(place.folder, ec)) {
        return saves;
    }
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator{place.folder}) {
        std::string path = entry.path().lexically_relative(place.folder).generic_string();
        if (entry.is_regular_file() && isSave(place.rules, path)) {
            saves.emplace(std::move(path), entry.path());
        }
    }
    return saves;
}

bool isInside(const fs::path& path, const fs::path& folder) {
    const fs::path inside = path.lexically_relative(folder);
    return !folder.empty() && !inside.empty() && *inside.begin() != "..";
}

} // namespace

fs::path saveFolder(const SaveRules& rules, const fs::path& game, const UserFolders& user,
                    const std::string& account) {
    // Epic's names for the folders, in any case, each a step of its own.
    const std::map<std::string, fs::path> ofUser{{"{appdata}", user.localAppData},
                                                 {"{userdir}", user.documents},
                                                 {"{userprofile}", user.profile},
                                                 {"{usersavedgames}", user.savedGames}};
    std::string place = rules.folder;
    std::ranges::replace(place, '\\', '/');
    fs::path base;
    std::string steps;
    bool first = true;
    for (std::size_t at = 0; at < place.size();) {
        const std::size_t end = std::min(place.find('/', at), place.size());
        const std::string step = place.substr(at, end - at);
        const std::string folded = lucent::text::ascii_lower(step);
        at = end + 1;
        if (first && folded == "{installdir}") {
            base = game;
        } else if (const auto known = ofUser.find(folded); first && known != ofUser.end()) {
            base = known->second;
            if (known->second != user.profile && isInside(known->second, user.profile)) {
                // A place may lead out of it, to another folder of the user's.
                base = user.profile;
                steps = known->second.lexically_relative(user.profile).generic_string();
            }
        } else if (folded == "{epicid}") {
            steps += "/" + account;
        } else if (step == ".." && !steps.empty()) {
            // Taken away here, so that no link is followed on the way up.
            const std::size_t last = steps.rfind('/');
            steps.erase(last == std::string::npos ? 0 : last);
        } else if (first || step == "..") {
            throw std::runtime_error{"Epic keeps this game's saves in a place that is not known: " +
                                     rules.folder};
        } else {
            steps += "/" + step;
        }
        first = false;
    }
    const fs::path folder = fileio::underIgnoringCase(base, steps).lexically_normal();
    if (first || base.empty() || !(folder == base || isInside(folder, base))) {
        throw std::runtime_error{"Epic keeps this game's saves in a place that is not known: " +
                                 rules.folder};
    }
    return folder;
}

bool isSave(const SaveRules& rules, std::string_view path) {
    return (rules.only.empty() || anyOf(rules.only, path)) && !anyOf(rules.never, path);
}

// Named as "2026.11.04-18.09.00.manifest".
std::int64_t CloudSaves::madeAt(std::string_view name) {
    constexpr std::size_t stamp = 19;
    if (name.size() != stamp + setEnd.size()) {
        return 0;
    }
    std::string iso{name.substr(0, stamp)};
    iso[4] = '-';
    iso[7] = '-';
    iso[10] = 'T';
    iso[13] = ':';
    iso[16] = ':';
    return clock::parseIsoTime(iso).value_or(0);
}

std::map<std::string, CloudSaves::File>
CloudSaves::files(const std::stop_token& stop, const std::string& app,
                  const std::vector<std::string>& wanted) const {
    std::vector<std::string> headers{std::string{userAgent}, session_.header(stop)};
    net::WebClient::Sent sent;
    if (!wanted.empty()) {
        headers.emplace_back("Content-Type: application/json");
        sent.body = json{{"files", wanted}}.dump();
    }
    const std::string url = hosts_.storage + "/api/v1/access/egstore/savesync/" +
                            net::percentEncode(session_.player().id) + "/" +
                            net::percentEncode(app) + "/";
    const net::Result<net::WebClient::Answer> answer =
        web_.request(stop, url, headers, {.maxBody = largestAnswer}, sent);
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer) {
        throw std::runtime_error{"Epic's cloud did not answer (" + answer.error() + ")."};
    }
    if (answer->status == 401) {
        throw SignedOut{"Epic no longer takes the sign-in. Sign in again."};
    }
    const json document = json::parse(answer->body, nullptr, false);
    if (answer->status != 200 || !document.is_object() || !document.contains("files") ||
        !document["files"].is_object()) {
        throw std::runtime_error{"Epic's cloud did not answer (HTTP " +
                                 std::to_string(answer->status) + ")."};
    }
    std::map<std::string, File> files;
    const std::string folder = "/" + app + "/";
    for (const auto& [name, file] : document["files"].items()) {
        if (!file.is_object()) {
            continue;
        }
        // It is named with the account's folder in front, or as it was asked for.
        const std::size_t at = name.find(folder);
        files.emplace(at == std::string::npos ? name : name.substr(at + folder.size()),
                      File{.read = textAt(file, "readLink"),
                           .write = textAt(file, "writeLink"),
                           .changed = textAt(file, "lastModified")});
    }
    return files;
}

std::string CloudSaves::fetch(const std::stop_token& stop, const File& file) const {
    net::Result<net::WebClient::Answer> answer =
        web_.request(stop, file.read, {std::string{userAgent}}, {.maxBody = largestSaves});
    if (answer.stopped()) {
        throw Stopped{};
    }
    if (!answer || answer->status != 200) {
        throw std::runtime_error{
            "A save did not come from Epic's cloud (" +
            (answer ? "HTTP " + std::to_string(answer->status) : answer.error()) + ")."};
    }
    return std::move(answer->body);
}

CloudSaves::Set CloudSaves::newest(const std::stop_token& stop, const std::string& app) const {
    return newestOf(files(stop, app));
}

CloudSaves::Set CloudSaves::newestOf(const std::map<std::string, File>& files) {
    Set newest;
    std::pair<std::string, std::string> latest;
    for (const auto& [path, file] : files) {
        if (!path.starts_with(setFolder) || !path.ends_with(setEnd)) {
            continue;
        }
        std::pair<std::string, std::string> when{file.changed, path.substr(setFolder.size())};
        if (when > latest) {
            latest = std::move(when);
            newest = {.name = latest.second};
        }
    }
    return newest;
}

void CloudSaves::take(const std::stop_token& stop, const SavePlace& place, const std::string& name,
                      const Progress& progress) const {
    const std::map<std::string, File> cloud = files(stop, place.app);
    const auto set = cloud.find(std::string{setFolder} + name);
    if (set == cloud.end()) {
        throw std::runtime_error{"Epic's cloud no longer has these saves."};
    }
    const Manifest manifest = readManifest(fetch(stop, set->second));
    std::uint64_t size = 0;
    for (const content::File& file : manifest.build.files) {
        size += file.size();
    }
    if (size > largestSaves) {
        throw std::runtime_error{"The saves in Epic's cloud are too large."};
    }
    std::vector<std::string> chunks;
    chunks.reserve(manifest.chunks.size());
    for (std::size_t index = 0; index < manifest.chunks.size(); ++index) {
        progress(index, manifest.chunks.size());
        const Manifest::Chunk& chunk = manifest.chunks[index];
        const auto stored = cloud.find(chunk.path);
        std::optional<std::string> bytes =
            stored == cloud.end()
                ? std::nullopt
                : unpackChunk(fetch(stop, stored->second), manifest.build.pieces[index].size);
        if (!bytes || (!chunk.sha1.empty() && sha1(*bytes) != chunk.sha1)) {
            throw std::runtime_error{"The saves in Epic's cloud are damaged."};
        }
        chunks.push_back(*std::move(bytes));
    }
    std::map<std::string, std::string> saves;
    for (const content::File& file : manifest.build.files) {
        std::string bytes;
        for (const content::Part& part : file.parts) {
            const std::string& chunk = chunks[part.piece];
            if (part.from > chunk.size() || part.size > chunk.size() - part.from) {
                throw std::runtime_error{"The saves in Epic's cloud are damaged."};
            }
            bytes.append(chunk, part.from, part.size);
        }
        if (hexOf(sha1(bytes)) != file.sum) {
            throw std::runtime_error{"The saves in Epic's cloud are damaged."};
        }
        saves.emplace(file.path, std::move(bytes));
    }

    const auto made = clock::fileTimeOf(
        std::chrono::system_clock::time_point{std::chrono::seconds{madeAt(name)}});
    std::vector<fs::path> written;
    for (const auto& [path, bytes] : saves) {
        const fs::path file = fileio::underIgnoringCase(place.folder, path);
        std::string error;
        if (!fileio::writeWhole(file, bytes, error)) {
            throw std::runtime_error{"A save cannot be written: " + error};
        }
        std::error_code ec;
        fs::last_write_time(file, made, ec);
        written.push_back(file);
    }
    for (const auto& [path, file] : savesIn(place)) {
        if (std::ranges::find(written, file) == written.end()) {
            std::error_code ec;
            fs::remove(file, ec);
            if (ec) {
                throw std::runtime_error{"An old save cannot be deleted: " + ec.message()};
            }
        }
    }
}

CloudSaves::Set CloudSaves::give(const std::stop_token& stop, const SavePlace& place,
                                 const std::string& seen, const Progress& progress) const {
    std::vector<std::pair<std::string, std::string>> saves;
    std::chrono::sys_seconds made{};
    std::size_t size = 0;
    for (const auto& [path, file] : savesIn(place)) {
        std::string error;
        std::optional<std::string> bytes = fileio::readWhole(file, error);
        size += bytes ? bytes->size() : 0;
        if (!bytes || size > largestSaves) {
            throw std::runtime_error{"The saves cannot be read: " +
                                     (bytes ? std::string{"they are too large"} : error)};
        }
        made = std::max(made,
                        std::chrono::sys_seconds{std::chrono::duration_cast<std::chrono::seconds>(
                            clock::sinceEpoch(fs::last_write_time(file)))});
        saves.emplace_back(path, *std::move(bytes));
    }
    if (saves.empty()) {
        throw std::runtime_error{"There are no saves here to give."};
    }
    const std::map<std::string, File> cloud = files(stop, place.app);
    if (newestOf(cloud).name != seen) {
        throw std::runtime_error{"Other saves reached Epic's cloud meanwhile."};
    }
    const auto pathOf = [](std::chrono::sys_seconds at) {
        return std::string{setFolder}.append(nameOf(at)).append(setEnd);
    };
    while (cloud.contains(pathOf(made))) {
        // Another device's, or changed within the second: a set that is there is never written
        // over.
        made += std::chrono::seconds{1};
    }
    const SaveBuild build =
        packSaves(saves, place.app + session_.player().id, nameOf(made), place.rules.folder);
    std::vector<std::string> wanted;
    wanted.reserve(build.chunks.size() + 1);
    for (const auto& [path, bytes] : build.chunks) {
        wanted.push_back(path);
    }
    wanted.push_back(pathOf(made));
    const std::map<std::string, File> links = files(stop, place.app, wanted);
    const auto put = [&](const std::string& path, const std::string& bytes) {
        const auto link = links.find(path);
        if (link == links.end() || link->second.write.empty()) {
            throw std::runtime_error{"Epic's cloud takes no saves of this game."};
        }
        // The link is signed for a body of no type.
        const net::Result<net::WebClient::Answer> answer =
            web_.request(stop, link->second.write, {std::string{userAgent}, "Content-Type:"},
                         {.maxBody = largestAnswer},
                         {.method = "PUT", .body = bytes, .user = {}, .password = {}});
        if (answer.stopped()) {
            throw Stopped{};
        }
        if (!answer || answer->status < 200 || answer->status > 299) {
            throw std::runtime_error{
                "Epic's cloud did not take the saves (" +
                (answer ? "HTTP " + std::to_string(answer->status) : answer.error()) + ")."};
        }
    };
    std::size_t done = 0;
    for (const auto& [path, bytes] : build.chunks) {
        progress(done++, wanted.size());
        put(path, bytes);
    }
    // Last, so that a set in the cloud always has its chunks.
    put(pathOf(made), build.manifest);
    return {.name = nameOf(made).append(setEnd)};
}

} // namespace opensu::epic
