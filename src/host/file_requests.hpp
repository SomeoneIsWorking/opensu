// file_requests — the files and folders programs ask the player for. In openSU's own session
// openSU is what the desktop portal asks (`org.freedesktop.impl.portal.FileChooser` on the session
// bus), so a game's request comes here, waits for the player and gets their choice. Linux only; the
// requests themselves are plain values, so the picker's side is tested without a bus.
#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "launch/process_id.hpp"

namespace opensu::host {

/// What one program asks.
struct FileRequest {
    enum class Kind : std::uint8_t {
        /// Files that exist.
        Open,
        /// Folders.
        Folder,
        /// A name to save under.
        Save,
        /// A folder to save `names` in.
        SaveInto,
    };
    /// A choice of which files show: "Pictures".
    struct Filter {
        std::string name;
        std::function<bool(const std::filesystem::path&)> accepts;
    };

    std::uint64_t id{};
    Kind kind{Kind::Open};
    /// The program's title for the picker; empty when it gave none.
    std::string title{};
    /// Several files or folders may be chosen.
    bool several{false};
    /// Where it asks to start; empty when it did not say.
    std::filesystem::path folder{};
    /// The name it proposes to save under.
    std::string name{};
    /// The files `SaveInto` saves.
    std::vector<std::string> names{};
    std::vector<Filter> filters{};
    /// The filter it starts on.
    std::size_t filter{};
    /// The process that asks; 0 when it cannot be told.
    launch::ProcessId process{};
};

/// The player's answer: the files or folders, and the filter it was left on.
struct FileChoice {
    std::vector<std::filesystem::path> paths;
    std::size_t filter{};
};

class FileRequests {
  public:
    FileRequests() = default;
    FileRequests(const FileRequests&) = delete;
    FileRequests& operator=(const FileRequests&) = delete;
    FileRequests(FileRequests&&) = delete;
    FileRequests& operator=(FileRequests&&) = delete;
    virtual ~FileRequests() = default;

    /// The "NAME=value"s a program is started with so that its toolkit asks here too: SDL does by
    /// itself, GTK and Qt draw a dialog of their own unless told.
    [[nodiscard]] virtual std::vector<std::string> environment() const = 0;
    /// Takes what came since the last call: new requests, and those whose program withdrew them or
    /// ended, which leave `pending`. Each turn of the loop. Never blocks.
    virtual void service() = 0;
    /// The requests waiting for an answer, oldest first.
    [[nodiscard]] virtual const std::vector<FileRequest>& pending() const = 0;
    /// Answers request `id` with `choice`; nothing when it no longer waits.
    virtual void choose(std::uint64_t id, const FileChoice& choice) = 0;
    /// Tells request `id`'s program the player cancelled.
    virtual void cancel(std::uint64_t id) = 0;
};

/// The portal's file chooser on the session bus at `bus`; null, with the reason logged, when it
/// cannot be served there. `dataDirs` are the XDG data folders, for what a file type's name means.
[[nodiscard]] std::unique_ptr<FileRequests>
serveFileRequests(const std::string& bus, const std::vector<std::filesystem::path>& dataDirs);

} // namespace opensu::host
