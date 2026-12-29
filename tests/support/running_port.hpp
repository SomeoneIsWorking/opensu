// running_port — the SDK's example port as a game openSU started, for the tests of openSU's side.
#pragma once

#include <chrono>
#include <csignal>
#include <filesystem>
#include <functional>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include <spawn.h>
#include <sys/wait.h>
#include <unistd.h>

#include "port/port_link.hpp"
#include "ui/check.hpp"

namespace opensu::test {

/// The example port, without a window, told of `socket`.
class RunningPort {
  public:
    RunningPort(const std::filesystem::path& data, const std::filesystem::path& socket) {
        const std::string variable = std::string{port::PortLink::variable} + "=" + socket.string();
        std::string program = OPENSU_EXAMPLE_PORT;
        std::string folder = data.string();
        std::string unseen = "--no-window";
        std::vector<char*> args{program.data(), folder.data(), unseen.data(), nullptr};
        std::string kept = variable;
        std::vector<char*> environment{kept.data(), nullptr};
        if (::posix_spawn(&pid_, program.c_str(), nullptr, nullptr, args.data(),
                          environment.data()) != 0) {
            throw std::runtime_error{"the example port does not start"};
        }
    }
    ~RunningPort() {
        ::kill(pid_, SIGTERM);
        ::waitpid(pid_, nullptr, 0);
    }
    RunningPort(const RunningPort&) = delete;
    RunningPort& operator=(const RunningPort&) = delete;
    RunningPort(RunningPort&&) = delete;
    RunningPort& operator=(RunningPort&&) = delete;

  private:
    pid_t pid_{-1};
};

inline void waitUntil(const std::string& what, const std::function<bool()>& holds) {
    const auto until = std::chrono::steady_clock::now() + std::chrono::seconds{10};
    while (!holds()) {
        expect(std::chrono::steady_clock::now() < until, what.c_str());
        std::this_thread::sleep_for(std::chrono::milliseconds{5});
    }
}

} // namespace opensu::test
