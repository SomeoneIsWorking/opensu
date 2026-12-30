#include "tls_link.hpp"

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <stdexcept>
#include <vector>

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <openssl/core_names.h>
#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/rand.h>
#include <openssl/rsa.h>
#include <openssl/ssl.h>
#include <openssl/x509.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

#include "remote_wire.hpp"

namespace opensu::tv {
namespace {

constexpr unsigned int keyBits = 2048;
constexpr long validForSeconds = 60L * 60 * 24 * 365 * 20;
constexpr long secondsADay = 60L * 60 * 24;
/// A TV's messages are a few hundred bytes; one longer than this is none.
constexpr std::uint64_t longestMessage = 1U << 20U;
constexpr std::chrono::seconds sendWithin{3};

struct FreeAny {
    void operator()(EVP_PKEY* key) const noexcept {
        EVP_PKEY_free(key);
    }
    void operator()(X509* certificate) const noexcept {
        X509_free(certificate);
    }
    void operator()(X509_NAME* name) const noexcept {
        X509_NAME_free(name);
    }
    void operator()(BIO* bio) const noexcept {
        BIO_free(bio);
    }
    void operator()(BIGNUM* number) const noexcept {
        BN_free(number);
    }
};
template <typename T> using Owned = std::unique_ptr<T, FreeAny>;

std::string textOf(BIO* bio) {
    char* data = nullptr;
    const long size = BIO_get_mem_data(bio, &data);
    return size > 0 ? std::string{data, static_cast<std::size_t>(size)} : std::string{};
}

std::string numberOf(const EVP_PKEY* key, const char* name) {
    BIGNUM* raw = nullptr;
    if (key == nullptr || EVP_PKEY_get_bn_param(key, name, &raw) != 1) {
        return {};
    }
    const Owned<BIGNUM> number{raw};
    std::vector<unsigned char> bytes(static_cast<std::size_t>(BN_num_bytes(raw)));
    BN_bn2bin(raw, bytes.data());
    return {bytes.begin(), bytes.end()};
}

KeyNumbers numbersOf(const EVP_PKEY* key) {
    return numberOf(key, OSSL_PKEY_PARAM_RSA_N) + numberOf(key, OSSL_PKEY_PARAM_RSA_E);
}

bool use(SSL_CTX* context, const Identity& identity) {
    const Owned<BIO> keyText{
        BIO_new_mem_buf(identity.key.data(), static_cast<int>(identity.key.size()))};
    const Owned<BIO> certificateText{BIO_new_mem_buf(
        identity.certificate.data(), static_cast<int>(identity.certificate.size()))};
    const Owned<EVP_PKEY> key{PEM_read_bio_PrivateKey(keyText.get(), nullptr, nullptr, nullptr)};
    const Owned<X509> certificate{
        PEM_read_bio_X509(certificateText.get(), nullptr, nullptr, nullptr)};
    return key && certificate && SSL_CTX_use_certificate(context, certificate.get()) == 1 &&
           SSL_CTX_use_PrivateKey(context, key.get()) == 1;
}

int millisecondsUntil(std::chrono::steady_clock::time_point deadline) {
    const auto left =
        std::chrono::ceil<std::chrono::milliseconds>(deadline - std::chrono::steady_clock::now());
    return static_cast<int>(std::max<std::int64_t>(left.count(), 0));
}

/// A connected socket that does not block; -1 with `error` when there is none by `deadline`.
int connected(const std::string& address, std::uint16_t port,
              std::chrono::steady_clock::time_point deadline, std::string& error) {
    sockaddr_in to{};
    to.sin_family = AF_INET;
    to.sin_port = htons(port);
    if (inet_pton(AF_INET, address.c_str(), &to.sin_addr) != 1) {
        error = address + " is no address";
        return -1;
    }
    const int socket = ::socket(AF_INET, SOCK_STREAM | SOCK_CLOEXEC | SOCK_NONBLOCK, 0);
    if (socket < 0) {
        error = std::strerror(errno);
        return -1;
    }
    int failure = 0;
    if (::connect(socket, reinterpret_cast<const sockaddr*>(&to), sizeof to) != 0) {
        failure = errno;
        if (failure == EINPROGRESS) {
            pollfd watch{.fd = socket, .events = POLLOUT, .revents = 0};
            socklen_t size = sizeof failure;
            failure = ETIMEDOUT;
            if (poll(&watch, 1, millisecondsUntil(deadline)) > 0) {
                getsockopt(socket, SOL_SOCKET, SO_ERROR, &failure, &size);
            }
        }
    }
    if (failure != 0) {
        error = std::strerror(failure);
        ::close(socket);
        return -1;
    }
    const int on = 1;
    setsockopt(socket, IPPROTO_TCP, TCP_NODELAY, &on, sizeof on);
    return socket;
}

} // namespace

Identity makeIdentity() {
    const Owned<EVP_PKEY> key{EVP_RSA_gen(keyBits)};
    const Owned<X509> certificate{X509_new()};
    std::array<unsigned char, sizeof(std::uint32_t)> serial{};
    if (!key || !certificate || RAND_bytes(serial.data(), serial.size()) != 1) {
        throw std::runtime_error{"no key could be made for the TV"};
    }
    std::uint32_t number = 0;
    std::memcpy(&number, serial.data(), sizeof number);
    X509_set_version(certificate.get(), X509_VERSION_3);
    ASN1_INTEGER_set_uint64(X509_get_serialNumber(certificate.get()), number);
    // A TV whose clock is behind still takes it.
    X509_gmtime_adj(X509_getm_notBefore(certificate.get()), -secondsADay);
    X509_gmtime_adj(X509_getm_notAfter(certificate.get()), validForSeconds);
    const Owned<X509_NAME> name{X509_NAME_new()};
    X509_NAME_add_entry_by_txt(name.get(), "CN", MBSTRING_ASC,
                               reinterpret_cast<const unsigned char*>(OPENSU_DISPLAY_NAME), -1, -1,
                               0);
    X509_set_subject_name(certificate.get(), name.get());
    X509_set_issuer_name(certificate.get(), name.get());
    X509_set_pubkey(certificate.get(), key.get());
    const Owned<BIO> keyText{BIO_new(BIO_s_mem())};
    const Owned<BIO> certificateText{BIO_new(BIO_s_mem())};
    if (X509_sign(certificate.get(), key.get(), EVP_sha256()) == 0 ||
        PEM_write_bio_PrivateKey(keyText.get(), key.get(), nullptr, nullptr, 0, nullptr, nullptr) !=
            1 ||
        PEM_write_bio_X509(certificateText.get(), certificate.get()) != 1) {
        throw std::runtime_error{"no certificate could be made for the TV"};
    }
    return {.key = textOf(keyText.get()), .certificate = textOf(certificateText.get())};
}

void TlsLink::Free::operator()(ssl_st* link) const noexcept {
    SSL_free(link);
}

void TlsLink::Free::operator()(ssl_ctx_st* context) const noexcept {
    SSL_CTX_free(context);
}

TlsLink::TlsLink(int socket, std::unique_ptr<ssl_ctx_st, Free> context,
                 std::unique_ptr<ssl_st, Free> link) noexcept
    : socket_{socket}, context_{std::move(context)}, link_{std::move(link)} {
}

TlsLink::~TlsLink() {
    if (!closed_) {
        SSL_shutdown(link_.get());
    }
    link_.reset();
    ::close(socket_);
}

std::unique_ptr<TlsLink> TlsLink::connect(const std::string& address, std::uint16_t port,
                                          const Identity& identity,
                                          std::chrono::milliseconds timeout, std::string& error) {
    const Clock::time_point deadline = Clock::now() + timeout;
    std::unique_ptr<ssl_ctx_st, Free> context{SSL_CTX_new(TLS_client_method())};
    if (!context || !use(context.get(), identity)) {
        error = "the key kept for the TV cannot be used";
        return nullptr;
    }
    // The TV's certificate is its own, known by its fingerprint and not by an issuer.
    SSL_CTX_set_verify(context.get(), SSL_VERIFY_NONE, nullptr);
    const int socket = connected(address, port, deadline, error);
    if (socket < 0) {
        return nullptr;
    }
    std::unique_ptr<ssl_st, Free> ssl{SSL_new(context.get())};
    if (!ssl || SSL_set_fd(ssl.get(), socket) != 1) {
        ::close(socket);
        error = "TLS cannot be used";
        return nullptr;
    }
    std::unique_ptr<TlsLink> link{new TlsLink{socket, std::move(context), std::move(ssl)}};
    for (;;) {
        ERR_clear_error();
        const int result = SSL_connect(link->link_.get());
        if (result == 1) {
            return link;
        }
        if (!link->waitFor(result, deadline)) {
            error = link->closed_ ? "it refused the connection" : "it did not answer";
            link->closed_ = true;
            return nullptr;
        }
    }
}

bool TlsLink::waitFor(int result, Clock::time_point deadline) {
    const int why = SSL_get_error(link_.get(), result);
    if (why != SSL_ERROR_WANT_READ && why != SSL_ERROR_WANT_WRITE) {
        closed_ = true;
        return false;
    }
    pollfd watch{.fd = socket_,
                 .events = static_cast<short>(why == SSL_ERROR_WANT_READ ? POLLIN : POLLOUT),
                 .revents = 0};
    return poll(&watch, 1, millisecondsUntil(deadline)) > 0;
}

bool TlsLink::send(std::string_view message) {
    const std::string framed = wire::varint(message.size()).append(message);
    const Clock::time_point deadline = Clock::now() + sendWithin;
    while (!closed_) {
        ERR_clear_error();
        const int result = SSL_write(link_.get(), framed.data(), static_cast<int>(framed.size()));
        if (result > 0) {
            return true;
        }
        if (!waitFor(result, deadline)) {
            closed_ = true;
        }
    }
    return false;
}

std::optional<std::string> TlsLink::receive(std::chrono::milliseconds timeout) {
    const Clock::time_point deadline = Clock::now() + timeout;
    while (true) {
        std::string_view rest{arrived_};
        if (const std::optional<std::uint64_t> size = wire::takeVarint(rest)) {
            if (*size > longestMessage) {
                closed_ = true;
                return std::nullopt;
            }
            if (rest.size() >= *size) {
                std::string message{rest.substr(0, static_cast<std::size_t>(*size))};
                arrived_.erase(0, arrived_.size() - rest.size() + message.size());
                return message;
            }
        }
        if (closed_) {
            return std::nullopt;
        }
        std::array<char, 4096> piece{};
        ERR_clear_error();
        const int result = SSL_read(link_.get(), piece.data(), static_cast<int>(piece.size()));
        if (result > 0) {
            arrived_.append(piece.data(), static_cast<std::size_t>(result));
        } else if (!waitFor(result, deadline)) {
            return std::nullopt;
        }
    }
}

std::string TlsLink::peer() const {
    const Owned<X509> certificate{SSL_get1_peer_certificate(link_.get())};
    std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
    unsigned int size = 0;
    if (!certificate || X509_digest(certificate.get(), EVP_sha256(), digest.data(), &size) != 1) {
        return {};
    }
    constexpr std::string_view digits = "0123456789abcdef";
    std::string text;
    for (unsigned int i = 0; i < size; ++i) {
        text.push_back(digits[digest[i] >> 4U]);
        text.push_back(digits[digest[i] & 0xfU]);
    }
    return text;
}

KeyNumbers TlsLink::peerNumbers() const {
    const Owned<X509> certificate{SSL_get1_peer_certificate(link_.get())};
    return certificate ? numbersOf(X509_get0_pubkey(certificate.get())) : KeyNumbers{};
}

KeyNumbers TlsLink::ownNumbers() const {
    return numbersOf(SSL_get_privatekey(link_.get()));
}

} // namespace opensu::tv
