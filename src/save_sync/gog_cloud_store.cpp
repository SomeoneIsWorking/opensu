#include "gog_cloud_store.hpp"

#include <algorithm>
#include <chrono>
#include <map>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include "clock/file_time.hpp"
#include "fileio/atomic_write.hpp"
#include "fileio/ignoring_case.hpp"
#include "fileio/read_whole.hpp"
#include "fileio/relative_path.hpp"
#include "library/gog_cloud.hpp"
#include "library/gog_token.hpp"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::save_sync {
namespace {

namespace fs = std::filesystem;
namespace gog = library::gog;

/// Those of `files` in one of `folders`, each with that folder; a file of a folder openSU does not
/// know is left alone. Throws for a name that leads out of its folder.
std::vector<std::pair<gog::CloudFile, const SaveFolder*>>
inFolders(const std::vector<gog::CloudFile>& files, const std::vector<SaveFolder>& folders) {
    std::vector<std::pair<gog::CloudFile, const SaveFolder*>> held;
    for (const gog::CloudFile& file : files) {
        const auto folder = std::ranges::find_if(folders, [&file](const SaveFolder& each) {
            return file.name.starts_with(each.name + "/");
        });
        if (folder == folders.end()) {
            continue;
        }
        if (!fileio::staysInside(std::string_view{file.name}.substr(folder->name.size() + 1))) {
            throw std::runtime_error{"GOG's cloud holds a save outside its folder"};
        }
        held.emplace_back(file, &*folder);
    }
    return held;
}

CloudSaveSet setOf(const std::vector<gog::CloudFile>& files,
                   const std::vector<SaveFolder>& folders) {
    CloudSaveSet set;
    std::vector<std::string> lines;
    for (const auto& [file, folder] : inFolders(files, folders)) {
        lines.push_back(file.name + "\n" + file.md5 + "\n");
        set.bytes += file.bytes;
        set.modified = std::max(set.modified, file.modified);
    }
    if (lines.empty()) {
        return set;
    }
    std::ranges::sort(lines);
    std::string listing;
    for (const std::string& line : lines) {
        listing += line;
    }
    set.mark = secrets::hexText(secrets::crypto::sha256(listing));
    return set;
}

/// Every file under `folder`.
std::vector<fs::path> filesUnder(const fs::path& folder) {
    std::vector<fs::path> files;
    std::error_code missing;
    if (!fs::is_directory(folder, missing)) {
        return files;
    }
    for (const fs::directory_entry& entry : fs::recursive_directory_iterator{folder}) {
        if (entry.is_regular_file()) {
            files.push_back(entry.path());
        }
    }
    return files;
}

/// Writes `files` into `folders`, all of them read and checked before the first is written; where
/// each is now, or nothing, with `error`, when one cannot be written.
std::optional<std::vector<fs::path>> bring(const std::stop_token& stop,
                                           const gog::CloudSaves& cloud,
                                           const std::vector<gog::CloudFile>& files,
                                           const std::vector<SaveFolder>& folders,
                                           std::string& error) {
    struct Arrived {
        fs::path place;
        std::string bytes;
        std::int64_t modified{0};
    };
    std::vector<Arrived> arrived;
    for (const auto& [file, folder] : inFolders(files, folders)) {
        arrived.push_back(
            {.place = fileio::underIgnoringCase(
                 folder->folder, std::string_view{file.name}.substr(folder->name.size() + 1)),
             .bytes = cloud.read(stop, file),
             .modified = file.modified});
    }
    std::vector<fs::path> places;
    for (const Arrived& each : arrived) {
        if (!fileio::writeWhole(each.place, each.bytes, error)) {
            return std::nullopt;
        }
        std::error_code untimed;
        fs::last_write_time(each.place,
                            clock::fileTimeOf(std::chrono::system_clock::time_point{
                                std::chrono::seconds{each.modified}}),
                            untimed);
        places.push_back(each.place);
    }
    return places;
}

/// The cloud's files, which have to be those `seen`.
std::vector<gog::CloudFile> stillThere(const std::stop_token& stop, const gog::CloudSaves& cloud,
                                       const CloudLook& seen) {
    std::vector<gog::CloudFile> files = cloud.list(stop);
    if (setOf(files, seen.folders).mark != seen.cloud.mark) {
        throw std::runtime_error{"other saves reached GOG's cloud meanwhile"};
    }
    return files;
}

/// `work`'s result; nothing, with `error`, when it throws.
template <typename Work> auto orError(std::string& error, Work work) -> decltype(work()) {
    try {
        return work();
    } catch (const library::RequestStopped&) {
        error = "stopped";
    } catch (const std::runtime_error& failure) {
        error = failure.what();
    }
    return std::nullopt;
}

} // namespace

GogCloudStore::GogCloudStore(const fs::path& dataDir, gog::Endpoints endpoints)
    : auth_{gog::TokenStore::under(dataDir), std::move(endpoints), web_} {
}

bool GogCloudStore::serves(const library::Game& game) const {
    return game.source == library::Source::Gog && game.installed && game.windowsInstall &&
           game.cloudSaves && !game.sourceId.empty();
}

std::optional<CloudLook> GogCloudStore::look(const std::stop_token& stop, const library::Game& game,
                                             std::string& error) {
    return orError(error, [&]() -> std::optional<CloudLook> {
        const fs::path user = gog::windowsUserFolder(game.winePrefix);
        if (user.empty()) {
            error = "its Wine prefix is made when it first starts";
            return std::nullopt;
        }
        CloudLook seen;
        for (const gog::CloudLocation& location :
             gog::askCloudLocations(stop, web_, auth_.endpoints(),
                                    gog::installedClientId(game.installFolder, game.sourceId))) {
            fs::path folder = gog::folderOf(location.place, game.installFolder, user);
            if (folder.empty()) {
                error = "it keeps saves where openSU cannot look (" + location.place + ")";
                return std::nullopt;
            }
            seen.folders.push_back(SaveFolder{.name = location.name, .folder = std::move(folder)});
        }
        const gog::CloudSaves cloud{stop, web_, auth_, game.sourceId};
        seen.cloud = setOf(cloud.list(stop), seen.folders);
        return seen;
    });
}

std::optional<CloudSaveSet> GogCloudStore::take(const std::stop_token& stop,
                                                const library::Game& game, const CloudLook& seen,
                                                std::string& error) {
    return orError(error, [&]() -> std::optional<CloudSaveSet> {
        const gog::CloudSaves cloud{stop, web_, auth_, game.sourceId};
        const std::vector<gog::CloudFile> files = cloud.list(stop);
        const std::optional<std::vector<fs::path>> arrived =
            bring(stop, cloud, files, seen.folders, error);
        if (!arrived) {
            return std::nullopt;
        }
        for (const SaveFolder& folder : seen.folders) {
            for (const fs::path& file : filesUnder(folder.folder)) {
                if (std::ranges::find(*arrived, file) == arrived->end()) {
                    fs::remove(file);
                }
            }
        }
        return setOf(files, seen.folders);
    });
}

bool GogCloudStore::copy(const std::stop_token& stop, const library::Game& game,
                         const CloudLook& seen, const fs::path& into, std::string& error) {
    std::vector<SaveFolder> folders;
    folders.reserve(seen.folders.size());
    for (const SaveFolder& each : seen.folders) {
        if (!fileio::staysInside(each.name)) {
            error = "GOG names a save folder that leads elsewhere";
            return false;
        }
        folders.push_back({.name = each.name, .folder = into / each.name});
    }
    const auto copied = orError(error, [&] {
        const gog::CloudSaves cloud{stop, web_, auth_, game.sourceId};
        return bring(stop, cloud, stillThere(stop, cloud, seen), folders, error);
    });
    return copied.has_value();
}

std::optional<CloudSaveSet> GogCloudStore::give(const std::stop_token& stop,
                                                const library::Game& game, const CloudLook& seen,
                                                std::string& error) {
    return orError(error, [&]() -> std::optional<CloudSaveSet> {
        const gog::CloudSaves cloud{stop, web_, auth_, game.sourceId};
        const std::vector<gog::CloudFile> held = stillThere(stop, cloud, seen);
        std::map<std::string, std::string> there;
        for (const auto& [file, folder] : inFolders(held, seen.folders)) {
            there.emplace(file.name, file.md5);
        }
        for (const SaveFolder& folder : seen.folders) {
            for (const fs::path& file : filesUnder(folder.folder)) {
                const std::string name =
                    folder.name + "/" + file.lexically_relative(folder.folder).generic_string();
                const std::optional<std::string> bytes = fileio::readWhole(file, error);
                if (!bytes) {
                    return std::nullopt;
                }
                const auto stored = there.find(name);
                if (stored == there.end() || stored->second != gog::CloudSaves::storedMd5(*bytes)) {
                    const auto written = std::chrono::floor<std::chrono::seconds>(
                        clock::sinceEpoch(fs::last_write_time(file)));
                    cloud.write(stop, name, *bytes, written.count());
                }
                if (stored != there.end()) {
                    there.erase(stored);
                }
            }
        }
        for (const auto& [name, md5] : there) {
            cloud.remove(stop, name);
        }
        return setOf(cloud.list(stop), seen.folders);
    });
}

} // namespace opensu::save_sync
