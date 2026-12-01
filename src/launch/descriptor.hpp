// descriptor — a file descriptor closed when it goes out of scope.
#pragma once

#include <unistd.h>

namespace paintedwall::launch {

class Descriptor {
  public:
    explicit Descriptor(int fd) noexcept : fd_{fd} {
    }
    ~Descriptor() {
        close();
    }
    Descriptor(const Descriptor&) = delete;
    Descriptor& operator=(const Descriptor&) = delete;
    Descriptor(Descriptor&&) = delete;
    Descriptor& operator=(Descriptor&&) = delete;

    [[nodiscard]] int get() const noexcept {
        return fd_;
    }
    /// Hands the descriptor over; this no longer closes it.
    [[nodiscard]] int release() noexcept {
        const int fd = fd_;
        fd_ = -1;
        return fd;
    }
    void close() noexcept {
        if (fd_ >= 0) {
            ::close(fd_);
            fd_ = -1;
        }
    }

  private:
    int fd_;
};

} // namespace paintedwall::launch
