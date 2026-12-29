#include "digest.hpp"

#include <array>
#include <fstream>
#include <memory>
#include <stdexcept>

#include <openssl/evp.h>

namespace opensu::epic {
namespace {

struct Free {
    void operator()(EVP_MD_CTX* context) const noexcept {
        EVP_MD_CTX_free(context);
    }
};

class Sha1 {
  public:
    Sha1() : context_{EVP_MD_CTX_new()} {
        if (context_ == nullptr || EVP_DigestInit_ex(context_.get(), EVP_sha1(), nullptr) != 1) {
            throw std::runtime_error{"this system cannot check files (SHA-1)"};
        }
    }
    void add(std::string_view bytes) {
        if (EVP_DigestUpdate(context_.get(), bytes.data(), bytes.size()) != 1) {
            throw std::runtime_error{"this system cannot check files (SHA-1)"};
        }
    }
    [[nodiscard]] std::string finish() {
        std::array<unsigned char, EVP_MAX_MD_SIZE> digest{};
        unsigned int length = 0;
        if (EVP_DigestFinal_ex(context_.get(), digest.data(), &length) != 1) {
            throw std::runtime_error{"this system cannot check files (SHA-1)"};
        }
        return {digest.begin(), digest.begin() + length};
    }

  private:
    std::unique_ptr<EVP_MD_CTX, Free> context_;
};

} // namespace

std::string sha1(std::string_view bytes) {
    Sha1 hash;
    hash.add(bytes);
    return hash.finish();
}

std::optional<std::string> sha1Of(const std::filesystem::path& file, const std::stop_token& stop) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    Sha1 hash;
    std::string bytes(std::size_t{1} << 20U, '\0');
    while (in) {
        if (stop.stop_requested()) {
            return std::nullopt;
        }
        in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        hash.add(std::string_view{bytes}.substr(0, static_cast<std::size_t>(in.gcount())));
    }
    return in.eof() ? std::optional{hash.finish()} : std::nullopt;
}

std::string hexOf(std::string_view bytes) {
    constexpr std::string_view digits = "0123456789ABCDEF";
    std::string hex;
    hex.reserve(bytes.size() * 2);
    for (const char byte : bytes) {
        const auto value = static_cast<unsigned char>(byte);
        hex += digits[value >> 4U];
        hex += digits[value & 0xFU];
    }
    return hex;
}

} // namespace opensu::epic
