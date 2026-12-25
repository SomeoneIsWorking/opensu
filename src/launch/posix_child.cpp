#include "child_process.hpp"
#include "conversation.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <signal.h>
#include <spawn.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include "argv.hpp"
#include "child_environment.hpp"
#include "child_pipe.hpp"
#include "descriptor.hpp"
#include "lucent/log.h"
#include "process_id.hpp"

namespace opensu::launch {
namespace {

namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

constexpr auto step = std::chrono::milliseconds{5};

int exitCode(int status) {
    return WIFEXITED(status) ? WEXITSTATUS(status) : 128 + WTERMSIG(status);
}

constexpr auto readSlice = std::chrono::milliseconds{100};

/// How much a conversation takes in at once, so a child that never stops writing holds nothing up.
constexpr std::size_t heardAtOnce = std::size_t{1} << 20U;
/// A line longer than this is no answer.
constexpr std::size_t longestLine = std::size_t{32} << 20U;

/// One of a child's outputs, cut into lines for its callback; `fd` is -1 once it ends.
struct LineSplit {
    int fd{-1};
    const std::function<void(std::string_view)>* onLine{nullptr};
    std::string pending{};

    void take(std::string_view bytes) {
        pending.append(bytes);
        for (std::size_t end = pending.find('\n'); end != std::string::npos;
             end = pending.find('\n')) {
            (*onLine)(std::string_view{pending}.substr(0, end));
            pending.erase(0, end + 1);
        }
    }
    void finish() {
        if (!pending.empty()) {
            (*onLine)(pending);
        }
    }
};
/// How long a stopped child has to end on SIGTERM before it is killed.
constexpr auto termGrace = std::chrono::seconds{2};
/// How long a dropped conversation's child has to end on its closed pipes before it is signalled.
constexpr auto closeGrace = std::chrono::milliseconds{200};

/// The exit code of `pid` once it ended, and was reaped, within `wait`.
std::optional<int> exitWithin(pid_t pid, Clock::duration wait) {
    const Clock::time_point until = Clock::now() + wait;
    int status = 0;
    for (;;) {
        if (waitpid(pid, &status, WNOHANG) == pid) {
            return exitCode(status);
        }
        if (Clock::now() >= until) {
            return std::nullopt;
        }
        std::this_thread::sleep_for(step);
    }
}

/// Whether `pid` ended, and was reaped, within `wait`.
bool reapedWithin(pid_t pid, Clock::duration wait) {
    return exitWithin(pid, wait).has_value();
}

/// Sends `signal` (`name`) to the group `pid` leads, logging what came of it; true when sent.
bool signalGroup(pid_t pid, int signal, const char* name) {
    const bool sent = ::kill(-pid, signal) == 0;
    const int error = errno;
    lucent::info("launch", "{} to process group {}: {}", name, pid,
                 sent ? "sent" : std::strerror(error));
    return sent;
}

/// Ends the child's process group: SIGTERM, then SIGKILL after the grace, and reaps it. A group
/// no signal reaches (a setuid child that refuses this user's) is left, unreaped, to end itself.
void endGroup(pid_t pid) {
    if (signalGroup(pid, SIGTERM, "SIGTERM") && reapedWithin(pid, termGrace)) {
        static_cast<void>(::kill(-pid, SIGKILL));
        return;
    }
    if (!signalGroup(pid, SIGKILL, "SIGKILL") && !reapedWithin(pid, Clock::duration::zero())) {
        lucent::warn("launch", "process {} cannot be signalled; left to end on its own", pid);
        return;
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
    }
}

/// Writes all of `data` to `fd`; false when the reader is gone or the write failed. A closed
/// reader raises SIGPIPE, which is held back for the write and taken so it never reaches the
/// process.
bool writeAll(int fd, std::string_view data) {
    sigset_t pipeSignal;
    sigemptyset(&pipeSignal);
    sigaddset(&pipeSignal, SIGPIPE);
    sigset_t previous;
    pthread_sigmask(SIG_BLOCK, &pipeSignal, &previous);
    bool ok = true;
    while (ok && !data.empty()) {
        const ssize_t put = write(fd, data.data(), data.size());
        if (put < 0 && errno == EINTR) {
            continue;
        }
        ok = put > 0;
        if (ok) {
            data.remove_prefix(static_cast<std::size_t>(put));
        }
    }
    sigset_t pending;
    sigemptyset(&pending);
    if (!ok && sigpending(&pending) == 0 && sigismember(&pending, SIGPIPE) == 1) {
        int taken = 0;
        sigwait(&pipeSignal, &taken);
    }
    pthread_sigmask(SIG_SETMASK, &previous, nullptr);
    return ok;
}

} // namespace

ProcessId ownProcessId() noexcept {
    return getpid();
}

bool child::namesFile(const std::string& program) {
    return program.find('/') != std::string::npos;
}

std::optional<fs::path> child::executableAt(const fs::path& candidate) {
    std::error_code ec;
    if (fs::is_regular_file(candidate, ec) && access(candidate.c_str(), X_OK) == 0) {
        return candidate;
    }
    return std::nullopt;
}

std::optional<int> child::run(const std::string& program, const std::vector<std::string>& args,
                              std::chrono::milliseconds timeout) {
    Argv argv{program, args};
    ChildEnvironment environment;

    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_addopen(&actions, STDOUT_FILENO, "/dev/null", O_WRONLY, 0);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    pid_t pid = -1;
    const int spawned =
        posix_spawnp(&pid, program.c_str(), &actions, nullptr, argv.data(), environment.data());
    posix_spawn_file_actions_destroy(&actions);
    if (spawned != 0) {
        lucent::warn("launch", "cannot run {}: {}", program, std::strerror(spawned));
        return std::nullopt;
    }

    const Clock::time_point until = Clock::now() + timeout;
    int status = 0;
    for (;;) {
        const pid_t done = waitpid(pid, &status, WNOHANG);
        if (done == pid) {
            return exitCode(status);
        }
        if (done < 0 && errno != EINTR) {
            return std::nullopt;
        }
        if (Clock::now() >= until) {
            lucent::error("launch", "{} did not finish in time; killing it", program);
            ::kill(pid, SIGKILL);
            while (waitpid(pid, &status, 0) < 0 && errno == EINTR) {
            }
            return std::nullopt;
        }
        std::this_thread::sleep_for(step);
    }
}

std::optional<int> child::stream(const std::string& program, const std::vector<std::string>& args,
                                 const std::function<void(std::string_view)>& onLine,
                                 const std::stop_token& stop, CaptureErrors errors,
                                 std::string_view input,
                                 const std::function<void(std::string_view)>& onErrorLine,
                                 const std::filesystem::path& dir,
                                 const std::vector<std::string>& added) {
#if defined(__ANDROID__) && __ANDROID_API__ < 34
    // Bionic has posix_spawn_file_actions_addchdir_np from API 34 on.
    if (!dir.empty()) {
        lucent::warn("launch", "cannot run {} in {}: no spawn chdir before Android 14", program,
                     dir.string());
        return std::nullopt;
    }
#endif
    std::array<int, 2> ends{};
    std::array<int, 2> inEnds{-1, -1};
    std::array<int, 2> errorEnds{-1, -1};
    const bool apart = errors == CaptureErrors::Apart;
    if (!openChildPipe(ends) || (!input.empty() && !openChildPipe(inEnds)) ||
        (apart && !openChildPipe(errorEnds))) {
        lucent::warn("launch", "cannot make a pipe for {}: {}", program, std::strerror(errno));
        return std::nullopt;
    }
    Descriptor reader{ends[0]};
    Descriptor writer{ends[1]};
    Descriptor errorReader{errorEnds[0]};
    Descriptor errorWriter{errorEnds[1]};
    Descriptor inReader{inEnds[0]};
    Descriptor inWriter{inEnds[1]};

    Argv argv{program, args};
    ChildEnvironment environment{added};
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    if (input.empty()) {
        posix_spawn_file_actions_addopen(&actions, STDIN_FILENO, "/dev/null", O_RDONLY, 0);
    } else {
        posix_spawn_file_actions_adddup2(&actions, inReader.get(), STDIN_FILENO);
    }
    posix_spawn_file_actions_adddup2(&actions, writer.get(), STDOUT_FILENO);
    if (errors == CaptureErrors::Merged) {
        posix_spawn_file_actions_adddup2(&actions, writer.get(), STDERR_FILENO);
    } else if (apart) {
        posix_spawn_file_actions_adddup2(&actions, errorWriter.get(), STDERR_FILENO);
    } else {
        posix_spawn_file_actions_addopen(&actions, STDERR_FILENO, "/dev/null", O_WRONLY, 0);
    }
#if !defined(__ANDROID__) || __ANDROID_API__ >= 34
    if (!dir.empty()) {
        posix_spawn_file_actions_addchdir_np(&actions, dir.c_str());
    }
#endif
    // A group of its own, so stopping it reaches the processes the child starts.
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attributes, 0);
    pid_t pid = -1;
    const int spawned =
        posix_spawnp(&pid, program.c_str(), &actions, &attributes, argv.data(), environment.data());
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    if (spawned != 0) {
        lucent::warn("launch", "cannot run {}: {}", program, std::strerror(spawned));
        return std::nullopt;
    }
    writer.close();
    errorWriter.close();
    inReader.close();
    // Fed apart from the reads, so a child that writes before it reads cannot stall both.
    std::jthread feeder;
    if (!input.empty()) {
        feeder = std::jthread{[&inWriter, input] {
            writeAll(inWriter.get(), input);
            inWriter.close();
        }};
    }

    // stdout, then stderr when it is kept apart; both read as they come, so neither fills up.
    std::array<LineSplit, 2> splits{LineSplit{.fd = reader.get(), .onLine = &onLine},
                                    LineSplit{.fd = errorReader.get(), .onLine = &onErrorLine}};
    std::array<char, 4096> chunk{};
    for (;;) {
        if (stop.stop_requested()) {
            endGroup(pid);
            return std::nullopt;
        }
        std::array<pollfd, 2> watch{};
        nfds_t watched = 0;
        for (const LineSplit& split : splits) {
            if (split.fd >= 0) {
                watch.at(watched++) = pollfd{.fd = split.fd, .events = POLLIN, .revents = 0};
            }
        }
        if (watched == 0) {
            break;
        }
        const int ready = poll(watch.data(), watched, static_cast<int>(readSlice.count()));
        if (ready < 0 && errno != EINTR) {
            break;
        }
        if (ready <= 0) {
            continue;
        }
        for (nfds_t at = 0; at < watched; ++at) {
            if (watch.at(at).revents == 0) {
                continue;
            }
            LineSplit& split = *std::ranges::find(splits, watch.at(at).fd, &LineSplit::fd);
            const ssize_t got = read(split.fd, chunk.data(), chunk.size());
            if (got > 0) {
                split.take(std::string_view{chunk.data(), static_cast<std::size_t>(got)});
            } else if (got == 0 || errno != EINTR) {
                split.fd = -1;
            }
        }
    }
    for (LineSplit& split : splits) {
        split.finish();
    }
    int status = 0;
    while (waitpid(pid, &status, 0) < 0) {
        if (errno != EINTR) {
            return std::nullopt;
        }
    }
    return exitCode(status);
}

std::unique_ptr<Conversation> Conversation::start(const std::string& program,
                                                  const std::vector<std::string>& args,
                                                  const std::filesystem::path& errors) {
    std::array<int, 2> inEnds{};
    if (!openChildPipe(inEnds)) {
        lucent::warn("launch", "cannot make a pipe for {}: {}", program, std::strerror(errno));
        return nullptr;
    }
    Descriptor inReader{inEnds[0]};
    Descriptor inWriter{inEnds[1]};
    std::array<int, 2> outEnds{};
    if (!openChildPipe(outEnds)) {
        lucent::warn("launch", "cannot make a pipe for {}: {}", program, std::strerror(errno));
        return nullptr;
    }
    Descriptor outReader{outEnds[0]};
    Descriptor outWriter{outEnds[1]};

    Argv argv{program, args};
    ChildEnvironment environment;
    posix_spawn_file_actions_t actions;
    posix_spawn_file_actions_init(&actions);
    posix_spawn_file_actions_adddup2(&actions, inReader.get(), STDIN_FILENO);
    posix_spawn_file_actions_adddup2(&actions, outWriter.get(), STDOUT_FILENO);
    posix_spawn_file_actions_addopen(&actions, STDERR_FILENO,
                                     errors.empty() ? "/dev/null" : errors.c_str(),
                                     O_WRONLY | O_CREAT | O_APPEND, S_IRUSR | S_IWUSR);
    posix_spawnattr_t attributes;
    posix_spawnattr_init(&attributes);
    posix_spawnattr_setflags(&attributes, POSIX_SPAWN_SETPGROUP);
    posix_spawnattr_setpgroup(&attributes, 0);
    pid_t pid = -1;
    const int spawned =
        posix_spawnp(&pid, program.c_str(), &actions, &attributes, argv.data(), environment.data());
    posix_spawn_file_actions_destroy(&actions);
    posix_spawnattr_destroy(&attributes);
    if (spawned != 0) {
        lucent::warn("launch", "cannot run {}: {}", program, std::strerror(spawned));
        return nullptr;
    }
    inReader.close();
    outWriter.close();
    // Read only what is there, so the caller's poll loop never blocks on the child.
    fcntl(outReader.get(), F_SETFL,
          static_cast<int>(static_cast<unsigned>(fcntl(outReader.get(), F_GETFL)) |
                           unsigned{O_NONBLOCK}));
    return std::make_unique<Conversation>(
        pid, Conversation::Ends{.input = inWriter.release(), .output = outReader.release()});
}

Conversation::Conversation(int pid, Ends ends) noexcept
    : pid_{pid}, input_{ends.input}, output_{ends.output} {
}

Conversation::~Conversation() {
    // As polkit's own agents end their helper: pipes closed, a signal only if that is not enough.
    closeInput();
    ::close(output_);
    if (!status_ && !reapedWithin(pid_, closeGrace)) {
        endGroup(pid_);
    }
}

void Conversation::closeInput() {
    if (input_ >= 0) {
        ::close(std::exchange(input_, -1));
    }
}

std::optional<int> Conversation::finish(std::chrono::milliseconds most) {
    closeInput();
    if (!status_) {
        status_ = exitWithin(pid_, most);
    }
    return status_;
}

void Conversation::wait(std::chrono::milliseconds most) const {
    pollfd watch{.fd = output_, .events = POLLIN, .revents = 0};
    static_cast<void>(poll(&watch, 1, static_cast<int>(most.count())));
}

bool Conversation::say(std::string_view line) {
    return input_ >= 0 && writeAll(input_, line) && writeAll(input_, "\n");
}

std::vector<std::string> Conversation::heard() {
    std::array<char, 4096> chunk{};
    std::size_t taken = 0;
    while (taken < heardAtOnce) {
        const ssize_t got = read(output_, chunk.data(), chunk.size());
        if (got > 0) {
            pending_.append(chunk.data(), static_cast<std::size_t>(got));
            taken += static_cast<std::size_t>(got);
            continue;
        }
        if (got < 0 && errno == EINTR) {
            continue;
        }
        ended_ = got == 0;
        break;
    }
    std::vector<std::string> lines;
    std::size_t start = 0;
    for (std::size_t end = pending_.find('\n'); end != std::string::npos;
         end = pending_.find('\n', start)) {
        lines.push_back(pending_.substr(start, end - start));
        start = end + 1;
    }
    pending_.erase(0, start);
    if (pending_.size() > longestLine) {
        lucent::warn("launch", "process {} wrote a line with no end; leaving it", pid_);
        pending_.clear();
        ended_ = true;
    }
    if (ended_ && !pending_.empty()) {
        lines.push_back(std::exchange(pending_, std::string{}));
    }
    return lines;
}

} // namespace opensu::launch
