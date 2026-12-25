// signed_feed — a JSON file openSU's own repositories publish, signed: a `revision` that goes up
// with every change beside its content. It says what openSU downloads, so only one signed with
// openSU's Ed25519 key counts, and only one newer than what is here is kept. The emulators' release
// sources and the interface themes' catalogue are such feeds; `tools/signed_feed.py` signs them.
#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <utility>

#include "kept_listings.hpp"
#include "result.hpp"

namespace opensu::net {

/// An Ed25519 public key.
using FeedKey = std::array<std::uint8_t, 32>;

/// The key openSU's feeds are signed with; `tools/signed_feed.py` reads the other half.
inline constexpr FeedKey feedKey{0x10, 0x60, 0x5f, 0x31, 0x01, 0x00, 0xd7, 0x64, 0x10, 0x7e, 0xd3,
                                 0x85, 0x5e, 0x86, 0xc2, 0x31, 0x7f, 0xba, 0x78, 0x9a, 0xac, 0xfb,
                                 0x9d, 0x37, 0xab, 0xb7, 0xca, 0xa3, 0xd3, 0x67, 0xa7, 0x4f};

/// The key `hex` writes; nothing when it is not one.
[[nodiscard]] std::optional<FeedKey> feedKeyOf(std::string_view hex);

/// A feed's signature is at its address, and beside its kept file, with this after the name.
inline constexpr std::string_view signatureSuffix = ".sig";

/// Whether `signature`, base64, is `key`'s over `text`.
[[nodiscard]] bool signedWith(const FeedKey& key, std::string_view text,
                              std::string_view signature);

struct FeedText {
    /// Goes up with every change; 0 for none.
    std::uint64_t revision{0};
    /// The file's text.
    std::string text;
};

class SignedFeed {
  public:
    struct Source {
        /// What it is, for a message ("release sources").
        std::string name;
        /// The key its content stands under, beside `revision`: an object or a list. A feed signed
        /// for another purpose has another.
        std::string content;
        std::string address;
        /// Where a newer one is kept, its signature beside it.
        std::filesystem::path file;
    };

    explicit SignedFeed(Source source, const FeedKey& key = feedKey)
        : source_{std::move(source)}, key_{key} {
    }

    /// `text` as this feed's; nothing when it is not one.
    [[nodiscard]] std::optional<FeedText> read(std::string text) const;
    /// The kept one, when its signature holds.
    [[nodiscard]] std::optional<FeedText> kept() const;
    /// Reads the feed; true when it is signed and newer than `inUse`, and is kept now.
    [[nodiscard]] Result<bool> fetch(const std::stop_token& stop, const KeptListings& listings,
                                     std::uint64_t inUse) const;

  private:
    [[nodiscard]] std::filesystem::path signatureFile() const;

    Source source_;
    FeedKey key_;
};

} // namespace opensu::net
