// tls_link — a TLS connection to a TV carrying messages after their lengths. Both sides show
// self-signed certificates: the TV knows this side by the one it was paired with, and this side
// keeps the TV's fingerprint (`peer`).
#pragma once

#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

struct ssl_st;
struct ssl_ctx_st;

namespace opensu::tv {

/// This side's key and its self-signed certificate, as PEM.
struct Identity {
    std::string key;
    std::string certificate;

    bool operator==(const Identity&) const = default;
};

/// A fresh one; throws `std::runtime_error` when libcrypto cannot make it.
[[nodiscard]] Identity makeIdentity();

/// An RSA key's modulus and exponent, one after the other, big-endian.
using KeyNumbers = std::string;

class TlsLink {
  public:
    /// Connects to `address` within `timeout`; null with `error` when it cannot.
    [[nodiscard]] static std::unique_ptr<TlsLink>
    connect(const std::string& address, std::uint16_t port, const Identity& identity,
            std::chrono::milliseconds timeout, std::string& error);
    TlsLink(const TlsLink&) = delete;
    TlsLink& operator=(const TlsLink&) = delete;
    TlsLink(TlsLink&&) = delete;
    TlsLink& operator=(TlsLink&&) = delete;
    ~TlsLink();

    /// Sends `message` after its length; whether it went.
    [[nodiscard]] bool send(std::string_view message);
    /// The next message within `timeout`; nothing when none came, or the link `closed`.
    [[nodiscard]] std::optional<std::string> receive(std::chrono::milliseconds timeout);
    [[nodiscard]] bool closed() const noexcept {
        return closed_;
    }

    /// The SHA-256 of the TV's certificate.
    [[nodiscard]] std::string peer() const;
    [[nodiscard]] KeyNumbers peerNumbers() const;
    [[nodiscard]] KeyNumbers ownNumbers() const;

  private:
    using Clock = std::chrono::steady_clock;
    struct Free {
        void operator()(ssl_st* link) const noexcept;
        void operator()(ssl_ctx_st* context) const noexcept;
    };

    TlsLink(int socket, std::unique_ptr<ssl_ctx_st, Free> context,
            std::unique_ptr<ssl_st, Free> link) noexcept;

    /// Waits until the call that returned `result` can go on; false once `deadline` passes or the
    /// link fails.
    [[nodiscard]] bool waitFor(int result, Clock::time_point deadline);

    int socket_;
    std::unique_ptr<ssl_ctx_st, Free> context_;
    std::unique_ptr<ssl_st, Free> link_;
    std::string arrived_;
    bool closed_{false};
};

} // namespace opensu::tv
