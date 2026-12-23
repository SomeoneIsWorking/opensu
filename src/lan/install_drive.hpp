// install_drive — a paired openSU's installed game as a folder here, its files read from the host
// as they are asked for (`docs/plans/lan-game-drive.md`). Blocks read are kept on disk, so a second
// run reads them here; what the game writes goes to a layer of whole files here, which reads see
// first, and never to the host. Paths are `/`-separated inside the folder, the folder itself empty.
// What shows it to programs is `DriveMount`. Linux and Android. Safe from any thread.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include "net/result.hpp"
#include "wire.hpp"

namespace opensu::lan {

class InstallDrive {
  public:
    struct Places {
        /// The blocks read from the host.
        std::filesystem::path cache;
        /// What was written here, and which of the host's files were removed.
        std::filesystem::path layer;
    };
    struct Setup {
        Places places;
        /// `length` bytes (at most `wire::romChunkBytes`) of the host's file from `offset`; blocks.
        std::function<net::Result<std::string>(const std::string& path, std::uint64_t offset,
                                               std::uint64_t length)>
            fetch;
        /// The host cannot be read any more, with why: said once, on the thread that read; every
        /// read of it after that is refused at once.
        std::function<void(const std::string& why)> lost;
        /// How long a read is tried again while the host does not answer.
        std::chrono::milliseconds patience{std::chrono::seconds{15}};
    };
    /// A file or folder as programs see it.
    struct Entry {
        bool folder{false};
        bool executable{false};
        std::uint64_t bytes{0};
        /// Seconds since 1970; 0 when the host does not say.
        std::int64_t modified{0};
    };

    /// The folder holding `files`, as the host lists them (`installFilesRoute`).
    InstallDrive(const std::vector<wire::RomFile>& files, Setup setup);
    ~InstallDrive();
    InstallDrive(const InstallDrive&) = delete;
    InstallDrive& operator=(const InstallDrive&) = delete;
    InstallDrive(InstallDrive&&) = delete;
    InstallDrive& operator=(InstallDrive&&) = delete;

    [[nodiscard]] std::optional<Entry> find(const std::string& path) const;
    /// The names in folder `path`.
    [[nodiscard]] std::vector<std::string> list(const std::string& path) const;

    // Each returns what went wrong, or a default `std::errc`.
    /// Fills `into` from `offset`, `got` bytes of it, less at the file's end.
    [[nodiscard]] std::errc read(const std::string& path, std::uint64_t offset,
                                 std::span<char> into, std::size_t& got);
    [[nodiscard]] std::errc write(const std::string& path, std::uint64_t offset,
                                  std::span<const char> from);
    [[nodiscard]] std::errc resize(const std::string& path, std::uint64_t bytes);
    [[nodiscard]] std::errc create(const std::string& path, bool executable);
    [[nodiscard]] std::errc makeFolder(const std::string& path);
    [[nodiscard]] std::errc remove(const std::string& path);
    /// A folder of the host's is refused as on another drive, so whoever moves it copies it.
    [[nodiscard]] std::errc rename(const std::string& from, const std::string& to);

    /// Bytes read from the host, and from the blocks kept here, since the start.
    struct Tally {
        std::uint64_t fetched{0};
        std::uint64_t kept{0};
    };
    [[nodiscard]] Tally tally() const;

  private:
    struct HostFile {
        std::uint64_t bytes{0};
        std::int64_t modified{0};
        bool executable{false};
    };
    class Blocks;

    [[nodiscard]] std::filesystem::path layered(const std::string& path) const;
    /// Whether the host's file or folder `path` is still seen here. Under `mutex_`.
    [[nodiscard]] bool hostHas(const std::string& path) const;
    [[nodiscard]] std::optional<Entry> look(const std::string& path) const;
    /// The kept blocks of host file `path`, opened the first time. Under `mutex_`.
    std::shared_ptr<Blocks> blocksOf(const std::string& path, const HostFile& file);
    /// Has blocks `first` to `last` of `path` kept here, reading what is missing from the host.
    [[nodiscard]] std::errc ensure(const std::string& path, Blocks& blocks, std::uint64_t first,
                                   std::uint64_t last);
    [[nodiscard]] net::Result<std::string> ask(const std::string& path, std::uint64_t offset,
                                               std::uint64_t length);
    [[nodiscard]] std::errc readHost(const std::string& path, const HostFile& file,
                                     std::uint64_t offset, std::span<char> into, std::size_t& got);
    /// Has `path` in the layer whole, copied from the host when it is not there yet.
    [[nodiscard]] std::errc raise(const std::string& path);
    [[nodiscard]] std::errc makeParent(const std::string& path) const;
    void markRemoved(const std::string& path);
    void keepRemoved() const;

    Setup setup_;
    std::map<std::string, HostFile, std::less<>> files_;
    /// The host's folders, each with the names in it.
    std::map<std::string, std::set<std::string>, std::less<>> folders_;
    mutable std::mutex mutex_;
    std::condition_variable arrived_;
    std::set<std::string, std::less<>> removed_;
    std::map<std::string, std::shared_ptr<Blocks>, std::less<>> open_;
    Tally tally_;
    bool lost_{false};
    /// One file is copied into the layer at a time.
    std::mutex raising_;
};

} // namespace opensu::lan
