// android_tv — one conversation at a time with an Android TV's remote service: `TvPairing`, which
// has it show a code and proves the player read it, and `TvRemote`, which presses its keys. Both
// block for up to a few seconds, so their owner calls them off the loop.
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <string>

#include "tls_link.hpp"

namespace opensu::tv {

inline constexpr std::uint16_t remotePort = 6466;
inline constexpr std::uint16_t pairingPort = 6467;

/// The Android key codes pressed here.
namespace keys {
inline constexpr int volumeUp = 24;
inline constexpr int volumeDown = 25;
inline constexpr int mute = 164;
inline constexpr int wake = 224;
/// HDMI 1; the next three follow it.
inline constexpr int firstHdmi = 243;
} // namespace keys

/// What the code on the TV proves: SHA-256 over both sides' keys and the code's last four digits.
/// Its first byte is the code's first two digits; empty for a code this pair of keys cannot have.
[[nodiscard]] std::string pairingSecret(const KeyNumbers& own, const KeyNumbers& peer,
                                        const std::string& code);

class TvPairing {
  public:
    /// Has the TV at `address` show its code; null with `error` when it does not.
    [[nodiscard]] static std::unique_ptr<TvPairing> start(const std::string& address,
                                                          std::uint16_t port,
                                                          const Identity& identity,
                                                          std::string& error);
    /// Whether the TV took `code` and keeps this side's certificate; `error` says why not.
    [[nodiscard]] bool finish(const std::string& code, std::string& error);
    /// Whether the TV still waits.
    [[nodiscard]] bool open();

  private:
    explicit TvPairing(std::unique_ptr<TlsLink> link) noexcept : link_{std::move(link)} {
    }

    std::unique_ptr<TlsLink> link_;
};

class TvRemote {
  public:
    /// Connects to the paired TV at `address`. `peer` is its certificate's fingerprint, taken from
    /// it when empty; null with `error` when it is another TV, has forgotten this side or does not
    /// answer.
    [[nodiscard]] static std::unique_ptr<TvRemote> connect(const std::string& address,
                                                           std::uint16_t port,
                                                           const Identity& identity,
                                                           std::string& peer, std::string& error);
    /// Presses `key`; false once the TV is gone.
    [[nodiscard]] bool press(int key);
    /// Answers the TV for up to `wait`; false once it is gone.
    [[nodiscard]] bool serve(std::chrono::milliseconds wait);
    /// Whether the TV is on.
    [[nodiscard]] bool on() const noexcept {
        return on_;
    }

  private:
    explicit TvRemote(std::unique_ptr<TlsLink> link) noexcept : link_{std::move(link)} {
    }

    [[nodiscard]] bool answer(const std::string& message);

    std::unique_ptr<TlsLink> link_;
    std::uint64_t features_{0};
    bool started_{false};
    bool on_{false};
};

} // namespace opensu::tv
