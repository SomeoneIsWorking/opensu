// installed_themes — the theme folders openSU put among the player's own, told apart by the mark it
// leaves in each (`.catalogue.json`: the theme's id, version and files with their checksums). A
// folder without that mark, or whose files are not the ones the mark names, is the player's: it is
// never replaced or removed. A theme is put together in a hidden folder beside its place and moved
// there whole, so a failure at any point leaves the one that was there.
#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <stop_token>
#include <string>
#include <string_view>
#include <vector>

#include "net/result.hpp"
#include "net/web_client.hpp"
#include "theme_catalogue.hpp"

namespace opensu::theme {

class InstalledThemes {
  public:
    enum class Owner : std::uint8_t {
        /// There is no such folder.
        Nobody,
        Catalogue,
        Player,
    };
    struct Found {
        Owner owner{Owner::Nobody};
        /// What the mark says of a theme of the catalogue's.
        std::string version;
        std::vector<CatalogueFile> files;

        bool operator==(const Found&) const = default;
    };

    /// The player's themes are the folders of `root`.
    explicit InstalledThemes(std::filesystem::path root) : root_{std::move(root)} {
    }

    /// Whose the folder `id` is, its files read and compared with its mark.
    [[nodiscard]] Found find(std::string_view id) const;
    /// The ids of the folders openSU put there.
    [[nodiscard]] std::vector<std::string> fromCatalogue() const;

    /// Downloads `theme` from `repository`, checks every file and the theme as a whole, and puts
    /// it in its place. `progress` is told of its bytes and cancels by returning false.
    [[nodiscard]] net::Result<bool> install(const std::stop_token& stop, const net::WebClient& web,
                                            std::string_view repository,
                                            const CatalogueTheme& theme,
                                            const net::WebClient::Progress& progress) const;
    /// Removes the folder `id`; why not, else empty.
    [[nodiscard]] std::string remove(std::string_view id) const;

    /// Clears what a run that was killed left: a theme half put together goes, one moved aside
    /// whose place stayed empty comes back.
    void settle() const;

  private:
    [[nodiscard]] net::Result<bool> download(const std::stop_token& stop, const net::WebClient& web,
                                             std::string_view repository,
                                             const CatalogueTheme& theme,
                                             const std::filesystem::path& folder,
                                             const net::WebClient::Progress& progress) const;
    /// Moves the whole theme in `ready` to the place of `id`; why not, else empty.
    [[nodiscard]] std::string place(const std::filesystem::path& ready, std::string_view id) const;
    [[nodiscard]] std::filesystem::path beside(std::string_view prefix, std::string_view id) const;

    std::filesystem::path root_;
};

/// Whether `theme` has other files than the ones `found` holds.
[[nodiscard]] bool newerThan(const CatalogueTheme& theme, const InstalledThemes::Found& found);

} // namespace opensu::theme
