// emulator_sources — where the emulators' releases are (`assets/emulator_sources.json`: a revision
// and, by catalog id, each one's `"release"`), and its feed (`net::SignedFeed`): the same file as
// openSU's repository publishes it now, so a project that moved is followed without an openSU
// release. The shipped file or the kept one counts, whichever has the higher revision.
#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "net/kept_listings.hpp"
#include "net/result.hpp"
#include "net/signed_feed.hpp"

namespace opensu::library::roms {

/// Where the feed is, its signature at the same address with `net::signatureSuffix`.
inline constexpr std::string_view sourceFeed =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu/main/assets/emulator_sources.json";
/// The file's name in the assets folder and where the newer one is kept.
inline constexpr std::string_view sourcesFile = "emulator_sources.json";

/// Revision 0 for none.
using EmulatorSources = net::FeedText;

class SourceFeed {
  public:
    struct Places {
        /// The shipped file.
        std::filesystem::path shipped;
        /// The folder a newer one is kept in with its signature.
        std::filesystem::path kept;
        /// The feed's address; `sourceFeed`, or a test run's stand-in.
        std::string address{sourceFeed};
    };

    explicit SourceFeed(const Places& places, const net::FeedKey& key = net::feedKey);

    /// The shipped sources, taken as they are; revision 0, with the reason logged, when they
    /// cannot be read.
    [[nodiscard]] EmulatorSources shipped() const;
    /// The kept sources when their signature holds and they are newer than the shipped ones.
    [[nodiscard]] std::optional<EmulatorSources> newer() const;
    /// Reads the feed; true when it is signed and newer than `inUse`, and is kept now.
    [[nodiscard]] net::Result<bool> fetch(const std::stop_token& stop,
                                          const net::KeptListings& listings,
                                          std::uint64_t inUse) const;

  private:
    std::filesystem::path shipped_;
    net::SignedFeed feed_;
};

} // namespace opensu::library::roms
