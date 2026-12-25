#include "signed_feed.hpp"

#include <charconv>
#include <fstream>
#include <iterator>
#include <memory>
#include <system_error>
#include <vector>

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "lucent/text.h"

namespace opensu::net {
namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

std::optional<std::string> textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    return std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

/// Base64 with its padding; nothing for text that is not that.
std::optional<std::vector<std::uint8_t>> bytesOf(std::string_view base64) {
    std::vector<std::uint8_t> bytes((base64.size() / 4 * 3) + 1);
    const int size =
        EVP_DecodeBlock(bytes.data(), reinterpret_cast<const unsigned char*>(base64.data()),
                        static_cast<int>(base64.size()));
    if (size < 0) {
        return std::nullopt;
    }
    // The decoder counts the padding as zero bytes.
    const std::size_t end = base64.find('=');
    const std::size_t padding = end == std::string_view::npos ? 0 : base64.size() - end;
    if (static_cast<std::size_t>(size) < padding) {
        return std::nullopt;
    }
    bytes.resize(static_cast<std::size_t>(size) - padding);
    return bytes;
}

} // namespace

std::optional<FeedKey> feedKeyOf(std::string_view hex) {
    FeedKey key{};
    if (hex.size() != key.size() * 2) {
        return std::nullopt;
    }
    for (std::size_t at = 0; at < key.size(); ++at) {
        const char* const from = hex.data() + at * 2;
        const auto [end, error] = std::from_chars(from, from + 2, key.at(at), 16);
        if (error != std::errc{} || end != from + 2) {
            return std::nullopt;
        }
    }
    return key;
}

bool signedWith(const FeedKey& key, std::string_view text, std::string_view signature) {
    const std::optional<std::vector<std::uint8_t>> bytes = bytesOf(lucent::text::trim(signature));
    if (!bytes) {
        return false;
    }
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> publicKey{
        EVP_PKEY_new_raw_public_key(EVP_PKEY_ED25519, nullptr, key.data(), key.size()),
        &EVP_PKEY_free};
    const std::unique_ptr<EVP_MD_CTX, decltype(&EVP_MD_CTX_free)> context{EVP_MD_CTX_new(),
                                                                          &EVP_MD_CTX_free};
    return publicKey != nullptr && context != nullptr &&
           EVP_DigestVerifyInit(context.get(), nullptr, nullptr, nullptr, publicKey.get()) == 1 &&
           EVP_DigestVerify(context.get(), bytes->data(), bytes->size(),
                            reinterpret_cast<const unsigned char*>(text.data()), text.size()) == 1;
}

fs::path SignedFeed::signatureFile() const {
    return fs::path{source_.file} += signatureSuffix;
}

std::optional<FeedText> SignedFeed::read(std::string text) const {
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object() || !root.contains(source_.content) ||
        !root[source_.content].is_structured() || !root.contains("revision") ||
        !root["revision"].is_number_unsigned()) {
        return std::nullopt;
    }
    return FeedText{.revision = root["revision"].get<std::uint64_t>(), .text = std::move(text)};
}

std::optional<FeedText> SignedFeed::kept() const {
    std::optional<std::string> text = textOf(source_.file);
    const std::optional<std::string> signature = textOf(signatureFile());
    if (!text || !signature) {
        return std::nullopt;
    }
    if (!signedWith(key_, *text, *signature)) {
        lucent::warn("net", "{}: its signature does not hold, so it is not used",
                     source_.file.string());
        return std::nullopt;
    }
    return read(std::move(*text));
}

Result<bool> SignedFeed::fetch(const std::stop_token& stop, const KeptListings& listings,
                               std::uint64_t inUse) const {
    const Result<std::string> text = listings.get(stop, source_.address, {});
    if (!text) {
        return text.as<bool>();
    }
    const std::optional<FeedText> published = read(*text);
    if (!published) {
        return Failure{"the " + source_.name + " published are not readable"};
    }
    if (published->revision <= inUse) {
        return false;
    }
    const Result<std::string> signature =
        listings.get(stop, source_.address + std::string{signatureSuffix}, {});
    if (!signature) {
        return signature.as<bool>();
    }
    if (!signedWith(key_, *text, *signature)) {
        return Failure{"the " + source_.name + " published are not signed by " OPENSU_DISPLAY_NAME};
    }
    std::string why;
    // A pair half written does not verify, and is fetched again.
    if (!fileio::writeWhole(source_.file, *text, why) ||
        !fileio::writeWhole(signatureFile(), *signature, why)) {
        return Failure{"the newer " + source_.name + " could not be kept: " + why};
    }
    lucent::info("net", "{} revision {} kept, {} was in use", source_.name, published->revision,
                 inUse);
    return true;
}

} // namespace opensu::net
