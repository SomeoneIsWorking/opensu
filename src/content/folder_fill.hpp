// folder_fill — a folder brought to the build a store describes: its files in pieces the store
// keeps, each fetched once however many places it fills.
//
// One routine installs, goes on after a stop, updates and repairs: it reads what is in the folder,
// piece by piece, and fetches the pieces that differ. A record of the last run says, once it
// finished, which files are as that build has them, so an update skips those that did not change
// without reading them, and deletes the ones the new build no longer has.
#pragma once

#include <cstddef>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <functional>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::content {

/// The work was stopped; what is in the folder is where the next run goes on.
class Stopped : public std::exception {
  public:
    [[nodiscard]] const char* what() const noexcept override {
        return "stopped";
    }
};

/// A run of bytes as the store keeps it.
struct Piece {
    std::uint64_t packedSize{0};
    std::uint64_t size{0};
};

/// The stretch of a file that comes out of one piece.
struct Part {
    /// Its place in `Build::pieces`.
    std::size_t piece{0};
    /// Where in the piece it begins.
    std::uint64_t from{0};
    std::uint64_t size{0};
};

struct File {
    /// Inside the folder, `/`-separated, and never out of it.
    std::string path;
    /// Tells this content from any other of the file.
    std::string sum;
    /// In order.
    std::vector<Part> parts;
    bool executable{false};

    [[nodiscard]] std::uint64_t size() const noexcept;
};

struct Build {
    std::string id;
    std::vector<Piece> pieces;
    /// Each path once, whatever its case.
    std::vector<File> files;
    /// The empty ones are part of a build too.
    std::vector<std::string> folders;
};

/// Where a build's pieces come from. Asked from several threads at once.
class Store {
  public:
    Store() = default;
    virtual ~Store() = default;
    Store(const Store&) = delete;
    Store& operator=(const Store&) = delete;
    Store(Store&&) = delete;
    Store& operator=(Store&&) = delete;

    /// A piece's bytes unpacked, or why this try brought none.
    struct Arrival {
        std::optional<std::string> bytes;
        std::string reason;
    };
    /// Fetches `piece` on try `attempt`, from 0; `arrived` is told how many of its packed bytes
    /// are in. Throws Stopped, or std::runtime_error when no other try would help.
    [[nodiscard]] virtual Arrival
    fetch(std::size_t piece, int attempt, const std::stop_token& stop,
          const std::function<void(std::uint64_t arrived)>& arrived) const = 0;
    /// Whether `bytes`, of the piece's size, are its own.
    [[nodiscard]] virtual bool isPiece(std::size_t piece, std::string_view bytes) const = 0;
    /// Whether the file at `place`, of the right size, is `file` whole. Asked for one that has
    /// parts of pieces, which nothing else can tell; saying no costs fetching those again.
    [[nodiscard]] virtual bool isFile(const File& file, const std::filesystem::path& place,
                                      const std::stop_token& stop) const;
};

/// How many of the packed bytes there are to fetch are in.
using Report = std::function<void(std::uint64_t done, std::uint64_t total)>;

struct Fill {
    const Store& store;
    const Build& build;
    std::filesystem::path folder;
    /// The record's file.
    std::filesystem::path record;
    /// Pieces fetched at a time, each held in memory.
    std::size_t workers{6};
};

/// Fills `work.folder`; `report` is called from this thread, a few times a second. Throws Stopped
/// once `stop` is requested, or std::runtime_error saying why it cannot.
void fill(const std::stop_token& stop, const Fill& work, const Report& report);

/// Writes `record` for a folder that has `build` from elsewhere: it names the files to delete, and
/// vouches for none of them. Throws std::runtime_error when it cannot be written.
void note(const Build& build, const std::filesystem::path& record);

/// Deletes from `folder` the files `record` lists, that record, and the folders left empty. What
/// else is there, as saves and settings, stays. Throws std::runtime_error for a file that cannot
/// be deleted.
void clear(const std::filesystem::path& folder, const std::filesystem::path& record);

} // namespace opensu::content
