// entry — what one of openSU's own repositories offers to download, as its signed index
// (`net::SignedFeed`) lists it: an interface theme or a program plugin, each a folder of files with
// their sizes and checksums. A file is addressed by the commit it was listed at, so what is
// downloaded cannot change under its checksum. An entry that is not whole, or names a file outside
// its folder, is left out.
#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::catalogue {

struct File {
    /// Inside the entry's folder, `/`-separated.
    std::string path;
    std::uint64_t size{0};
    /// Lower-case hex.
    std::string sha256;

    bool operator==(const File&) const = default;
};

struct Entry {
    /// Its folder's name.
    std::string id;
    std::string name;
    std::string author;
    std::string licence;
    std::string note;
    std::string version;
    /// The keys of the interface styles a theme says it works in.
    std::vector<std::string> styles{};
    /// The folder its files are read in, under the repository: "<commit>/themes/<id>".
    std::string folder;
    /// Its picture's path inside its folder; not one of `files`.
    std::string preview;
    std::vector<File> files;

    [[nodiscard]] std::uint64_t size() const noexcept;
    /// Where `path` of its folder is, under the repository at `repository`.
    [[nodiscard]] std::string addressOf(std::string_view repository, std::string_view path) const;

    bool operator==(const Entry&) const = default;
};

/// One repository's kind of entries.
struct Kind {
    /// The name its entries stand under in the index, and the folder they are in: "themes".
    std::string_view content;
    /// What one is called in the log.
    std::string_view name;
    /// The file each has to have.
    std::string_view manifest;
    /// The most files one may have, and bytes they may come to.
    std::size_t filesMost;
    std::uint64_t bytesMost;
    /// The names of the systems this one is, the closest first, when an entry has other files for
    /// each (`builds`, and a folder of that name in its own); empty when all share them.
    std::vector<std::string> systems{};
};

/// The entries of the index `text`, in its order; the reason for each left out is logged. One
/// without files for this system is left out in silence.
[[nodiscard]] std::vector<Entry> entriesOf(std::string_view text, const Kind& kind);

} // namespace opensu::catalogue
