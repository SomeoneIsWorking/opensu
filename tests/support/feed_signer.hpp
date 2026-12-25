// A signer of a test's own for the feeds `net::SignedFeed` reads.
#pragma once

#include <memory>
#include <string>
#include <vector>

#include <openssl/evp.h>

#include "../ui/check.hpp"
#include "net/signed_feed.hpp"

namespace opensu::test {

class FeedSigner {
  public:
    FeedSigner() : key_{EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), &EVP_PKEY_free} {
        std::size_t size = public_.size();
        expect(EVP_PKEY_get_raw_public_key(key_.get(), public_.data(), &size) == 1,
               "a key of the test's own");
    }

    [[nodiscard]] const net::FeedKey& key() const {
        return public_;
    }

    [[nodiscard]] std::string sign(const std::string& text) const {
        const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context{EVP_MD_CTX_new(),
                                                                              &EVP_MD_CTX_free};
        std::vector<unsigned char> raw(64);
        std::size_t size = raw.size();
        expect(EVP_DigestSignInit(context.get(), nullptr, nullptr, nullptr, key_.get()) == 1 &&
                   EVP_DigestSign(context.get(), raw.data(), &size,
                                  reinterpret_cast<const unsigned char*>(text.data()),
                                  text.size()) == 1,
               "it signs");
        std::vector<unsigned char> base64(((size + 2) / 3 * 4) + 1);
        const int length = EVP_EncodeBlock(base64.data(), raw.data(), static_cast<int>(size));
        return {base64.begin(), base64.begin() + length};
    }

  private:
    std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key_;
    net::FeedKey public_{};
};

} // namespace opensu::test
