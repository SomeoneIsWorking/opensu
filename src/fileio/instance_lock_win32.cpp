#include "instance_lock.hpp"

#include <system_error>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>

#include "lucent/log.h"

namespace opensu::fileio {

struct InstanceLock::File {
    HANDLE handle{INVALID_HANDLE_VALUE};
};

InstanceLock::InstanceLock(const std::filesystem::path& file, LockWait wait)
    : file_{std::make_unique<File>()} {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    // No sharing: a second openSU cannot open the file while the first holds it. A waiting lock
    // shares the file and waits on a lock of its first byte instead.
    const DWORD share = wait == LockWait::Yes ? FILE_SHARE_READ | FILE_SHARE_WRITE : 0;
    file_->handle = CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, share, nullptr,
                                OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file_->handle == INVALID_HANDLE_VALUE) {
        const DWORD code = GetLastError();
        if (code != ERROR_SHARING_VIOLATION) {
            lucent::warn("host", "cannot open {}: error {}", file.string(), code);
        }
        return;
    }
    if (wait == LockWait::Yes) {
        OVERLAPPED start{};
        if (LockFileEx(file_->handle, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &start) == 0) {
            lucent::warn("host", "cannot lock {}: error {}", file.string(), GetLastError());
            CloseHandle(file_->handle);
            file_->handle = INVALID_HANDLE_VALUE;
            return;
        }
    }
    held_ = true;
}

InstanceLock::~InstanceLock() {
    if (file_->handle != INVALID_HANDLE_VALUE) {
        CloseHandle(file_->handle);
    }
}

} // namespace opensu::fileio
