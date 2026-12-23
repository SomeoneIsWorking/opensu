#include "drive_mount.hpp"

#define FUSE_USE_VERSION 312
#include <fuse.h>

#include <array>
#include <cerrno>
#include <chrono>
#include <fcntl.h>
#include <fstream>
#include <optional>
#include <span>
#include <string_view>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <sys/sysmacros.h>
#include <thread>
#include <unistd.h>
#include <utility>

#include "launch/command.hpp"
#include "lucent/log.h"

namespace opensu::lan {
namespace {

namespace fs = std::filesystem;

/// Nothing changes the files but the mount itself, so the kernel keeps what it was told.
constexpr double keptSeconds = 3600;
constexpr unsigned int threadsMost = 10;
constexpr std::chrono::seconds unmountWait{5};

int resultOf(std::errc error) {
    return -static_cast<int>(error);
}

/// What the callbacks of one mount work on.
struct Served {
    InstallDrive drive;
    fs::path layer;
};

Served& served() {
    return *static_cast<Served*>(fuse_get_context()->private_data);
}

/// FUSE's path, "/" for the folder itself, as `InstallDrive` takes it.
std::string inside(const char* path) {
    return std::string{std::string_view{path}.substr(1)};
}

struct stat statOf(const InstallDrive::Entry& entry) {
    struct stat out{};
    out.st_mode = entry.folder ? S_IFDIR | 0755U : S_IFREG | (entry.executable ? 0755U : 0644U);
    out.st_nlink = entry.folder ? 2 : 1;
    out.st_uid = ::getuid();
    out.st_gid = ::getgid();
    out.st_size = static_cast<off_t>(entry.bytes);
    out.st_blocks = static_cast<blkcnt_t>((entry.bytes + 511) / 512);
    out.st_mtim.tv_sec = entry.modified;
    out.st_ctim = out.st_mtim;
    out.st_atim = out.st_mtim;
    return out;
}

void* begin(fuse_conn_info* /*connection*/, fuse_config* config) {
    config->kernel_cache = 1;
    config->attr_timeout = keptSeconds;
    config->entry_timeout = keptSeconds;
    config->negative_timeout = keptSeconds;
    // A file removed while open is not kept under another name: the layer's own file stays open.
    config->hard_remove = 1;
    return fuse_get_context()->private_data;
}

int attributes(const char* path, struct stat* out, fuse_file_info* /*file*/) {
    const std::optional<InstallDrive::Entry> entry = served().drive.find(inside(path));
    if (!entry) {
        return -ENOENT;
    }
    *out = statOf(*entry);
    return 0;
}

int openFolder(const char* /*path*/, fuse_file_info* folder) {
    // Wine lists a folder for each name it looks up in another case.
    folder->cache_readdir = 1;
    folder->keep_cache = 1;
    return 0;
}

int listFolder(const char* path, void* into, fuse_fill_dir_t fill, off_t /*offset*/,
               fuse_file_info* /*folder*/, fuse_readdir_flags /*flags*/) {
    const std::string folder = inside(path);
    const std::string before = folder.empty() ? folder : folder + "/";
    const InstallDrive& drive = served().drive;
    fill(into, ".", nullptr, 0, fuse_fill_dir_flags{});
    fill(into, "..", nullptr, 0, fuse_fill_dir_flags{});
    for (const std::string& name : drive.list(folder)) {
        const std::optional<InstallDrive::Entry> entry = drive.find(before + name);
        if (entry) {
            const struct stat about = statOf(*entry);
            fill(into, name.c_str(), &about, 0, fuse_fill_dir_flags{});
        }
    }
    return 0;
}

int openFile(const char* path, fuse_file_info* file) {
    const std::string name = inside(path);
    InstallDrive& drive = served().drive;
    const std::optional<InstallDrive::Entry> entry = drive.find(name);
    if (!entry) {
        return -ENOENT;
    }
    if (entry->folder) {
        return -EISDIR;
    }
    return (static_cast<unsigned>(file->flags) & static_cast<unsigned>(O_TRUNC)) != 0
               ? resultOf(drive.resize(name, 0))
               : 0;
}

int readFile(const char* path, char* into, std::size_t bytes, off_t offset,
             fuse_file_info* /*file*/) {
    std::size_t got = 0;
    const std::errc failed = served().drive.read(inside(path), static_cast<std::uint64_t>(offset),
                                                 std::span{into, bytes}, got);
    return failed == std::errc{} ? static_cast<int>(got) : resultOf(failed);
}

int writeFile(const char* path, const char* from, std::size_t bytes, off_t offset,
              fuse_file_info* /*file*/) {
    const std::errc failed = served().drive.write(inside(path), static_cast<std::uint64_t>(offset),
                                                  std::span{from, bytes});
    return failed == std::errc{} ? static_cast<int>(bytes) : resultOf(failed);
}

int resizeFile(const char* path, off_t bytes, fuse_file_info* /*file*/) {
    return resultOf(served().drive.resize(inside(path), static_cast<std::uint64_t>(bytes)));
}

int createFile(const char* path, mode_t mode, fuse_file_info* /*file*/) {
    return resultOf(served().drive.create(inside(path), (mode & S_IXUSR) != 0));
}

int makeFolder(const char* path, mode_t /*mode*/) {
    return resultOf(served().drive.makeFolder(inside(path)));
}

int removeEntry(const char* path) {
    return resultOf(served().drive.remove(inside(path)));
}

int renameEntry(const char* from, const char* to, unsigned int flags) {
    InstallDrive& drive = served().drive;
    if (flags != 0) {
        return -EINVAL;
    }
    return resultOf(drive.rename(inside(from), inside(to)));
}

/// Modes, owners and times are the host's; a program that sets them goes on.
int keepMode(const char* /*path*/, mode_t /*mode*/, fuse_file_info* /*file*/) {
    return 0;
}
int keepOwner(const char* /*path*/, uid_t /*user*/, gid_t /*group*/, fuse_file_info* /*file*/) {
    return 0;
}
int keepTimes(const char* /*path*/, const timespec* /*times*/, fuse_file_info* /*file*/) {
    return 0;
}

/// The room of the disk the layer is on.
int room(const char* /*path*/, struct statvfs* out) {
    return ::statvfs(served().layer.c_str(), out) == 0 ? 0 : -errno;
}

fuse_operations operations() {
    fuse_operations calls{};
    calls.init = begin;
    calls.getattr = attributes;
    calls.opendir = openFolder;
    calls.readdir = listFolder;
    calls.open = openFile;
    calls.read = readFile;
    calls.write = writeFile;
    calls.truncate = resizeFile;
    calls.create = createFile;
    calls.mkdir = makeFolder;
    calls.unlink = removeEntry;
    calls.rmdir = removeEntry;
    calls.rename = renameEntry;
    calls.chmod = keepMode;
    calls.chown = keepOwner;
    calls.utimens = keepTimes;
    calls.statfs = room;
    return calls;
}

class FuseMount final : public DriveMount {
  public:
    FuseMount(const std::vector<wire::RomFile>& files, const InstallDrive::Setup& setup)
        : served_{.drive = InstallDrive{files, setup}, .layer = setup.places.layer} {
    }
    ~FuseMount() override {
        if (loop_.joinable()) {
            fuse_exit(fuse_);
            fuse_unmount(fuse_);
            endConnection();
            loop_.join();
        }
        if (fuse_ != nullptr) {
            fuse_destroy(fuse_);
        }
    }
    FuseMount(const FuseMount&) = delete;
    FuseMount& operator=(const FuseMount&) = delete;
    FuseMount(FuseMount&&) = delete;
    FuseMount& operator=(FuseMount&&) = delete;

    /// Mounts and serves it; empty, or why it cannot.
    [[nodiscard]] std::string begin(const fs::path& at) {
        std::string program = "opensu";
        std::string option = "-o";
        std::string options = "auto_unmount,default_permissions,fsname=opensu,subtype=opensu";
        std::array<char*, 3> words{program.data(), option.data(), options.data()};
        fuse_args args = FUSE_ARGS_INIT(static_cast<int>(words.size()), words.data());
        const fuse_operations calls = operations();
        fuse_ = fuse_new(&args, &calls, sizeof(calls), &served_);
        fuse_opt_free_args(&args);
        if (fuse_ == nullptr) {
            return "FUSE refused its options";
        }
        if (fuse_mount(fuse_, at.c_str()) != 0) {
            fuse_destroy(std::exchange(fuse_, nullptr));
            return "FUSE cannot mount " + at.string();
        }
        loop_ = std::thread{[this] {
            fuse_loop_config* config = fuse_loop_cfg_create();
            fuse_loop_cfg_set_max_threads(config, threadsMost);
            fuse_loop_mt(fuse_, config);
            fuse_loop_cfg_destroy(config);
        }};
        struct stat mounted{};
        if (::stat(at.c_str(), &mounted) == 0) {
            connection_ = minor(mounted.st_dev);
        }
        return {};
    }

    [[nodiscard]] InstallDrive::Tally tally() const override {
        return served_.drive.tally();
    }

  private:
    /// Ends the kernel's side even while a program holds a file open, which keeps an unmounted
    /// folder served and its threads waiting.
    void endConnection() const {
        if (connection_) {
            std::ofstream abort{"/sys/fs/fuse/connections/" + std::to_string(*connection_) +
                                "/abort"};
            abort << "1";
        }
    }

    Served served_;
    fuse* fuse_{nullptr};
    std::optional<unsigned int> connection_;
    std::thread loop_;
};

} // namespace

bool DriveMount::built() noexcept {
    return true;
}

std::unique_ptr<DriveMount> DriveMount::open(const std::vector<wire::RomFile>& files,
                                             const InstallDrive::Setup& setup, const fs::path& at,
                                             const fs::path& helper, std::string& why) {
    if (helper.empty()) {
        why = "it needs the system's fuse3 package";
        return nullptr;
    }
    std::error_code ec;
    (void)fs::status(at, ec);
    if (ec == std::errc::not_connected) {
        lucent::info("lan", "letting go of {}, left mounted by an openSU that ended", at.string());
        (void)launch::runCommand(helper.string(), {"-u", "-z", at.string()}, unmountWait);
    }
    ec.clear();
    fs::create_directories(at, ec);
    if (!ec) {
        fs::create_directories(setup.places.layer, ec);
    }
    if (ec || !fs::is_empty(at, ec)) {
        why = at.string() + (ec ? ": " + ec.message() : " is not an empty folder");
        return nullptr;
    }
    auto mount = std::make_unique<FuseMount>(files, setup);
    if (why = mount->begin(at); !why.empty()) {
        return nullptr;
    }
    return mount;
}

} // namespace opensu::lan
