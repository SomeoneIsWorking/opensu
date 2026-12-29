#include "child_process.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <thread>

#include "conversation_child.hpp"
#include "lucent/log.h"
#include "process_id.hpp"
#include "win32.hpp"

namespace opensu::launch {
namespace {

namespace fs = std::filesystem;
using win32::commandLine;
using win32::Handle;
using win32::lastError;

constexpr auto step = std::chrono::milliseconds{5};
/// The extensions CreateProcessW runs, in the order it tries them.
constexpr std::array<std::wstring_view, 2> runnableExtensions{L".exe", L".com"};

/// The null device, inheritable, for a child's discarded stream.
HANDLE openNull(DWORD access) {
    SECURITY_ATTRIBUTES inherit{.nLength = sizeof(SECURITY_ATTRIBUTES),
                                .lpSecurityDescriptor = nullptr,
                                .bInheritHandle = TRUE};
    return CreateFileW(L"NUL", access, FILE_SHARE_READ | FILE_SHARE_WRITE, &inherit, OPEN_EXISTING,
                       FILE_ATTRIBUTE_NORMAL, nullptr);
}

/// Which end of a pipe the child inherits; the other stays with openSU.
enum class ChildEnd : std::uint8_t { Write, Read };

/// A pipe whose `childEnd` the child inherits.
bool makePipe(Handle& reader, Handle& writer, ChildEnd childEnd = ChildEnd::Write) {
    SECURITY_ATTRIBUTES inherit{.nLength = sizeof(SECURITY_ATTRIBUTES),
                                .lpSecurityDescriptor = nullptr,
                                .bInheritHandle = TRUE};
    if (CreatePipe(reader.put(), writer.put(), &inherit, 0) == 0) {
        return false;
    }
    const Handle& kept = childEnd == ChildEnd::Write ? reader : writer;
    return SetHandleInformation(kept.get(), HANDLE_FLAG_INHERIT, 0) != 0;
}

/// What a read of a child's output came to.
using Taken = ConversationChild::Read;

/// Adds a piece of what waits in `reader` to `into`, without waiting for more.
Taken takeFrom(const Handle& reader, std::string& into) {
    DWORD available = 0;
    if (PeekNamedPipe(reader.get(), nullptr, 0, nullptr, &available, nullptr) == 0) {
        return Taken::Ended;
    }
    if (available == 0) {
        return Taken::Nothing;
    }
    std::array<char, 4096> chunk{};
    DWORD got = 0;
    const DWORD want = std::min<DWORD>(available, static_cast<DWORD>(chunk.size()));
    if (ReadFile(reader.get(), chunk.data(), want, &got, nullptr) == 0 || got == 0) {
        return Taken::Ended;
    }
    into.append(chunk.data(), got);
    return Taken::Some;
}

/// Writes all of `data`; false when the reader is gone.
bool writeAll(const Handle& writer, std::string_view data) {
    while (!data.empty()) {
        DWORD put = 0;
        const auto piece = static_cast<DWORD>(std::min<std::size_t>(data.size(), 1U << 16U));
        if (WriteFile(writer.get(), data.data(), piece, &put, nullptr) == 0 || put == 0) {
            return false;
        }
        data.remove_prefix(put);
    }
    return true;
}

/// One of a child's outputs, cut into lines for its callback; closed once every writer is gone.
struct LineSplit {
    Handle* reader{nullptr};
    const std::function<void(std::string_view)>* onLine{nullptr};
    std::string pending{};
    bool open{false};

    /// Reads what is waiting; false when nothing was.
    bool read() {
        const Taken taken = takeFrom(*reader, pending);
        open = taken != Taken::Ended;
        if (taken != Taken::Some) {
            return false;
        }
        for (std::size_t end = pending.find('\n'); end != std::string::npos;
             end = pending.find('\n')) {
            std::string_view text = std::string_view{pending}.substr(0, end);
            if (text.ends_with('\r')) {
                text.remove_suffix(1);
            }
            (*onLine)(text);
            pending.erase(0, end + 1);
        }
        return true;
    }
    void finish() {
        if (!pending.empty()) {
            (*onLine)(pending);
        }
    }
};

/// A started child: its process, and the Job Object that owns what it starts.
struct Started {
    Handle process;
    Handle job;
};

/// The handles a child gets as its stdin, stdout and stderr.
struct StandardHandles {
    HANDLE input;
    HANDLE output;
    HANDLE errors;
};

/// Starts `program` with the given standard handles in `dir` (this process's when empty),
/// suspended until it is in its job.
bool startChild(const std::string& program, const std::vector<std::string>& args,
                const StandardHandles& standard, Started& started,
                const std::filesystem::path& dir = {}, const std::vector<std::string>& added = {}) {
    started.job.reset(CreateJobObjectW(nullptr, nullptr));
    if (started.job.get() == nullptr) {
        lucent::warn("launch", "cannot make a job for {}: error {}", program, lastError());
        return false;
    }
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};
    limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
    SetInformationJobObject(started.job.get(), JobObjectExtendedLimitInformation, &limits,
                            sizeof(limits));

    std::wstring line = commandLine(program, args);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    startup.dwFlags = STARTF_USESTDHANDLES;
    startup.hStdInput = standard.input;
    startup.hStdOutput = standard.output;
    startup.hStdError = standard.errors;
    PROCESS_INFORMATION info{};
    std::wstring block = win32::environmentBlock(added);
    if (CreateProcessW(nullptr, line.data(), nullptr, nullptr, TRUE,
                       CREATE_SUSPENDED | CREATE_NO_WINDOW | CREATE_UNICODE_ENVIRONMENT,
                       block.data(), dir.empty() ? nullptr : dir.c_str(), &startup, &info) == 0) {
        lucent::warn("launch", "cannot run {}: error {}", program, lastError());
        return false;
    }
    started.process.reset(info.hProcess);
    const Handle thread{info.hThread};
    if (AssignProcessToJobObject(started.job.get(), info.hProcess) == 0) {
        lucent::warn("launch", "cannot put {} in its job: error {}", program, lastError());
        TerminateProcess(info.hProcess, 1);
        return false;
    }
    ResumeThread(thread.get());
    return true;
}

std::optional<int> exitCodeOf(HANDLE process) {
    DWORD code = 0;
    if (GetExitCodeProcess(process, &code) == 0) {
        return std::nullopt;
    }
    return static_cast<int>(code);
}

/// `file` opened to be added to, inheritable, for a child's stderr.
HANDLE openToAdd(const fs::path& file) {
    SECURITY_ATTRIBUTES inherit{.nLength = sizeof(SECURITY_ATTRIBUTES),
                                .lpSecurityDescriptor = nullptr,
                                .bInheritHandle = TRUE};
    return CreateFileW(file.c_str(), FILE_APPEND_DATA,
                       FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, &inherit,
                       OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
}

/// A conversation's child and what it starts, in a job of their own that ends with this.
class SpokenWith final : public ConversationChild {
  public:
    SpokenWith() = default;
    ~SpokenWith() override {
        input_.close();
        output_.close();
        if (started_.process.valid() &&
            WaitForSingleObject(started_.process.get(),
                                static_cast<DWORD>(conversationCloseGrace.count())) !=
                WAIT_OBJECT_0) {
            lucent::info("launch", "a program that did not leave is ended");
            TerminateJobObject(started_.job.get(), 1);
        }
    }
    SpokenWith(const SpokenWith&) = delete;
    SpokenWith& operator=(const SpokenWith&) = delete;
    SpokenWith(SpokenWith&&) = delete;
    SpokenWith& operator=(SpokenWith&&) = delete;

    [[nodiscard]] bool begin(const std::string& program, const std::vector<std::string>& args,
                             const fs::path& errors) {
        Handle inReader;
        Handle outWriter;
        if (!makePipe(inReader, input_, ChildEnd::Read) || !makePipe(output_, outWriter)) {
            lucent::warn("launch", "cannot make a pipe for {}: error {}", program, lastError());
            return false;
        }
        const Handle log{errors.empty() ? openNull(GENERIC_WRITE) : openToAdd(errors)};
        return startChild(program, args,
                          {.input = inReader.get(), .output = outWriter.get(), .errors = log.get()},
                          started_);
    }

    /// Windows polls no pipe: `wait` looks at it instead.
    [[nodiscard]] int readable() const noexcept override {
        return -1;
    }
    bool write(std::string_view bytes) override {
        return input_.valid() && writeAll(input_, bytes);
    }
    Read read(std::string& into) override {
        return takeFrom(output_, into);
    }
    void wait(std::chrono::milliseconds most) const override {
        const auto until = std::chrono::steady_clock::now() + most;
        DWORD available = 0;
        while (PeekNamedPipe(output_.get(), nullptr, 0, nullptr, &available, nullptr) != 0 &&
               available == 0 && std::chrono::steady_clock::now() < until) {
            std::this_thread::sleep_for(step);
        }
    }
    [[nodiscard]] std::optional<int> finish(std::chrono::milliseconds most) override {
        input_.close();
        return WaitForSingleObject(started_.process.get(), static_cast<DWORD>(most.count())) ==
                       WAIT_OBJECT_0
                   ? exitCodeOf(started_.process.get())
                   : std::nullopt;
    }

  private:
    Handle input_;
    Handle output_;
    Started started_;
};

} // namespace

ProcessId ownProcessId() noexcept {
    return static_cast<ProcessId>(GetCurrentProcessId());
}

bool child::namesFile(const std::string& program) {
    return program.find_first_of("/\\:") != std::string::npos;
}

std::optional<fs::path> child::executableAt(const fs::path& candidate) {
    std::error_code ec;
    for (const std::wstring_view extension : runnableExtensions) {
        if (candidate.extension().wstring() == extension && fs::is_regular_file(candidate, ec)) {
            return candidate;
        }
    }
    for (const std::wstring_view extension : runnableExtensions) {
        fs::path named = candidate;
        named += extension;
        if (fs::is_regular_file(named, ec)) {
            return named;
        }
    }
    return std::nullopt;
}

std::optional<int> child::run(const std::string& program, const std::vector<std::string>& args,
                              std::chrono::milliseconds timeout) {
    const Handle input{openNull(GENERIC_READ)};
    const Handle output{openNull(GENERIC_WRITE)};
    Started started;
    if (!startChild(program, args,
                    {.input = input.get(), .output = output.get(), .errors = output.get()},
                    started)) {
        return std::nullopt;
    }
    if (WaitForSingleObject(started.process.get(), static_cast<DWORD>(timeout.count())) !=
        WAIT_OBJECT_0) {
        lucent::error("launch", "{} did not finish in time; killing it", program);
        TerminateJobObject(started.job.get(), 1);
        WaitForSingleObject(started.process.get(), INFINITE);
        return std::nullopt;
    }
    return exitCodeOf(started.process.get());
}

std::optional<int> child::stream(const std::string& program, const std::vector<std::string>& args,
                                 const std::function<void(std::string_view)>& onLine,
                                 const std::stop_token& stop, CaptureErrors errors,
                                 std::string_view input,
                                 const std::function<void(std::string_view)>& onErrorLine,
                                 const std::filesystem::path& dir,
                                 const std::vector<std::string>& added) {
    Handle reader;
    Handle writer;
    Handle inReader;
    Handle inWriter;
    Handle errorReader;
    Handle errorWriter;
    const bool apart = errors == CaptureErrors::Apart;
    if (!makePipe(reader, writer) ||
        (!input.empty() && !makePipe(inReader, inWriter, ChildEnd::Read)) ||
        (apart && !makePipe(errorReader, errorWriter))) {
        lucent::warn("launch", "cannot make a pipe for {}: error {}", program, lastError());
        return std::nullopt;
    }
    if (input.empty()) {
        inReader.reset(openNull(GENERIC_READ));
    }
    Handle discarded;
    if (errors == CaptureErrors::Discarded) {
        discarded.reset(openNull(GENERIC_WRITE));
    }
    Started started;
    const HANDLE errorsTo = errors == CaptureErrors::Merged ? writer.get()
                            : apart                         ? errorWriter.get()
                                                            : discarded.get();
    if (!startChild(program, args,
                    {.input = inReader.get(), .output = writer.get(), .errors = errorsTo}, started,
                    dir, added)) {
        return std::nullopt;
    }
    writer.close();
    errorWriter.close();
    inReader.close();
    // Fed apart from the reads, so a child that writes before it reads cannot stall both.
    std::jthread feeder;
    if (!input.empty()) {
        feeder = std::jthread{[&inWriter, input] {
            writeAll(inWriter, input);
            inWriter.close();
        }};
    }

    // stdout, then stderr when it is kept apart; both read as they come, so neither fills up.
    std::array<LineSplit, 2> splits{
        LineSplit{.reader = &reader, .onLine = &onLine, .open = true},
        LineSplit{.reader = &errorReader, .onLine = &onErrorLine, .open = apart}};
    while (std::ranges::any_of(splits, &LineSplit::open)) {
        if (stop.stop_requested()) {
            TerminateJobObject(started.job.get(), 1);
            WaitForSingleObject(started.process.get(), INFINITE);
            return std::nullopt;
        }
        bool read = false;
        for (LineSplit& split : splits) {
            read = (split.open && split.read()) || read;
        }
        if (!read) {
            std::this_thread::sleep_for(step);
        }
    }
    for (LineSplit& split : splits) {
        split.finish();
    }
    WaitForSingleObject(started.process.get(), INFINITE);
    return exitCodeOf(started.process.get());
}

std::unique_ptr<ConversationChild> ConversationChild::start(const std::string& program,
                                                            const std::vector<std::string>& args,
                                                            const fs::path& errors) {
    auto child = std::make_unique<SpokenWith>();
    if (!child->begin(program, args, errors)) {
        return nullptr;
    }
    return child;
}

} // namespace opensu::launch
