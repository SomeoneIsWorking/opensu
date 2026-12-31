// mod_sites — the mod sites a program can list and download from without an account: what to ask
// each for, and its answers read into one shape. Nothing here goes to the network.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::port {

/// One file of a mod's page.
struct SiteFile {
    /// Tells it from the mod's other and earlier files.
    std::string id{};
    /// What the file is called once downloaded.
    std::string name{};
    std::string version{};
    /// What its maker says it is.
    std::string about{};
    std::string url{};
    std::uint64_t size{0};

    bool operator==(const SiteFile&) const = default;
};

struct SiteMod {
    /// As the site knows it.
    std::string id{};
    std::string name{};
    std::string author{};
    std::string version{};
    std::string description{};
    std::string picture{};
    /// Downloads, or likes where the site lists none.
    std::uint64_t count{0};
    std::vector<SiteFile> files{};
    /// The mods it needs.
    std::vector<SiteMod> needs{};

    bool operator==(const SiteMod&) const = default;
};

struct SitePage {
    std::uint64_t total{0};
    std::vector<SiteMod> mods{};

    bool operator==(const SitePage&) const = default;
};

struct SiteSearch {
    /// Empty for every mod.
    std::string text{};
    /// Of the site's `orders`.
    std::size_t order{0};
    /// From 1.
    std::uint32_t page{1};

    bool operator==(const SiteSearch&) const = default;
};

/// Readers throw `Broken` (messages.hpp) for an answer that is none of the site's.
class ModSite {
  public:
    ModSite() = default;
    virtual ~ModSite() = default;
    ModSite(const ModSite&) = delete;
    ModSite& operator=(const ModSite&) = delete;

    [[nodiscard]] virtual std::string_view name() const noexcept = 0;
    /// What `SiteMod::count` counts, one of it: "download".
    [[nodiscard]] virtual std::string_view counts() const noexcept = 0;
    [[nodiscard]] virtual std::uint32_t pageSize() const noexcept = 0;
    /// The fewest bytes of text the site searches for.
    [[nodiscard]] virtual std::size_t leastText() const noexcept = 0;
    /// The orders its list comes in; a search by words may have only the site's own.
    [[nodiscard]] virtual std::vector<std::string> orders(const SiteSearch& search) const = 0;

    [[nodiscard]] virtual std::string listUrl(const std::string& game,
                                              const SiteSearch& search) const = 0;
    /// Without the mods the site marks as unfit for all ages, withdrawn or replaced.
    [[nodiscard]] virtual SitePage readList(std::string_view answer) const = 0;
    [[nodiscard]] virtual std::string modUrl(const std::string& game,
                                             const std::string& id) const = 0;
    /// With its files and what it needs.
    [[nodiscard]] virtual SiteMod readMod(std::string_view answer) const = 0;
    /// Why `url` is no address of the site's own, or empty when it is.
    [[nodiscard]] virtual std::string refusal(std::string_view url) const = 0;
};

/// The site a game's description calls `site`; null for one openSU does not know.
[[nodiscard]] const ModSite* modSite(std::string_view site);

} // namespace opensu::port
