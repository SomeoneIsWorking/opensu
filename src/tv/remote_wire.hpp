// remote_wire — the messages of the Android TV remote service, version 2: protocol buffers, each
// after its length. Pairing (port 6467) agrees on a six-digit code; the remote (port 6466) opens
// with what each side can do, then carries key presses and pings.
#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace opensu::tv::wire {

/// A protocol buffers message being written.
class Writer {
  public:
    Writer& number(std::uint32_t field, std::uint64_t value);
    Writer& bytes(std::uint32_t field, std::string_view value);
    Writer& message(std::uint32_t field, const Writer& value) {
        return bytes(field, value.text_);
    }
    [[nodiscard]] const std::string& text() const noexcept {
        return text_;
    }

  private:
    std::string text_;
};

/// `value` as a varint, which every message's length is sent as.
[[nodiscard]] std::string varint(std::uint64_t value);
/// The varint `text` starts with, taken off it; nothing while it is not whole.
[[nodiscard]] std::optional<std::uint64_t> takeVarint(std::string_view& text);

/// Field `field` of `message`: its number, or its bytes; nothing when it is not there or damaged.
[[nodiscard]] std::optional<std::uint64_t> numberOf(std::string_view message, std::uint32_t field);
[[nodiscard]] std::optional<std::string_view> bytesOf(std::string_view message,
                                                      std::uint32_t field);

/// The fields of a pairing message.
namespace pairing {
inline constexpr std::uint32_t version = 1;
inline constexpr std::uint32_t status = 2;
inline constexpr std::uint32_t request = 10;
inline constexpr std::uint32_t requestAck = 11;
inline constexpr std::uint32_t options = 20;
inline constexpr std::uint32_t configuration = 30;
inline constexpr std::uint32_t configurationAck = 31;
inline constexpr std::uint32_t secret = 40;
inline constexpr std::uint32_t secretAck = 41;

inline constexpr std::uint64_t statusOk = 200;
inline constexpr std::uint64_t statusBadSecret = 402;
} // namespace pairing

/// The fields of a remote message.
namespace remote {
inline constexpr std::uint32_t configure = 1;
inline constexpr std::uint32_t setActive = 2;
inline constexpr std::uint32_t pingRequest = 8;
inline constexpr std::uint32_t pingResponse = 9;
inline constexpr std::uint32_t keyInject = 10;
inline constexpr std::uint32_t start = 40;
} // namespace remote

/// Pairing's messages from this side.
[[nodiscard]] std::string pairingRequest(std::string_view clientName);
[[nodiscard]] std::string pairingOptions();
[[nodiscard]] std::string pairingConfiguration();
[[nodiscard]] std::string pairingSecret(std::string_view secret);

/// The remote's from this side; `features` is what both can do.
[[nodiscard]] std::string remoteConfigure(std::uint64_t features, std::string_view model);
[[nodiscard]] std::string remoteSetActive(std::uint64_t features);
[[nodiscard]] std::string remotePong(std::uint64_t value);
/// A short press of the Android key `key`.
[[nodiscard]] std::string remoteKey(int key);

} // namespace opensu::tv::wire
