// emulator_sources — where the emulators' releases are (`assets/emulator_sources.json`: a revision
// and, by catalog id, each one's `"release"`), and its feed: the same file as openSU's repository
// publishes it now, so a project that moved is followed without an openSU release. The file says
// which programs are downloaded and run, so only one signed with openSU's Ed25519 key counts, and
// only one newer than what is here: `newest` is the shipped file or the kept one, whichever has
// the higher revision, and `fetch` keeps a newer one.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>

#include "net/kept_listings.hpp"
#include "net/result.hpp"

namespace opensu::library::roms {

/// An Ed25519 public key.
using SourceKey = std::array<std::uint8_t, 32>;

/// The key openSU's sources are signed with; `tools.emulator_sources` holds the other half.
inline constexpr SourceKey sourceKey{
    0x10, 0x60, 0x5f, 0x31, 0x01, 0x00, 0xd7, 0x64, 0x10, 0x7e, 0xd3, 0x85, 0x5e, 0x86, 0xc2, 0x31,
    0x7f, 0xba, 0x78, 0x9a, 0xac, 0xfb, 0x9d, 0x37, 0xab, 0xb7, 0xca, 0xa3, 0xd3, 0x67, 0xa7, 0x4f};

/// Where the feed is, its signature at the same address with `signatureSuffix`.
inline constexpr std::string_view sourceFeed =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu/main/assets/emulator_sources.json";
inline constexpr std::string_view signatureSuffix = ".sig";
/// The file's name in the assets folder and where the newer one is kept.
inline constexpr std::string_view sourcesFile = "emulator_sources.json";

struct EmulatorSources {
    /// Goes up with every change; 0 for none.
    std::uint64_t revision{0};
    /// The file's text.
    std::string text;
};

/// Whether `signature`, base64, is `key`'s over `text`.
[[nodiscard]] bool signedWith(const SourceKey& key, std::string_view text,
                              std::string_view signature);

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

    explicit SourceFeed(Places places, const SourceKey& key = sourceKey)
        : places_{std::move(places)}, key_{key} {
    }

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
    Places places_;
    SourceKey key_;
};

} // namespace opensu::library::roms
