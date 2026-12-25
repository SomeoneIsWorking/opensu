// emulator_release — an emulator's latest official AppImage: read from its release API (GitHub's
// or Forgejo's release JSON), downloaded from the project's own host, checked against the
// release's SHA-256 when it publishes one, taken out of the zip when the release ships it in one
// (`ReleaseSource::member`), and handed to `DownloadedEmulators` to switch to. A core
// published as a release (`EmulatorEntry::release` of a built-in one) is fetched the same way.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "downloaded_emulators.hpp"
#include "emulator_catalog.hpp"
#include "net/kept_listings.hpp"
#include "net/web_client.hpp"
#include "release_index.hpp"

namespace opensu::library::roms {

/// The asset of a release that the catalog downloads.
struct ReleaseAsset {
    /// The release's tag, with its date when the tag is a rolling name ("latest").
    std::string version;
    std::string assetId;
    std::string name;
    std::string url;
    /// The size the release states; 0 when it states none.
    std::uint64_t size{0};
    /// The SHA-256 the release publishes, lower-case hex; empty when it publishes none.
    std::string sha256;
    /// When the release was published, as `2026-12-25T19:02:44Z`; empty when it does not say.
    std::string published;

    bool operator==(const ReleaseAsset&) const = default;
};

/// The asset of `source` in the release JSON `body`, to be checked against the SHA-256 `source`
/// pins when it pins one. Nothing, with `error`, when no asset matches, two do, its URL is not on
/// the project's own host, or the release publishes another SHA-256 than the pin.
[[nodiscard]] std::optional<ReleaseAsset>
releaseAssetOf(std::string_view body, const ReleaseSource& source, std::string& error);

class EmulatorRelease {
  public:
    /// Listings kept under `<cacheDir>/release-listings`; an empty `cacheDir` keeps none. `index`
    /// is where the release index is.
    EmulatorRelease(const net::WebClient& web, const std::filesystem::path& cacheDir,
                    std::string index = std::string{releaseIndexAddress});

    /// The listings, for others that change as rarely.
    [[nodiscard]] const net::KeptListings& listings() const noexcept {
        return listings_;
    }

    /// The latest release's asset for `source`: a GitHub project's from the release index, or from
    /// the project's API when the index does not answer.
    [[nodiscard]] net::Result<ReleaseAsset> latest(const std::stop_token& stop,
                                                   const ReleaseSource& source) const;

    /// Downloads `asset` to `file` and checks its size and SHA-256 against the release's, returning
    /// the SHA-256 it has. Unless it succeeds, a stop or cancel included, `file` is removed. Every
    /// hop `refusal` refuses fails it.
    [[nodiscard]] net::Result<std::string> fetch(const std::stop_token& stop,
                                                 const ReleaseAsset& asset,
                                                 const std::filesystem::path& file,
                                                 const net::WebClient::Progress& progress,
                                                 const net::WebClient::Refusal& refusal = {}) const;

    /// Downloads `asset` of `entry` beside the version in use, verifies it, takes the AppImage out
    /// of it when `entry`'s release names a zip member, makes it executable and switches to it. The
    /// record's size and SHA-256 are the download's. Unless it succeeds, a stop or cancel included,
    /// the partial file is removed and the version in use stays.
    [[nodiscard]] net::Result<DownloadedEmulator>
    install(const std::stop_token& stop, const EmulatorEntry& entry, const ReleaseAsset& asset,
            const DownloadedEmulators& store, const net::WebClient::Progress& progress) const;

  private:
    const net::WebClient& web_;
    net::KeptListings listings_;
    std::string index_;
};

} // namespace opensu::library::roms
