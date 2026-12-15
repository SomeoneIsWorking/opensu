#include "served_axes.hpp"

#include <array>
#include <atomic>
#include <cerrno>
#include <cstdint>
#include <string>
#include <system_error>

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

namespace opensu::gamepad {
namespace {

/// The six values, then the six ranges' ends.
constexpr std::size_t words = 6 + 12;

/// The shared page: odd `sequence` while the writer is mid-update.
struct Shared {
    std::atomic<std::uint32_t> sequence;
    std::array<std::atomic<std::int32_t>, words> values;
};
static_assert(std::atomic<std::uint32_t>::is_always_lock_free);
static_assert(std::atomic<std::int32_t>::is_always_lock_free);

/// How many times a reader tries before it gives up on a writer mid-update.
constexpr int readTries = 64;

std::system_error lastError(const std::string& what) {
    return std::system_error{errno, std::generic_category(), what};
}

} // namespace

std::filesystem::path servedAxesFile(const std::filesystem::path& directory,
                                     std::string_view node) {
    return directory / (std::string{node} + ".axes");
}

ServedAxesWriter::ServedAxesWriter(std::filesystem::path file) : file_{std::move(file)} {
    const int fd = ::open(file_.c_str(), O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (fd < 0) {
        throw lastError("open " + file_.string());
    }
    // The umask must not take the session's read away.
    if (::fchmod(fd, 0644) != 0 || ::ftruncate(fd, sizeof(Shared)) != 0) {
        const std::system_error failure = lastError("size " + file_.string());
        ::close(fd);
        throw failure;
    }
    shared_ = ::mmap(nullptr, sizeof(Shared), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    ::close(fd);
    if (shared_ == MAP_FAILED) {
        shared_ = nullptr;
        throw lastError("mmap " + file_.string());
    }
}

ServedAxesWriter::~ServedAxesWriter() {
    ::munmap(shared_, sizeof(Shared));
    std::error_code ignored;
    std::filesystem::remove(file_, ignored);
}

void ServedAxesWriter::publish(const RawAxes& axes) {
    auto& shared = *static_cast<Shared*>(shared_);
    const std::uint32_t at = shared.sequence.load(std::memory_order_relaxed);
    shared.sequence.store(at + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    for (std::size_t axis = 0; axis < axes.value.size(); ++axis) {
        shared.values[axis].store(axes.value[axis], std::memory_order_relaxed);
        shared.values[6 + (2 * axis)].store(axes.range[axis].min, std::memory_order_relaxed);
        shared.values[7 + (2 * axis)].store(axes.range[axis].max, std::memory_order_relaxed);
    }
    shared.sequence.store(at + 2, std::memory_order_release);
}

ServedAxesReader::ServedAxesReader(const std::filesystem::path& file) {
    const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        throw lastError("open " + file.string());
    }
    shared_ = ::mmap(nullptr, sizeof(Shared), PROT_READ, MAP_SHARED, fd, 0);
    ::close(fd);
    if (shared_ == MAP_FAILED) {
        shared_ = nullptr;
        throw lastError("mmap " + file.string());
    }
}

ServedAxesReader::~ServedAxesReader() {
    ::munmap(const_cast<void*>(shared_), sizeof(Shared));
}

std::optional<RawAxes> ServedAxesReader::read() const {
    const auto& shared = *static_cast<const Shared*>(shared_);
    for (int attempt = 0; attempt < readTries; ++attempt) {
        const std::uint32_t before = shared.sequence.load(std::memory_order_acquire);
        if ((before & 1U) != 0U) {
            continue;
        }
        RawAxes axes;
        for (std::size_t axis = 0; axis < axes.value.size(); ++axis) {
            axes.value[axis] = shared.values[axis].load(std::memory_order_relaxed);
            axes.range[axis] = {
                .min = shared.values[6 + (2 * axis)].load(std::memory_order_relaxed),
                .max = shared.values[7 + (2 * axis)].load(std::memory_order_relaxed)};
        }
        std::atomic_thread_fence(std::memory_order_acquire);
        if (shared.sequence.load(std::memory_order_relaxed) == before) {
            return axes;
        }
    }
    return std::nullopt;
}

} // namespace opensu::gamepad
