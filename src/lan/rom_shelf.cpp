#include "rom_shelf.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <system_error>
#include <utility>

#include "clock/file_time.hpp"
#include "fileio/relative_path.hpp"
#include "library/game_folder.hpp"
#include "lucent/log.h"
#include "secrets/crypto.hpp"
#include "secrets/secret.hpp"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

/// How much of a file is read at once while it is hashed.
constexpr std::size_t hashPiece = std::size_t{1} << 20;
/// Files up to this size are hashed when asked about, so a copy never waits on the hasher.
constexpr std::uint64_t hashedAtOnce = std::uint64_t{16} << 20;

/// The SHA-256 of `file` read whole at `bytes`; nothing when it cannot be, or `stop` asks.
std::optional<std::string> hashOf(const fs::path& file, std::uint64_t bytes,
                                  const std::stop_token& stop) {
    std::ifstream in{file, std::ios::binary};
    std::vector<char> piece(hashPiece);
    secrets::crypto::Sha256 hash;
    std::uint64_t read = 0;
    while (in && !stop.stop_requested()) {
        in.read(piece.data(), static_cast<std::streamsize>(piece.size()));
        const auto got = static_cast<std::size_t>(in.gcount());
        hash.add(std::string_view{piece.data(), got});
        read += got;
    }
    if (read != bytes || !in.eof()) {
        return std::nullopt;
    }
    return secrets::hexText(hash.finish());
}

/// Whether openSU here can hand a copy of `game`'s install folder to another openSU to
/// adopt.
bool copyable(const library::Game& game) {
    using library::Source;
    return game.installed && !game.installFolder.empty() &&
           (game.source == Source::Steam || game.source == Source::Gog ||
            game.source == Source::Epic || game.source == Source::Own);
}

/// What `game`'s files were built for.
std::string platformOf(const library::Game& game) {
    if (game.windowsInstall) {
        return "windows";
    }
    switch (library::folder::thisHost()) {
    case library::folder::Host::Windows:
        return "windows";
    case library::folder::Host::Linux:
        return "linux";
    case library::folder::Host::Mac:
        return "mac";
    }
    return "linux";
}

/// Whether `file` may be run by its owner.
bool executableFile(const fs::path& file) {
    std::error_code ec;
    const fs::perms perms = fs::status(file, ec).permissions();
    return !ec && (perms & fs::perms::owner_exec) != fs::perms::none;
}

std::string keyOf(wire::RomKind kind, std::uint32_t root, std::string_view path) {
    return std::string{kind == wire::RomKind::Bios ? "bios " : "rom "} + std::to_string(root) +
           " " + std::string{path};
}

/// `file`'s size and write time; nothing when it is not a regular file.
std::optional<std::pair<std::uint64_t, std::int64_t>> stampOf(const fs::path& file) {
    std::error_code ec;
    if (!fs::is_regular_file(file, ec)) {
        return std::nullopt;
    }
    const std::uintmax_t size = fs::file_size(file, ec);
    const fs::file_time_type written = fs::last_write_time(file, ec);
    if (ec) {
        return std::nullopt;
    }
    return std::pair{static_cast<std::uint64_t>(size), clock::sinceEpoch(written).count()};
}

/// The files of the game at `entry` (a file, or every file under a folder) as paths inside
/// `root`, sorted; nothing when one could not be named across the LAN.
std::optional<std::vector<wire::RomFile>> filesOf(const fs::path& root, const fs::path& entry) {
    std::vector<wire::RomFile> files;
    std::error_code ec;
    const auto add = [&](const fs::path& file) {
        const std::string path = file.lexically_relative(root).generic_string();
        const std::uintmax_t size = fs::file_size(file, ec);
        if (ec || path.empty() || !fileio::staysInside(path)) {
            return false;
        }
        const fs::file_time_type written = fs::last_write_time(file, ec);
        const std::int64_t modified =
            ec ? 0 : std::chrono::floor<std::chrono::seconds>(clock::sinceEpoch(written)).count();
        files.push_back(wire::RomFile{path, static_cast<std::uint64_t>(size), executableFile(file),
                                      std::max<std::int64_t>(modified, 0)});
        return true;
    };
    if (fs::is_regular_file(entry, ec)) {
        if (!add(entry)) {
            return std::nullopt;
        }
        return files;
    }
    for (fs::recursive_directory_iterator walk{entry, ec}, end; !ec && walk != end;
         walk.increment(ec)) {
        if (walk->is_regular_file(ec) && !add(walk->path())) {
            return std::nullopt;
        }
    }
    if (ec || files.empty()) {
        return std::nullopt;
    }
    std::ranges::sort(files, {}, &wire::RomFile::path);
    return files;
}

} // namespace

RomShelf::RomShelf()
    : hasher_{[this](const std::stop_token& stop) {
          hashAll(stop);
      }} {
}

RomShelf::~RomShelf() {
    hasher_.request_stop();
    wake_.notify_all();
}

void RomShelf::share(Contents contents) {
    std::vector<Install> installs;
    for (const library::Game& game : contents.games) {
        if (copyable(game)) {
            installs.push_back(
                {wire::InstallCopy{game.id, game.title, library::key(game.source), game.sourceId,
                                   platformOf(game), game.installFolder.filename().string()},
                 game.installFolder});
        }
    }
    {
        const std::lock_guard lock{installsMutex_};
        installs_ = std::move(installs);
    }
    const std::lock_guard lock{mutex_};
    contents_ = std::move(contents);
    built_ = false;
}

void RomShelf::build() {
    if (built_) {
        return;
    }
    built_ = true;
    consoles_.clear();
    files_.clear();
    std::map<std::pair<std::string, std::string>, wire::RomConsole> grouped;
    for (const library::Game& game : contents_.games) {
        if (game.source != library::Source::Rom || !game.installed || game.file.empty()) {
            continue;
        }
        for (std::size_t root = 0; root < contents_.roots.size(); ++root) {
            const fs::path relative = game.file.lexically_relative(contents_.roots[root]);
            auto step = relative.begin();
            if (relative.empty() || step == relative.end() || *step == "..") {
                continue;
            }
            const fs::path folder = *step;
            if (++step == relative.end()) {
                break;
            }
            const fs::path entry = folder / *step;
            std::optional<std::vector<wire::RomFile>> files =
                filesOf(contents_.roots[root], contents_.roots[root] / entry);
            if (!files) {
                lucent::info("lan", "not offering {}: a file of it cannot be named over the LAN",
                             game.title);
                break;
            }
            const auto index = static_cast<std::uint32_t>(root);
            for (const wire::RomFile& file : *files) {
                files_.emplace(keyOf(wire::RomKind::Rom, index, file.path),
                               Listed{contents_.roots[root] / file.path, file.bytes});
            }
            wire::RomConsole& console = grouped[{game.sourceId, folder.generic_string()}];
            console.system = game.sourceId;
            console.folder = folder.generic_string();
            console.games.push_back(wire::RomGame{game.title, index, entry.generic_string(),
                                                  std::move(*files), game.id});
            break;
        }
    }
    for (auto& [key, console] : grouped) {
        std::ranges::sort(console.games, {}, &wire::RomGame::title);
        const auto bios = contents_.bios.find(console.system);
        for (const auto& [path, file] : bios != contents_.bios.end()
                                            ? bios->second
                                            : std::vector<library::roms::SharedBios>{}) {
            const std::optional<std::pair<std::uint64_t, std::int64_t>> stamp = stampOf(file);
            if (!stamp || !fileio::staysInside(path) || path.empty()) {
                continue;
            }
            console.bios.push_back(wire::RomFile{path, stamp->first});
            files_.emplace(keyOf(wire::RomKind::Bios, 0, path), Listed{file, stamp->first});
        }
        consoles_.push_back(std::move(console));
    }
    lucent::info("lan", "offering {} ROM files of {} consoles to import", files_.size(),
                 consoles_.size());
}

wire::Shelf RomShelf::listing() {
    std::vector<wire::InstallCopy> offered = installs();
    const std::lock_guard lock{mutex_};
    build();
    return wire::Shelf{consoles_, std::move(offered)};
}

std::vector<wire::InstallCopy> RomShelf::installs() {
    const std::lock_guard lock{installsMutex_};
    std::vector<wire::InstallCopy> offered;
    offered.reserve(installs_.size());
    for (const Install& install : installs_) {
        offered.push_back(install.copy);
    }
    return offered;
}

std::optional<fs::path> RomShelf::installFolderOf(std::string_view id) {
    const std::lock_guard lock{installsMutex_};
    const auto found = std::ranges::find_if(installs_, [id](const Install& install) {
        return install.copy.id == id;
    });
    return found == installs_.end() ? std::nullopt : std::optional{found->folder};
}

std::optional<std::vector<wire::RomFile>> RomShelf::installFiles(std::string_view id) {
    const std::optional<fs::path> folder = installFolderOf(id);
    if (!folder) {
        return std::nullopt;
    }
    std::optional<std::vector<wire::RomFile>> files = filesOf(*folder, *folder);
    if (files) {
        // A link out of the folder is not the game's; `find` refuses it too.
        std::error_code ec;
        const fs::path inside = fs::canonical(*folder, ec);
        std::erase_if(*files, [&](const wire::RomFile& file) {
            std::error_code fileError;
            const fs::path real = fs::canonical(*folder / file.path, fileError);
            return ec || fileError ||
                   !fileio::staysInside(real.lexically_relative(inside).generic_string());
        });
    }
    return files;
}

std::optional<RomShelf::Listed> RomShelf::find(const wire::RomAsk& ask) {
    if (ask.kind == wire::RomKind::Install) {
        const std::size_t slash = ask.path.find('/');
        const std::optional<fs::path> folder =
            slash == std::string::npos
                ? std::nullopt
                : installFolderOf(std::string_view{ask.path}.substr(0, slash));
        if (!folder) {
            return std::nullopt;
        }
        // Only a file inside the install as it is now, a link out of it refused.
        std::error_code ec;
        const fs::path inside = fs::canonical(*folder, ec);
        const fs::path file = fs::canonical(*folder / ask.path.substr(slash + 1), ec);
        const std::optional<std::pair<std::uint64_t, std::int64_t>> stamp =
            ec ? std::nullopt : stampOf(file);
        if (!stamp || !fileio::staysInside(file.lexically_relative(inside).generic_string())) {
            return std::nullopt;
        }
        return Listed{file, stamp->first};
    }
    const std::lock_guard lock{mutex_};
    build();
    const auto found =
        files_.find(keyOf(ask.kind, ask.kind == wire::RomKind::Bios ? 0 : ask.root, ask.path));
    if (found == files_.end()) {
        return std::nullopt;
    }
    return found->second;
}

std::optional<wire::RomFacts> RomShelf::factsOf(const wire::RomAsk& ask) {
    const std::optional<Listed> listed = find(ask);
    if (!listed) {
        return std::nullopt;
    }
    const std::optional<std::pair<std::uint64_t, std::int64_t>> stamp = stampOf(listed->file);
    if (!stamp) {
        return std::nullopt;
    }
    wire::RomFacts facts{stamp->first, {}};
    {
        const std::lock_guard lock{mutex_};
        const auto hashed = hashes_.find(listed->file);
        if (hashed != hashes_.end() && hashed->second.bytes == stamp->first &&
            hashed->second.written == stamp->second) {
            facts.sha256 = hashed->second.sha256;
            return facts;
        }
    }
    if (stamp->first <= hashedAtOnce) {
        std::optional<std::string> sha256 = hashOf(listed->file, stamp->first, {});
        if (!sha256) {
            lucent::warn("lan", "{} cannot be hashed to send", listed->file.string());
            return facts;
        }
        const std::lock_guard lock{mutex_};
        hashes_[listed->file] = Hashed{stamp->first, stamp->second, *sha256};
        facts.sha256 = std::move(*sha256);
        return facts;
    }
    {
        const std::lock_guard lock{mutex_};
        if (std::ranges::find(toHash_, listed->file) == toHash_.end()) {
            toHash_.push_back(listed->file);
        }
    }
    wake_.notify_all();
    return facts;
}

std::optional<std::string> RomShelf::chunkOf(const wire::RomAsk& ask, std::string& error) {
    const std::optional<Listed> listed = find(ask);
    if (!listed) {
        error = "no ROM folder here lists that file";
        return std::nullopt;
    }
    const std::optional<std::pair<std::uint64_t, std::int64_t>> stamp = stampOf(listed->file);
    if (!stamp || ask.offset > stamp->first) {
        error = stamp ? "that is past the file's end" : "the file is gone";
        return std::nullopt;
    }
    const std::uint64_t wanted = ask.length == 0 ? wire::romChunkBytes : ask.length;
    const std::uint64_t length = std::min({wanted, wire::romChunkBytes, stamp->first - ask.offset});
    std::ifstream in{listed->file, std::ios::binary};
    std::string bytes(static_cast<std::size_t>(length), '\0');
    in.seekg(static_cast<std::streamoff>(ask.offset));
    in.read(bytes.data(), static_cast<std::streamsize>(length));
    if (!in || static_cast<std::uint64_t>(in.gcount()) != length) {
        error = "the file cannot be read";
        return std::nullopt;
    }
    return bytes;
}

void RomShelf::hashAll(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        fs::path file;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !toHash_.empty();
                })) {
                return;
            }
            file = toHash_.front();
        }
        const std::optional<std::pair<std::uint64_t, std::int64_t>> stamp = stampOf(file);
        std::optional<std::string> sha256 = stamp ? hashOf(file, stamp->first, stop) : std::nullopt;
        const std::lock_guard lock{mutex_};
        std::erase(toHash_, file);
        if (sha256) {
            hashes_[file] = Hashed{stamp->first, stamp->second, std::move(*sha256)};
        } else {
            lucent::warn("lan", "{} cannot be hashed to send", file.string());
        }
    }
}

} // namespace opensu::lan
