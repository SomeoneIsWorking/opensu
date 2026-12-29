// installed_folders — the folders of a catalogue's entries openSU put among the player's own
// (themes, plugins), told apart by the mark it leaves in each (`.catalogue.json`: the entry's id,
// version and files with their checksums). A folder without that mark, or whose files are not the
// ones the mark names, is the player's: it is never replaced or removed. An entry is put together
// in a hidden folder beside its place and moved there whole, so a failure at any point leaves the
// one that was there.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "entry.hpp"
#include "net/result.hpp"
#include "net/web_client.hpp"

namespace opensu::catalogue {

class InstalledFolders {
  public:
    enum class Owner : std::uint8_t {
        /// There is no such folder.
        Nobody,
        Catalogue,
        Player,
    };
    /// Looks at the whole entry `id` in `folder` before it is put in its place; why it is refused,
    /// else empty.
    using Check =
        std::function<std::string(const std::filesystem::path& folder, const std::string& id)>;
    struct Found {
        Owner owner{Owner::Nobody};
        /// What the mark says of one of the catalogue's.
        std::string version;
        std::vector<File> files;

        bool operator==(const Found&) const = default;
    };

    /// The player's are the folders of `root`.
    explicit InstalledFolders(std::filesystem::path root, Check check)
        : root_{std::move(root)}, check_{std::move(check)} {
    }

    /// Whose the folder `id` is, its files read and compared with its mark.
    [[nodiscard]] Found find(std::string_view id) const;
    /// The ids of the folders openSU put there.
    [[nodiscard]] std::vector<std::string> fromCatalogue() const;

    /// Downloads `entry` from `repository`, checks every file and the whole, and puts
    /// it in its place. `progress` is told of its bytes and cancels by returning false.
    [[nodiscard]] net::Result<bool> install(const std::stop_token& stop, const net::WebClient& web,
                                            std::string_view repository, const Entry& entry,
                                            const net::WebClient::Progress& progress) const;
    /// Removes the folder `id`; why not, else empty.
    [[nodiscard]] std::string remove(std::string_view id) const;

    /// Clears what a run that was killed left: one half put together goes, one moved aside
    /// whose place stayed empty comes back.
    void settle() const;

  private:
    [[nodiscard]] net::Result<bool> download(const std::stop_token& stop, const net::WebClient& web,
                                             std::string_view repository, const Entry& entry,
                                             const std::filesystem::path& folder,
                                             const net::WebClient::Progress& progress) const;
    /// Moves the whole entry in `ready` to the place of `id`; why not, else empty.
    [[nodiscard]] std::string place(const std::filesystem::path& ready, std::string_view id) const;
    [[nodiscard]] std::filesystem::path beside(std::string_view prefix, std::string_view id) const;

    std::filesystem::path root_;
    Check check_;
};

/// Whether `entry` has other files than the ones `found` holds.
[[nodiscard]] bool newerThan(const Entry& entry, const InstalledFolders::Found& found);

} // namespace opensu::catalogue
