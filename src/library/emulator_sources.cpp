#include "emulator_sources.hpp"

#include <fstream>
#include <iterator>
#include <memory>
#include <vector>

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

#include "fileio/atomic_write.hpp"
#include "lucent/log.h"
#include "lucent/text.h"

namespace opensu::library::roms {
namespace {

namespace fs = std::filesystem;
using json = nlohmann::json;

/// The revision of the sources in `text`; nothing when it is no sources file.
std::optional<std::uint64_t> revisionOf(std::string_view text) {
    const json root = json::parse(text, nullptr, false);
    if (!root.is_object() || !root.contains("sources") || !root["sources"].is_object() ||
        !root.contains("revision") || !root["revision"].is_number_unsigned()) {
        return std::nullopt;
    }
    return root["revision"].get<std::uint64_t>();
}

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

bool signedWith(const SourceKey& key, std::string_view text, std::string_view signature) {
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

EmulatorSources SourceFeed::shipped() const {
    std::optional<std::string> text = textOf(places_.shipped);
    const std::optional<std::uint64_t> revision = text ? revisionOf(*text) : std::nullopt;
    if (!revision) {
        lucent::error("emulators", "{}: no release sources; nothing can be downloaded",
                      places_.shipped.string());
        return {};
    }
    return {*revision, std::move(*text)};
}

std::optional<EmulatorSources> SourceFeed::newer() const {
    const fs::path file = places_.kept / sourcesFile;
    std::optional<std::string> text = textOf(file);
    const std::optional<std::string> signature =
        textOf(places_.kept / (std::string{sourcesFile} + std::string{signatureSuffix}));
    if (!text || !signature) {
        return std::nullopt;
    }
    if (!signedWith(key_, *text, *signature)) {
        lucent::warn("emulators", "{}: its signature does not hold, so it is not used",
                     file.string());
        return std::nullopt;
    }
    const std::optional<std::uint64_t> revision = revisionOf(*text);
    if (!revision || *revision <= shipped().revision) {
        return std::nullopt;
    }
    return EmulatorSources{*revision, std::move(*text)};
}

net::Result<bool> SourceFeed::fetch(const std::stop_token& stop, const net::KeptListings& listings,
                                    std::uint64_t inUse) const {
    const net::Result<std::string> text = listings.get(stop, places_.address, {});
    if (!text) {
        return text.as<bool>();
    }
    const std::optional<std::uint64_t> revision = revisionOf(*text);
    if (!revision) {
        return net::Failure{"the release sources published are not readable"};
    }
    if (*revision <= inUse) {
        return false;
    }
    const net::Result<std::string> signature =
        listings.get(stop, places_.address + std::string{signatureSuffix}, {});
    if (!signature) {
        return signature.as<bool>();
    }
    if (!signedWith(key_, *text, *signature)) {
        return net::Failure{"the release sources published are not signed by " OPENSU_DISPLAY_NAME};
    }
    std::string why;
    // A pair half written does not verify, and the shipped one counts until the next check.
    if (!fileio::writeWhole(places_.kept / sourcesFile, *text, why) ||
        !fileio::writeWhole(places_.kept /
                                (std::string{sourcesFile} + std::string{signatureSuffix}),
                            *signature, why)) {
        return net::Failure{"the newer release sources could not be kept: " + why};
    }
    lucent::info("emulators", "release sources revision {} kept, {} was in use", *revision, inUse);
    return true;
}

} // namespace opensu::library::roms
