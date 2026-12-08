// flatpak_watch — notices a Flatpak installed or removed while Painted Wall runs: Flatpak adds or
// drops an app's `.desktop` link in an export's `applications` folder, which changes the folder's
// modification time. Read at most every `period`, so the shell's loop pays two `stat`s a period.
#pragma once

#include <chrono>
#include <filesystem>
#include <optional>
#include <vector>

namespace paintedwall::library {

class FlatpakWatch {
  public:
    static constexpr std::chrono::seconds period{2};

    /// Watches the `applications` folder of each of `exports` (`folder::flatpakExports`), as they
    /// stand now.
    explicit FlatpakWatch(std::vector<std::filesystem::path> exports);

    /// Whether an `applications` folder changed, appeared or went since the last time it said so;
    /// false until `period` has passed since it last looked.
    [[nodiscard]] bool changed(std::chrono::steady_clock::time_point now);

  private:
    using Stamp = std::optional<std::filesystem::file_time_type>;
    [[nodiscard]] std::vector<Stamp> stamps() const;

    std::vector<std::filesystem::path> folders_;
    std::vector<Stamp> seen_;
    std::chrono::steady_clock::time_point lookedAt_{};
};

} // namespace paintedwall::library
