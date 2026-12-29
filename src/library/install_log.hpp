// install_log — what GOG's downloader, gogdl, logs while it installs.
// It logs `[<logger>] <LEVEL>: <message>`.
#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "transfer.hpp"

namespace opensu::library::install_log {

/// How far an install has got, 0 to 1, from one `= Progress: 12.34 505/4096, ...` line; nothing
/// for any other line.
[[nodiscard]] std::optional<double> progress(std::string_view line);

/// An install's progress put together from the lines it is logged in: the share, the bytes and the
/// time left on `= Progress:`, the rate on `+ Download`.
class Meter {
  public:
    /// The progress with what `line` adds; nothing for a line that adds none, or before the share
    /// is known.
    [[nodiscard]] std::optional<InstallProgress> read(std::string_view line);

  private:
    InstallProgress progress_;
    bool measured_{false};
};

/// The message of an ERROR or CRITICAL log line; nothing for any other line.
[[nodiscard]] std::optional<std::string> loggedError(std::string_view line);

/// `line` without trailing spaces and carriage returns.
[[nodiscard]] std::string_view trimmed(std::string_view line);

} // namespace opensu::library::install_log
