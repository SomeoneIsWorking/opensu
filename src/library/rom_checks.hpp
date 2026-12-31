// rom_checks — which ROM files are damaged, by the checksums they carry: each block's in a CHD disc
// image, each file's in a zip. One file at a time is read whole on a thread of its own, only while
// allowed; the answers are kept and asked again when a file's size or time changes.
#pragma once

#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <functional>
#include <map>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

#include "rom_tree.hpp"

namespace opensu::library::roms {

enum class RomCheck : std::uint8_t {
    /// It carries no checksum, or none that can be read here.
    Unchecked,
    Whole,
    Damaged,
};

/// Whether a file of this name carries checksums (`checkRom` can tell).
[[nodiscard]] bool carriesChecksums(const std::filesystem::path& file);

/// Reads `file` whole against its checksums; nothing when `goOn` said to stop first.
[[nodiscard]] std::optional<RomCheck> checkRom(const std::filesystem::path& file,
                                               const std::function<bool()>& goOn);

class RomChecks {
  public:
    /// Checks nothing: no file is damaged.
    RomChecks() = default;
    /// Keeps its answers in `kept`, a file.
    explicit RomChecks(std::filesystem::path kept);
    ~RomChecks();
    RomChecks(const RomChecks&) = delete;
    RomChecks& operator=(const RomChecks&) = delete;
    RomChecks(RomChecks&&) = delete;
    RomChecks& operator=(RomChecks&&) = delete;

    /// Whether `file` as it is now is known to be damaged. One not checked yet is queued, and is
    /// not until its check says so.
    [[nodiscard]] bool damaged(const RomNode& file);

    /// Files are read only while allowed; a read under way stops at its next block and starts
    /// over later.
    void allow(bool allowed);

    /// Counts the files found damaged, for a library that lists them to read again.
    [[nodiscard]] std::uint64_t found() const;

    /// The damaged files that are still there, by path.
    [[nodiscard]] std::vector<std::filesystem::path> damagedFiles() const;

  private:
    struct Kept {
        std::uintmax_t size{0};
        std::int64_t modified{0};
        RomCheck check{RomCheck::Unchecked};
    };

    void load();
    void save();
    void run(const std::stop_token& stop);

    std::filesystem::path file_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::map<std::string, Kept> kept_;
    std::deque<RomNode> queue_;
    bool allowed_{false};
    std::uint64_t found_{0};
    /// Last, so it stops before what it uses goes.
    std::jthread worker_;
};

} // namespace opensu::library::roms
