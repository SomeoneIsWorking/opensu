#include "install_drive.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <fstream>
#include <sys/stat.h>
#include <thread>
#include <unistd.h>
#include <utility>

#include <nlohmann/json.hpp>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;
using nlohmann::json;

constexpr std::uint64_t blockBytes = std::uint64_t{256} * 1024;
constexpr std::uint64_t blocksPerAsk = wire::romChunkBytes / blockBytes;
constexpr std::chrono::seconds betweenTries{1};

std::errc lastError() {
    return static_cast<std::errc>(errno);
}

/// A file descriptor closed with its owner.
class File {
  public:
    File(const fs::path& path, int flags, mode_t mode = 0644)
        : fd_{::open(path.c_str(), flags, mode)} {
    }
    ~File() {
        if (fd_ >= 0) {
            ::close(fd_);
        }
    }
    File(const File&) = delete;
    File& operator=(const File&) = delete;
    File(File&&) = delete;
    File& operator=(File&&) = delete;

    explicit operator bool() const noexcept {
        return fd_ >= 0;
    }
    [[nodiscard]] int get() const noexcept {
        return fd_;
    }
    /// Bytes read at `offset`, less than asked only at the end; nothing on an error.
    [[nodiscard]] std::optional<std::size_t> readAt(std::uint64_t offset,
                                                    std::span<char> into) const {
        std::size_t done = 0;
        while (done < into.size()) {
            const ssize_t got = ::pread(fd_, into.data() + done, into.size() - done,
                                        static_cast<off_t>(offset + done));
            if (got < 0 && errno == EINTR) {
                continue;
            }
            if (got < 0) {
                return std::nullopt;
            }
            if (got == 0) {
                break;
            }
            done += static_cast<std::size_t>(got);
        }
        return done;
    }
    [[nodiscard]] bool writeAt(std::uint64_t offset, std::span<const char> from) const {
        std::size_t done = 0;
        while (done < from.size()) {
            const ssize_t put = ::pwrite(fd_, from.data() + done, from.size() - done,
                                         static_cast<off_t>(offset + done));
            if (put < 0 && errno == EINTR) {
                continue;
            }
            if (put <= 0) {
                return false;
            }
            done += static_cast<std::size_t>(put);
        }
        return true;
    }

  private:
    int fd_;
};

std::string parentOf(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string::npos ? std::string{} : path.substr(0, slash);
}

std::string nameOf(const std::string& path) {
    const std::size_t slash = path.rfind('/');
    return slash == std::string::npos ? path : path.substr(slash + 1);
}

} // namespace

/// A host file's blocks kept on disk: the file, holes where nothing was read, and beside it the
/// size and time it had on the host and a byte for each block, 1 once it is here.
class InstallDrive::Blocks {
  public:
    Blocks(const fs::path& cache, const std::string& path, const HostFile& file)
        : count_{(file.bytes + blockBytes - 1) / blockBytes} {
        std::error_code ec;
        const fs::path data = cache / "data" / path;
        const fs::path marks = cache / "blocks" / path;
        fs::create_directories(data.parent_path(), ec);
        fs::create_directories(marks.parent_path(), ec);
        data_ = std::make_unique<File>(data, O_RDWR | O_CREAT | O_CLOEXEC);
        marks_ = std::make_unique<File>(marks, O_RDWR | O_CREAT | O_CLOEXEC);
        have_.assign(static_cast<std::size_t>(count_), 0);
        asked_.assign(static_cast<std::size_t>(count_), false);
        Head head{};
        const Head now{file.bytes, file.modified};
        const std::optional<std::size_t> got = marks_->readAt(0, bytesOf(head));
        if (got == sizeof(Head) && head == now) {
            (void)marks_->readAt(sizeof(Head), have_);
            return;
        }
        // Another version of the file, or none.
        usable_ = *data_ && *marks_ && ::ftruncate(marks_->get(), 0) == 0 &&
                  ::ftruncate(data_->get(), 0) == 0 &&
                  marks_->writeAt(0, std::span{reinterpret_cast<const char*>(&now), sizeof(now)});
    }

    [[nodiscard]] bool usable() const noexcept {
        return usable_;
    }
    [[nodiscard]] std::uint64_t count() const noexcept {
        return count_;
    }
    [[nodiscard]] const File& data() const noexcept {
        return *data_;
    }

    // Under the drive's `mutex_`.
    [[nodiscard]] bool has(std::uint64_t block) const {
        return have_[static_cast<std::size_t>(block)] != 0;
    }
    [[nodiscard]] bool asked(std::uint64_t block) const {
        return asked_[static_cast<std::size_t>(block)];
    }
    void setAsked(std::uint64_t first, std::uint64_t count, bool asked) {
        std::fill_n(asked_.begin() + static_cast<std::ptrdiff_t>(first), count, asked);
    }
    void arrived(std::uint64_t first, std::uint64_t count) {
        std::fill_n(have_.begin() + static_cast<std::ptrdiff_t>(first), count, char{1});
        (void)marks_->writeAt(sizeof(Head) + first,
                              std::span{have_}.subspan(static_cast<std::size_t>(first),
                                                       static_cast<std::size_t>(count)));
    }
    /// How many blocks to read from `block` on: as many as one ask takes when the file is being
    /// read in order, one after a jump.
    [[nodiscard]] std::uint64_t ahead(std::uint64_t block) {
        const bool inOrder = block == 0 || block == next_ || has(block - 1);
        return inOrder ? blocksPerAsk : 1;
    }
    void read(std::uint64_t last) {
        next_ = last + 1;
    }

  private:
    struct Head {
        std::uint64_t bytes{0};
        std::int64_t modified{0};
        bool operator==(const Head&) const = default;
    };
    static std::span<char> bytesOf(Head& head) {
        return {reinterpret_cast<char*>(&head), sizeof(head)};
    }

    std::uint64_t count_;
    std::unique_ptr<File> data_;
    std::unique_ptr<File> marks_;
    std::vector<char> have_;
    std::vector<bool> asked_;
    std::uint64_t next_{0};
    bool usable_{true};
};

InstallDrive::InstallDrive(const std::vector<wire::RomFile>& files, Setup setup)
    : setup_{std::move(setup)} {
    folders_[""];
    for (const wire::RomFile& file : files) {
        files_[file.path] = HostFile{file.bytes, file.modified, file.executable};
        std::string path = file.path;
        while (!path.empty()) {
            const std::string parent = parentOf(path);
            const bool known = folders_.contains(parent);
            folders_[parent].insert(nameOf(path));
            if (known) {
                break;
            }
            path = parent;
        }
    }
    std::ifstream kept{setup_.places.layer / "removed.json"};
    const json removed = json::parse(kept, nullptr, false);
    if (removed.is_array()) {
        for (const json& path : removed) {
            if (path.is_string()) {
                removed_.insert(path.get<std::string>());
            }
        }
    }
}

InstallDrive::~InstallDrive() = default;

fs::path InstallDrive::layered(const std::string& path) const {
    const fs::path files = setup_.places.layer / "files";
    return path.empty() ? files : files / path;
}

bool InstallDrive::hostHas(const std::string& path) const {
    return !removed_.contains(path) && (files_.contains(path) || folders_.contains(path));
}

std::optional<InstallDrive::Entry> InstallDrive::look(const std::string& path) const {
    struct stat found{};
    if (!path.empty() && ::lstat(layered(path).c_str(), &found) == 0) {
        return Entry{.folder = S_ISDIR(found.st_mode),
                     .executable = (found.st_mode & S_IXUSR) != 0,
                     .bytes = static_cast<std::uint64_t>(found.st_size),
                     .modified = found.st_mtime};
    }
    if (!hostHas(path)) {
        return std::nullopt;
    }
    if (const auto file = files_.find(path); file != files_.end()) {
        return Entry{.folder = false,
                     .executable = file->second.executable,
                     .bytes = file->second.bytes,
                     .modified = file->second.modified};
    }
    return Entry{.folder = true, .executable = true, .bytes = 0, .modified = 0};
}

std::optional<InstallDrive::Entry> InstallDrive::find(const std::string& path) const {
    const std::lock_guard lock{mutex_};
    return look(path);
}

std::vector<std::string> InstallDrive::list(const std::string& path) const {
    const std::lock_guard lock{mutex_};
    std::set<std::string> names;
    const std::string before = path.empty() ? path : path + "/";
    if (const auto folder = folders_.find(path); folder != folders_.end() && hostHas(path)) {
        for (const std::string& name : folder->second) {
            if (hostHas(before + name)) {
                names.insert(name);
            }
        }
    }
    std::error_code ec;
    for (fs::directory_iterator walk{layered(path), ec}, end; !ec && walk != end;
         walk.increment(ec)) {
        names.insert(walk->path().filename().string());
    }
    return {names.begin(), names.end()};
}

std::shared_ptr<InstallDrive::Blocks> InstallDrive::blocksOf(const std::string& path,
                                                             const HostFile& file) {
    std::shared_ptr<Blocks>& blocks = open_[path];
    if (!blocks) {
        blocks = std::make_shared<Blocks>(setup_.places.cache, path, file);
    }
    return blocks;
}

net::Result<std::string> InstallDrive::ask(const std::string& path, std::uint64_t offset,
                                           std::uint64_t length) {
    const auto until = std::chrono::steady_clock::now() + setup_.patience;
    while (true) {
        {
            const std::lock_guard lock{mutex_};
            if (lost_) {
                return net::Failure{"the host was lost"};
            }
        }
        net::Result<std::string> got = setup_.fetch(path, offset, length);
        if (got && (*got).size() == length) {
            return got;
        }
        const std::string why = got ? "it sent the wrong number of bytes" : got.error();
        if (got.stopped() || std::chrono::steady_clock::now() >= until) {
            bool first = false;
            {
                const std::lock_guard lock{mutex_};
                first = !std::exchange(lost_, true);
            }
            if (first && !got.stopped()) {
                lucent::warn("lan", "a game's files can't be read from their host any more: {}: {}",
                             path, why);
                setup_.lost(why);
            }
            return net::Failure{why};
        }
        std::this_thread::sleep_for(
            std::min<std::chrono::milliseconds>(betweenTries, setup_.patience));
    }
}

std::errc InstallDrive::ensure(const std::string& path, Blocks& blocks, std::uint64_t first,
                               std::uint64_t last) {
    std::unique_lock lock{mutex_};
    const std::uint64_t bytes = files_.at(path).bytes;
    for (std::uint64_t block = first; block <= last;) {
        if (blocks.has(block)) {
            ++block;
            continue;
        }
        if (blocks.asked(block)) {
            arrived_.wait(lock);
            continue;
        }
        const std::uint64_t most =
            std::max(std::min(last - block + 1, blocksPerAsk), blocks.ahead(block));
        std::uint64_t count = 1;
        while (count < most && block + count < blocks.count() && !blocks.has(block + count) &&
               !blocks.asked(block + count)) {
            ++count;
        }
        blocks.setAsked(block, count, true);
        lock.unlock();
        const std::uint64_t offset = block * blockBytes;
        const std::uint64_t length = std::min(count * blockBytes, bytes - offset);
        const net::Result<std::string> got = ask(path, offset, length);
        const bool stored = got && blocks.data().writeAt(offset, *got);
        const std::errc failure = got ? std::errc::no_space_on_device : std::errc::io_error;
        lock.lock();
        blocks.setAsked(block, count, false);
        if (stored) {
            blocks.arrived(block, count);
            tally_.fetched += length;
        }
        arrived_.notify_all();
        if (!stored) {
            return failure;
        }
    }
    blocks.read(last);
    return {};
}

std::errc InstallDrive::readHost(const std::string& path, const HostFile& file,
                                 std::uint64_t offset, std::span<char> into, std::size_t& got) {
    got = 0;
    if (offset >= file.bytes || into.empty()) {
        return {};
    }
    const std::uint64_t length = std::min<std::uint64_t>(into.size(), file.bytes - offset);
    std::shared_ptr<Blocks> blocks;
    std::uint64_t before = 0;
    {
        const std::lock_guard lock{mutex_};
        blocks = blocksOf(path, file);
        before = tally_.fetched;
    }
    if (!blocks->usable()) {
        return std::errc::io_error;
    }
    if (const std::errc failed =
            ensure(path, *blocks, offset / blockBytes, (offset + length - 1) / blockBytes);
        failed != std::errc{}) {
        return failed;
    }
    const std::optional<std::size_t> read =
        blocks->data().readAt(offset, into.first(static_cast<std::size_t>(length)));
    if (!read || *read != length) {
        return std::errc::io_error;
    }
    got = *read;
    const std::lock_guard lock{mutex_};
    if (tally_.fetched == before) {
        tally_.kept += length;
    }
    return {};
}

std::errc InstallDrive::read(const std::string& path, std::uint64_t offset, std::span<char> into,
                             std::size_t& got) {
    got = 0;
    if (const File layer{layered(path), O_RDONLY | O_CLOEXEC}; layer) {
        const std::optional<std::size_t> read = layer.readAt(offset, into);
        if (!read) {
            return lastError();
        }
        got = *read;
        return {};
    }
    HostFile file;
    {
        const std::lock_guard lock{mutex_};
        const auto found = files_.find(path);
        if (found == files_.end() || !hostHas(path)) {
            return std::errc::no_such_file_or_directory;
        }
        file = found->second;
    }
    return readHost(path, file, offset, into, got);
}

std::errc InstallDrive::makeParent(const std::string& path) const {
    std::error_code ec;
    fs::create_directories(layered(parentOf(path)), ec);
    return ec ? static_cast<std::errc>(ec.value()) : std::errc{};
}

std::errc InstallDrive::raise(const std::string& path) {
    const std::lock_guard raising{raising_};
    std::error_code ec;
    if (fs::exists(layered(path), ec)) {
        return {};
    }
    HostFile file;
    {
        const std::lock_guard lock{mutex_};
        const auto found = files_.find(path);
        if (found == files_.end() || !hostHas(path)) {
            return std::errc::no_such_file_or_directory;
        }
        file = found->second;
    }
    if (const std::errc failed = makeParent(path); failed != std::errc{}) {
        return failed;
    }
    const fs::path staged = setup_.places.layer / "raising";
    {
        const File out{staged, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
                       file.executable ? mode_t{0755} : mode_t{0644}};
        if (!out) {
            return lastError();
        }
        std::vector<char> some(static_cast<std::size_t>(wire::romChunkBytes));
        for (std::uint64_t at = 0; at < file.bytes;) {
            std::size_t got = 0;
            if (const std::errc failed = readHost(path, file, at, some, got);
                failed != std::errc{}) {
                return failed;
            }
            if (!out.writeAt(at, std::span{some}.first(got))) {
                return lastError();
            }
            at += got;
        }
    }
    fs::rename(staged, layered(path), ec);
    return ec ? static_cast<std::errc>(ec.value()) : std::errc{};
}

std::errc InstallDrive::write(const std::string& path, std::uint64_t offset,
                              std::span<const char> from) {
    if (const std::errc failed = raise(path); failed != std::errc{}) {
        return failed;
    }
    const File file{layered(path), O_WRONLY | O_CLOEXEC};
    return file && file.writeAt(offset, from) ? std::errc{} : lastError();
}

std::errc InstallDrive::resize(const std::string& path, std::uint64_t bytes) {
    if (const std::errc failed = raise(path); failed != std::errc{}) {
        return failed;
    }
    return ::truncate(layered(path).c_str(), static_cast<off_t>(bytes)) == 0 ? std::errc{}
                                                                             : lastError();
}

std::errc InstallDrive::create(const std::string& path, bool executable) {
    if (find(path)) {
        return std::errc::file_exists;
    }
    if (const std::errc failed = makeParent(path); failed != std::errc{}) {
        return failed;
    }
    const File file{layered(path), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC,
                    executable ? mode_t{0755} : mode_t{0644}};
    return file ? std::errc{} : lastError();
}

std::errc InstallDrive::makeFolder(const std::string& path) {
    if (find(path)) {
        return std::errc::file_exists;
    }
    if (const std::errc failed = makeParent(path); failed != std::errc{}) {
        return failed;
    }
    return ::mkdir(layered(path).c_str(), 0755) == 0 ? std::errc{} : lastError();
}

std::errc InstallDrive::remove(const std::string& path) {
    const std::optional<Entry> entry = find(path);
    if (!entry) {
        return std::errc::no_such_file_or_directory;
    }
    if (entry->folder && !list(path).empty()) {
        return std::errc::directory_not_empty;
    }
    std::error_code ec;
    fs::remove(layered(path), ec);
    if (ec) {
        return static_cast<std::errc>(ec.value());
    }
    markRemoved(path);
    return {};
}

std::errc InstallDrive::rename(const std::string& from, const std::string& to) {
    const std::optional<Entry> entry = find(from);
    if (!entry) {
        return std::errc::no_such_file_or_directory;
    }
    if (entry->folder) {
        const std::lock_guard lock{mutex_};
        if (folders_.contains(from) || folders_.contains(to)) {
            return std::errc::cross_device_link;
        }
    } else if (const std::errc failed = raise(from); failed != std::errc{}) {
        return failed;
    }
    if (const std::errc failed = makeParent(to); failed != std::errc{}) {
        return failed;
    }
    std::error_code ec;
    fs::rename(layered(from), layered(to), ec);
    if (ec) {
        return static_cast<std::errc>(ec.value());
    }
    markRemoved(from);
    return {};
}

void InstallDrive::markRemoved(const std::string& path) {
    const std::lock_guard lock{mutex_};
    if ((files_.contains(path) || folders_.contains(path)) && removed_.insert(path).second) {
        keepRemoved();
    }
}

void InstallDrive::keepRemoved() const {
    std::error_code ec;
    fs::create_directories(setup_.places.layer, ec);
    std::string error;
    if (!fileio::writeWhole(setup_.places.layer / "removed.json", json(removed_).dump(), error)) {
        lucent::warn("lan", "what a game removed from its host's files is not kept: {}", error);
    }
}

InstallDrive::Tally InstallDrive::tally() const {
    const std::lock_guard lock{mutex_};
    return tally_;
}

} // namespace opensu::lan
