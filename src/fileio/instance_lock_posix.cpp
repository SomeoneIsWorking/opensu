#include "instance_lock.hpp"

#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <sys/file.h>
#include <system_error>
#include <unistd.h>

#include "lucent/log.h"

namespace opensu::fileio {

struct InstanceLock::File {
    int fd{-1};
};

InstanceLock::InstanceLock(const std::filesystem::path& file, LockWait wait)
    : file_{std::make_unique<File>()} {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    file_->fd = ::open(file.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0644);
    if (file_->fd < 0) {
        lucent::warn("host", "cannot open {}: {}", file.string(), std::strerror(errno));
        return;
    }
    const int how = wait == LockWait::Yes ? LOCK_EX : LOCK_EX | LOCK_NB;
    int locked = ::flock(file_->fd, how);
    while (locked != 0 && errno == EINTR) {
        locked = ::flock(file_->fd, how);
    }
    if (locked != 0) {
        ::close(file_->fd);
        file_->fd = -1;
        return;
    }
    held_ = true;
}

InstanceLock::~InstanceLock() {
    if (file_->fd >= 0) {
        ::close(file_->fd);
    }
}

} // namespace opensu::fileio
