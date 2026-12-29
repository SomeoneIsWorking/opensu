// theme_catalogue — the interface themes the themes' own repository offers, as its signed index
// (`net::SignedFeed`, content `themes`) lists them. Everything a theme is made of is addressed by
// the commit it was listed at, so what is downloaded cannot change under its checksums:
// `<repository>/<commit>/themes/<id>/<file>`. A theme whose entry is not whole, or names a file
// outside its folder, is left out.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "config/interface_style.hpp"

namespace opensu::theme {

/// The repository's files, its index at `/main/index.json` under it.
inline constexpr std::string_view themesRepository =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu-themes";
inline constexpr std::string_view themesIndex = "/main/index.json";

/// The most files a theme may have, and bytes they may come to.
inline constexpr std::size_t themeFilesMost = 64;
inline constexpr std::uint64_t themeBytesMost = std::uint64_t{48} << 20U;

struct CatalogueFile {
    /// Inside the theme's folder, `/`-separated.
    std::string path;
    std::uint64_t size{0};
    /// Lower-case hex.
    std::string sha256;

    bool operator==(const CatalogueFile&) const = default;
};

struct CatalogueTheme {
    /// Its folder's name.
    std::string id;
    std::string name;
    std::string author;
    std::string licence;
    std::string note;
    std::string version;
    /// The interface styles it works in; empty where the index does not say.
    std::vector<config::InterfaceStyle> styles{};
    /// The commit its files are read at.
    std::string commit;
    /// Its picture's path inside its folder; not one of `files`.
    std::string preview;
    std::vector<CatalogueFile> files;

    [[nodiscard]] std::uint64_t size() const noexcept;
    /// Where `path` of its folder is, under the repository at `repository`.
    [[nodiscard]] std::string addressOf(std::string_view repository, std::string_view path) const;

    bool operator==(const CatalogueTheme&) const = default;
};

/// The themes of the index `text`, in its order; the reason for each left out is logged.
[[nodiscard]] std::vector<CatalogueTheme> catalogueOf(std::string_view text);

} // namespace opensu::theme
