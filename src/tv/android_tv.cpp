#include "android_tv.hpp"

#include <array>
#include <charconv>
#include <optional>
#include <utility>

#include <openssl/sha.h>

#include "remote_wire.hpp"

namespace opensu::tv {
namespace {

using Clock = std::chrono::steady_clock;

constexpr std::chrono::seconds connectWithin{4};
constexpr std::chrono::seconds answerWithin{8};
constexpr std::size_t codeDigits = 6;

/// What this side can do of what a TV offers: pings, keys, power and volume.
constexpr std::uint64_t ownFeatures = 1U | 2U | 32U | 64U;

/// The byte the two hexadecimal digits at `at` of `code` are.
std::optional<unsigned char> byteAt(const std::string& code, std::size_t at) {
    unsigned int value = 0;
    const char* const from = code.data() + at;
    const auto [end, error] = std::from_chars(from, from + 2, value, 16);
    return error == std::errc{} && end == from + 2
               ? std::optional{static_cast<unsigned char>(value)}
               : std::nullopt;
}

/// Reads until a pairing message with `field` comes; its bytes, or why the TV sent none.
struct Reply {
    std::uint64_t status{0};
    std::optional<std::string> body;
};

Reply replyWith(TlsLink& link, std::uint32_t field) {
    const Clock::time_point deadline = Clock::now() + answerWithin;
    while (Clock::now() < deadline) {
        const std::optional<std::string> message =
            link.receive(std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()));
        if (!message) {
            return {};
        }
        const std::uint64_t status = wire::numberOf(*message, wire::pairing::status).value_or(0);
        if (status != wire::pairing::statusOk) {
            return {.status = status, .body = std::nullopt};
        }
        if (const std::optional<std::string_view> body = wire::bytesOf(*message, field)) {
            return {.status = status, .body = std::string{*body}};
        }
    }
    return {};
}

} // namespace

std::string pairingSecret(const KeyNumbers& own, const KeyNumbers& peer, const std::string& code) {
    if (code.size() != codeDigits || own.empty() || peer.empty()) {
        return {};
    }
    const std::optional<unsigned char> check = byteAt(code, 0);
    const std::optional<unsigned char> first = byteAt(code, 2);
    const std::optional<unsigned char> second = byteAt(code, 4);
    if (!check || !first || !second) {
        return {};
    }
    std::string text = own + peer;
    text.push_back(static_cast<char>(*first));
    text.push_back(static_cast<char>(*second));
    std::array<unsigned char, SHA256_DIGEST_LENGTH> digest{};
    SHA256(reinterpret_cast<const unsigned char*>(text.data()), text.size(), digest.data());
    return digest.front() == *check ? std::string{digest.begin(), digest.end()} : std::string{};
}

std::unique_ptr<TvPairing> TvPairing::start(const std::string& address, std::uint16_t port,
                                            const Identity& identity, std::string& error) {
    std::unique_ptr<TlsLink> link = TlsLink::connect(address, port, identity, connectWithin, error);
    if (!link) {
        return nullptr;
    }
    if (!link->send(wire::pairingRequest(OPENSU_DISPLAY_NAME)) ||
        !replyWith(*link, wire::pairing::requestAck).body || !link->send(wire::pairingOptions()) ||
        !replyWith(*link, wire::pairing::options).body ||
        !link->send(wire::pairingConfiguration()) ||
        !replyWith(*link, wire::pairing::configurationAck).body) {
        error = "it would not show a code";
        return nullptr;
    }
    return std::unique_ptr<TvPairing>{new TvPairing{std::move(link)}};
}

bool TvPairing::finish(const std::string& code, std::string& error) {
    const std::string secret = pairingSecret(link_->ownNumbers(), link_->peerNumbers(), code);
    if (secret.empty()) {
        error = "that is not the code on the TV";
        return false;
    }
    if (!link_->send(wire::pairingSecret(secret))) {
        error = "it stopped waiting for the code";
        return false;
    }
    const Reply reply = replyWith(*link_, wire::pairing::secretAck);
    if (!reply.body) {
        error = reply.status == wire::pairing::statusBadSecret ? "that is not the code on the TV"
                                                               : "it did not take the code";
    }
    return reply.body.has_value();
}

bool TvPairing::open() {
    static_cast<void>(link_->receive(std::chrono::milliseconds{0}));
    return !link_->closed();
}

std::unique_ptr<TvRemote> TvRemote::connect(const std::string& address, std::uint16_t port,
                                            const Identity& identity, std::string& peer,
                                            std::string& error) {
    std::unique_ptr<TlsLink> link = TlsLink::connect(address, port, identity, connectWithin, error);
    if (!link) {
        return nullptr;
    }
    const std::string shown = link->peer();
    if (!peer.empty() && peer != shown) {
        error = "it is not the TV that was connected, or it was reset";
        return nullptr;
    }
    std::unique_ptr<TvRemote> remote{new TvRemote{std::move(link)}};
    const Clock::time_point deadline = Clock::now() + answerWithin;
    while (!remote->started_ && Clock::now() < deadline) {
        if (!remote->serve(std::chrono::ceil<std::chrono::milliseconds>(deadline - Clock::now()))) {
            error = "it no longer knows this device";
            return nullptr;
        }
    }
    if (!remote->started_) {
        error = "it did not answer";
        return nullptr;
    }
    peer = shown;
    return remote;
}

bool TvRemote::press(int key) {
    return link_->send(wire::remoteKey(key));
}

bool TvRemote::serve(std::chrono::milliseconds wait) {
    if (const std::optional<std::string> message = link_->receive(wait)) {
        return answer(*message);
    }
    return !link_->closed();
}

bool TvRemote::answer(const std::string& message) {
    using namespace wire;
    if (const std::optional<std::string_view> ping = bytesOf(message, remote::pingRequest)) {
        return link_->send(remotePong(numberOf(*ping, 1).value_or(0)));
    }
    if (const std::optional<std::string_view> asked = bytesOf(message, remote::configure)) {
        features_ = numberOf(*asked, 1).value_or(ownFeatures) & ownFeatures;
        return link_->send(remoteConfigure(features_, OPENSU_DISPLAY_NAME));
    }
    if (bytesOf(message, remote::setActive)) {
        return link_->send(remoteSetActive(features_));
    }
    if (const std::optional<std::string_view> start = bytesOf(message, remote::start)) {
        started_ = true;
        on_ = numberOf(*start, 1).value_or(0) != 0;
    }
    return true;
}

} // namespace opensu::tv
