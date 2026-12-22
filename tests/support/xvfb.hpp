// An X server for tests of what openSU reads from one (Xvfb).
#pragma once

#include <csignal>
#include <optional>
#include <string>

#include <sys/wait.h>
#include <unistd.h>

namespace opensu::test {

/// An Xvfb on a display it picks itself, ended on scope exit.
class Xvfb {
  public:
    Xvfb() {
        int pipeFds[2];
        if (pipe(pipeFds) != 0) {
            return;
        }
        pid_ = fork();
        if (pid_ == 0) {
            close(pipeFds[0]);
            const std::string fd = std::to_string(pipeFds[1]);
            execlp("Xvfb", "Xvfb", "-displayfd", fd.c_str(), "-nolisten", "tcp", nullptr);
            _exit(127);
        }
        close(pipeFds[1]);
        std::string number;
        char c = 0;
        while (read(pipeFds[0], &c, 1) == 1 && c != '\n') {
            number += c;
        }
        close(pipeFds[0]);
        if (!number.empty()) {
            display_ = ":" + number;
        }
    }
    ~Xvfb() {
        if (pid_ > 0) {
            kill(pid_, SIGTERM);
            waitpid(pid_, nullptr, 0);
        }
    }
    Xvfb(const Xvfb&) = delete;
    Xvfb& operator=(const Xvfb&) = delete;

    [[nodiscard]] const std::optional<std::string>& display() const {
        return display_;
    }

  private:
    pid_t pid_{-1};
    std::optional<std::string> display_;
};

} // namespace opensu::test
