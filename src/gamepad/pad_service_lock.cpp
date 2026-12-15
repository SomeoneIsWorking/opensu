#include "pad_service_lock.hpp"

#include <cerrno>
#include <stdexcept>
#include <system_error>

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace opensu::gamepad {

PadServiceLock::PadServiceLock(const std::filesystem::path& directory) {
    const std::filesystem::path file = directory / padServiceLockFile;
    std::filesystem::create_directories(directory);
    // Readable by everyone: the session's shell tests it.
    fd_ = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (fd_ < 0) {
        throw std::system_error{errno, std::generic_category(), "open " + file.string()};
    }
    if (::flock(fd_, LOCK_EX | LOCK_NB) != 0) {
        const int error = errno;
        ::close(fd_);
        if (error == EWOULDBLOCK) {
            throw std::runtime_error{"another opensu-pads holds " + file.string()};
        }
        throw std::system_error{error, std::generic_category(), "flock " + file.string()};
    }
}

PadServiceLock::~PadServiceLock() {
    ::close(fd_);
}

bool PadServiceLock::held(const std::filesystem::path& directory) {
    if (directory.empty()) {
        return false;
    }
    const std::filesystem::path file = directory / padServiceLockFile;
    const int fd = ::open(file.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    const bool busy = ::flock(fd, LOCK_SH | LOCK_NB) != 0 && errno == EWOULDBLOCK;
    ::close(fd);
    return busy;
}

} // namespace opensu::gamepad
