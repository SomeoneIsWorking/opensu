// launch — short-lived plain children and executable lookup.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::launch {

/// The executable `program` names, directly or in one of `path`; empty when there is none.
[[nodiscard]] std::filesystem::path
resolveExecutable(const std::string& program, const std::vector<std::filesystem::path>& path);

/// `program` as the player is told it: its file name, never the folder it is in.
[[nodiscard]] std::string programName(const std::string& program);

/// Runs `program` with its output discarded and waits for it, at most `timeout`; a
/// child still running then is killed and reaped. Returns the exit status (128 plus
/// the signal when it was killed by one), or nothing when it could not be run or
/// timed out.
[[nodiscard]] std::optional<int> runCommand(const std::string& program,
                                            const std::vector<std::string>& args,
                                            std::chrono::milliseconds timeout);

/// Runs `program` with stdout and stderr merged, handing each complete line to `onLine` as it
/// arrives, until the child exits. Its stdin reads `input` and then ends; with none it is closed.
/// When `stop` is requested the child and its processes are ended. Returns the exit status (128
/// plus the signal when it was killed by one), or nothing when it could not be run or was stopped.
[[nodiscard]] std::optional<int> runStreaming(const std::string& program,
                                              const std::vector<std::string>& args,
                                              const std::function<void(std::string_view)>& onLine,
                                              const std::stop_token& stop,
                                              std::string_view input = {});

/// The status and stdout of a finished command, and its stderr when kept apart.
struct Captured {
    int status{};
    std::string output;
    std::string errors{};
};

/// Where a captured child's stderr goes: nowhere, into the output, or into `Captured::errors`.
enum class CaptureErrors : std::uint8_t { Discarded, Merged, Apart };

/// Runs `program` with stdin closed, collecting stdout until it exits; stderr is discarded, merged
/// into the output with `Merged`, or kept in `errors` with `Apart`. It runs in `dir`, else in this
/// process's working directory. Returns nothing when it could not be run.
[[nodiscard]] std::optional<Captured> runCaptured(const std::string& program,
                                                  const std::vector<std::string>& args,
                                                  CaptureErrors errors = CaptureErrors::Discarded,
                                                  const std::filesystem::path& dir = {});

} // namespace opensu::launch
