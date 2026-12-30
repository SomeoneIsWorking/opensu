// The TV on the network against a stand-in that speaks the Android TV remote service over TLS as a
// TV does: it shows a code, takes only the one that proves both sides' keys, then knows this side
// by its certificate and hears the keys pressed.
#include <arpa/inet.h>
#include <array>
#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdint>
#include <cstdio>
#include <memory>
#include <mutex>
#include <netinet/in.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/sha.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <optional>
#include <poll.h>
#include <pthread.h>
#include <stdexcept>
#include <string>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>

#include "display/panel.hpp"
#include "support/test_main.hpp"
#include "tv/android_tv.hpp"
#include "tv/network_television.hpp"
#include "tv/remote_wire.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using namespace std::chrono_literals;
using test::expect;
using tv::Television;

/// A listening TLS port with a certificate of its own, answered one client at a time.
class Port {
  public:
    explicit Port(const tv::Identity& identity) : context_{SSL_CTX_new(TLS_server_method())} {
        BIO* key = BIO_new_mem_buf(identity.key.data(), -1);
        BIO* certificate = BIO_new_mem_buf(identity.certificate.data(), -1);
        EVP_PKEY* privateKey = PEM_read_bio_PrivateKey(key, nullptr, nullptr, nullptr);
        X509* own = PEM_read_bio_X509(certificate, nullptr, nullptr, nullptr);
        SSL_CTX_use_certificate(context_, own);
        SSL_CTX_use_PrivateKey(context_, privateKey);
        X509_free(own);
        EVP_PKEY_free(privateKey);
        BIO_free(certificate);
        BIO_free(key);
        SSL_CTX_set_verify(context_, SSL_VERIFY_PEER | SSL_VERIFY_FAIL_IF_NO_PEER_CERT,
                           [](int, X509_STORE_CTX*) {
                               return 1;
                           });
        listener_ = socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC, 0);
        sockaddr_in at{};
        at.sin_family = AF_INET;
        at.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        socklen_t size = sizeof at;
        if (bind(listener_, reinterpret_cast<sockaddr*>(&at), sizeof at) != 0 ||
            listen(listener_, 4) != 0 ||
            getsockname(listener_, reinterpret_cast<sockaddr*>(&at), &size) != 0) {
            throw std::runtime_error{"no port for the stand-in TV"};
        }
        number_ = ntohs(at.sin_port);
    }
    Port(const Port&) = delete;
    Port& operator=(const Port&) = delete;
    Port(Port&&) = delete;
    Port& operator=(Port&&) = delete;
    ~Port() {
        ::close(listener_);
        SSL_CTX_free(context_);
    }

    [[nodiscard]] std::uint16_t number() const {
        return number_;
    }
    /// The next client, or null after a moment without one.
    [[nodiscard]] SSL* accept() const {
        pollfd watch{.fd = listener_, .events = POLLIN, .revents = 0};
        if (poll(&watch, 1, 50) <= 0) {
            return nullptr;
        }
        const int client = ::accept(listener_, nullptr, nullptr);
        SSL* link = SSL_new(context_);
        SSL_set_fd(link, client);
        if (SSL_accept(link) != 1) {
            end(link);
            return nullptr;
        }
        return link;
    }
    static void end(SSL* link) {
        const int client = SSL_get_fd(link);
        SSL_free(link);
        ::close(client);
    }

  private:
    SSL_CTX* context_;
    int listener_{-1};
    std::uint16_t number_{0};
};

void send(SSL* link, const std::string& message) {
    const std::string framed = tv::wire::varint(message.size()) + message;
    SSL_write(link, framed.data(), static_cast<int>(framed.size()));
}

/// The next message; empty once the client left.
std::string receive(SSL* link, std::string& arrived) {
    for (;;) {
        std::string_view rest{arrived};
        if (const auto size = tv::wire::takeVarint(rest); size && rest.size() >= *size) {
            std::string message{rest.substr(0, *size)};
            arrived.erase(0, arrived.size() - rest.size() + message.size());
            return message;
        }
        std::array<char, 2048> piece{};
        const int got = SSL_read(link, piece.data(), piece.size());
        if (got <= 0) {
            return {};
        }
        arrived.append(piece.data(), static_cast<std::size_t>(got));
    }
}

std::string numbers(X509* certificate) {
    EVP_PKEY* key = X509_get0_pubkey(certificate);
    std::string text;
    for (const char* name : {"n", "e"}) {
        BIGNUM* number = nullptr;
        EVP_PKEY_get_bn_param(key, name, &number);
        std::vector<unsigned char> bytes(static_cast<std::size_t>(BN_num_bytes(number)));
        BN_bn2bin(number, bytes.data());
        text.append(bytes.begin(), bytes.end());
        BN_free(number);
    }
    return text;
}

class StandInTv {
  public:
    StandInTv() {
        pairs_ = std::jthread{[this](const std::stop_token& stop) {
            serve(stop, pairing, [this](SSL* link) {
                pair(link);
            });
        }};
        hears_ = std::jthread{[this](const std::stop_token& stop) {
            serve(stop, remote, [this](SSL* link) {
                hear(link);
            });
        }};
    }

    [[nodiscard]] std::string code() const {
        const std::lock_guard lock{mutex_};
        return code_;
    }
    [[nodiscard]] std::vector<int> pressed() const {
        const std::lock_guard lock{mutex_};
        return pressed_;
    }

  private:
    template <typename Talk>
    static void serve(const std::stop_token& stop, const Port& port, Talk talk) {
        sigset_t pipe;
        sigemptyset(&pipe);
        sigaddset(&pipe, SIGPIPE);
        pthread_sigmask(SIG_BLOCK, &pipe, nullptr);
        while (!stop.stop_requested()) {
            if (SSL* link = port.accept()) {
                talk(link);
                Port::end(link);
            }
        }
    }

    void pair(SSL* link) {
        using namespace tv::wire;
        std::string arrived;
        const auto reply = [link](std::uint32_t field, const Writer& body, std::uint64_t status) {
            send(link, Writer{}.number(1, 2).number(2, status).message(field, body).text());
        };
        X509* client = SSL_get1_peer_certificate(link);
        const std::string own = numbers(SSL_get_certificate(link));
        const std::string theirs = numbers(client);
        std::array<unsigned char, SHA256_DIGEST_LENGTH> digest{};
        while (true) {
            const std::string message = receive(link, arrived);
            if (message.empty()) {
                break;
            }
            if (bytesOf(message, pairing::request)) {
                reply(pairing::requestAck, Writer{}.bytes(1, "TV"), pairing::statusOk);
            } else if (bytesOf(message, pairing::options)) {
                reply(pairing::options, Writer{}.number(3, 2), pairing::statusOk);
            } else if (bytesOf(message, pairing::configuration)) {
                const std::string text = theirs + own + "\x4a\xf1";
                SHA256(reinterpret_cast<const unsigned char*>(text.data()), text.size(),
                       digest.data());
                std::array<char, 7> shown{};
                std::snprintf(shown.data(), shown.size(), "%02X4AF1", digest.front());
                {
                    const std::lock_guard lock{mutex_};
                    code_ = shown.data();
                }
                reply(pairing::configurationAck, Writer{}, pairing::statusOk);
            } else if (const auto secret = bytesOf(message, pairing::secret)) {
                const bool right =
                    bytesOf(*secret, 1) ==
                    std::string_view{reinterpret_cast<char*>(digest.data()), digest.size()};
                if (right) {
                    const std::lock_guard lock{mutex_};
                    known_ = theirs;
                }
                reply(pairing::secretAck, Writer{}.bytes(1, "x"),
                      right ? pairing::statusOk : pairing::statusBadSecret);
            }
        }
        X509_free(client);
    }

    void hear(SSL* link) {
        using namespace tv::wire;
        X509* client = SSL_get1_peer_certificate(link);
        const std::string theirs = numbers(client);
        X509_free(client);
        {
            const std::lock_guard lock{mutex_};
            if (theirs != known_) {
                return;
            }
        }
        std::string arrived;
        send(link, Writer{}.message(remote::configure, Writer{}.number(1, 622)).text());
        while (true) {
            const std::string message = receive(link, arrived);
            if (message.empty()) {
                return;
            }
            if (bytesOf(message, remote::configure)) {
                send(link, Writer{}.message(remote::setActive, Writer{}.number(1, 622)).text());
            } else if (bytesOf(message, remote::setActive)) {
                send(link, Writer{}.message(remote::pingRequest, Writer{}.number(1, 7)).text());
            } else if (const auto pong = bytesOf(message, remote::pingResponse)) {
                expect(numberOf(*pong, 1) == 7U, "a ping is answered with its number");
                send(link, Writer{}.message(remote::start, Writer{}.number(1, on_ ? 1 : 0)).text());
            } else if (const auto key = bytesOf(message, remote::keyInject)) {
                const int code = static_cast<int>(numberOf(*key, 1).value_or(0));
                {
                    const std::lock_guard lock{mutex_};
                    pressed_.push_back(code);
                }
                if (code == tv::keys::wake) {
                    on_ = true;
                    send(link, Writer{}.message(remote::start, Writer{}.number(1, 1)).text());
                }
            }
        }
    }

    const tv::Identity identity_{tv::makeIdentity()};
    mutable std::mutex mutex_;
    std::string code_;
    std::string known_;
    std::vector<int> pressed_;
    std::atomic<bool> on_{false};

  public:
    const Port pairing{identity_};
    const Port remote{identity_};

  private:
    std::jthread pairs_;
    std::jthread hears_;
};

template <typename Condition> void until(Condition condition, const char* what) {
    const auto deadline = std::chrono::steady_clock::now() + 20s;
    while (!condition()) {
        if (std::chrono::steady_clock::now() > deadline) {
            throw std::runtime_error{what};
        }
        std::this_thread::sleep_for(5ms);
    }
}

std::unique_ptr<Television> reaching(const StandInTv& standIn, std::string& kept) {
    return tv::makeNetworkTelevision({.kept = {.read =
                                                   [&kept] {
                                                       return kept;
                                                   },
                                               .write =
                                                   [&kept](const std::string& text) {
                                                       kept = text;
                                                   }},
                                      .find =
                                          [] {
                                              return std::vector<tv::FoundTv>{
                                                  {"Living room", "127.0.0.1"}};
                                          },
                                      .remotePort = standIn.remote.number(),
                                      .pairingPort = standIn.pairing.number()});
}

void theCodeConnectsATvThatThenHearsTheKeys() {
    const StandInTv standIn;
    std::string kept;
    {
        const auto television = reaching(standIn, kept);
        television->search();
        until(
            [&] {
                return !television->state().found.empty();
            },
            "a TV on the network is found");
        television->pair(television->state().found.front());
        until(
            [&] {
                return television->state().pairing == Television::Pairing::WaitsForCode;
            },
            "the TV shows its code");
        std::string wrong = standIn.code();
        wrong.back() = wrong.back() == '1' ? '2' : '1';
        television->code(wrong);
        until(
            [&] {
                return television->state().problems == 1;
            },
            "a mistyped code is told");
        expect(television->state().pairing == Television::Pairing::WaitsForCode &&
                   !television->state().paired,
               "and can be typed again");
        television->code(standIn.code());
        until(
            [&] {
                return television->state().paired.has_value();
            },
            "the right one connects it");
        television->press(tv::VolumeKey::Up);
        until(
            [&] {
                return standIn.pressed() == std::vector{tv::keys::volumeUp};
            },
            "the volume button reaches the TV");
    }
    const auto later = reaching(standIn, kept);
    later->showInput(1);
    until(
        [&] {
            return standIn.pressed() ==
                   std::vector{tv::keys::volumeUp, tv::keys::wake, tv::keys::firstHdmi};
        },
        "the next run needs no code: it wakes the TV and shows HDMI 1");
    later->forget();
    until(
        [&] {
            return !later->state().paired;
        },
        "it can be forgotten");
    expect(kept.empty(), "with its key");
}

void avahisListIsRead() {
    expect(
        tv::tvsIn(
            "+;wlan0;IPv4;Android\\032TV;_androidtvremote2._tcp;local\n"
            "=;wlan0;IPv6;Android\\032TV;_androidtvremote2._tcp;local;a.local;fe80::1;6466;\n"
            "=;wlan0;IPv4;Android\\032TV;_androidtvremote2._tcp;local;a.local;10.0.0.9;6466;\n") ==
            std::vector<tv::FoundTv>{{"Android TV", "10.0.0.9"}},
        "one TV once, with its IPv4 address and its name as people read it");
}

void theCablesInputIsRead() {
    std::vector<std::uint8_t> edid(256, 0);
    edid[128] = 0x02;
    const std::array<std::uint8_t, 12> blocks{0x02, 0x03, 0x0D, 0x00, 0x41, 0x10,
                                              0x65, 0x03, 0x0C, 0x00, 0x20, 0x00};
    std::ranges::copy(blocks, edid.begin() + 128);
    expect(display::hdmiPortOf(edid) == 2, "address 2.0.0.0 is the TV's HDMI 2");
    edid[128 + 10] = 0x21;
    expect(display::hdmiPortOf(edid) == 0, "2.1.0.0 is a receiver's input, not the TV's");
}

} // namespace

int main() try {
    avahisListIsRead();
    theCablesInputIsRead();
    theCodeConnectsATvThatThenHearsTheKeys();
    std::printf("television: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
