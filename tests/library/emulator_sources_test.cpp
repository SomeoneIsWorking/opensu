// The emulators' release sources: the shipped file and its signature, and the feed, whose newer
// file counts only when it is signed.
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include <nlohmann/json.hpp>
#include <openssl/evp.h>

#include "library/emulator_catalog.hpp"
#include "library/emulator_sources.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using namespace opensu::library::roms;
using nlohmann::json;
using test::expect;

std::string textOf(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}};
}

/// A signer of the test's own.
class Signer {
  public:
    Signer() : key_{EVP_PKEY_Q_keygen(nullptr, nullptr, "ED25519"), &EVP_PKEY_free} {
        std::size_t size = public_.size();
        expect(EVP_PKEY_get_raw_public_key(key_.get(), public_.data(), &size) == 1,
               "a key of the test's own");
    }

    [[nodiscard]] const SourceKey& key() const {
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
    SourceKey public_{};
};

/// The shipped sources as `revision`, with PCSX2's releases listed at `host`.
std::string sourcesOf(int revision, const std::string& host) {
    json sources = json::parse(textOf(fs::path{OPENSU_ASSETS_DIR} / sourcesFile));
    sources["revision"] = revision;
    sources["sources"]["pcsx2"]["api"] = host + "/latest";
    return sources.dump();
}

void theShippedSourcesAreSigned() {
    const fs::path file = fs::path{OPENSU_ASSETS_DIR} / sourcesFile;
    expect(signedWith(sourceKey, textOf(file), textOf(file.string() + ".sig")),
           "assets/emulator_sources.json is signed: run `uv run --frozen python -m "
           "tools.emulator_sources sign` after an edit");
    const EmulatorCatalog catalog = EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/h");
    expect(catalog.sourcesRevision() > 0 && catalog.find("pcsx2")->release &&
               !catalog.find("dolphin")->release,
           "and the catalog's releases come from it");
}

void aNewerSignedOneCounts(const fs::path& root) {
    const Signer signer;
    std::string published = sourcesOf(1000, "https://moved.example");
    std::string signature = signer.sign(published);
    const test::LoopbackServer server{[&](const lucent::http::Request& request) {
        return test::reply(200, request.path().ends_with(".sig") ? signature : published);
    }};
    const SourceFeed feed{SourceFeed::Places{.shipped = fs::path{OPENSU_ASSETS_DIR} / sourcesFile,
                                             .kept = root / "kept",
                                             .address = server.base() + "/sources.json"},
                          signer.key()};
    const net::WebClient web;
    const net::KeptListings listings{web, {}};
    const std::stop_token none;
    const auto apiNow = [&feed] {
        return EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/h", {}, &feed)
            .find("pcsx2")
            ->release->api;
    };
    const std::string shippedApi = apiNow();

    const std::string good = signature;
    signature = signer.sign("another text");
    const net::Result<bool> forged = feed.fetch(none, listings, 1);
    expect(!forged && !feed.newer() && apiNow() == shippedApi,
           "one signed for another text is refused");
    signature = "no base64!";
    expect(!feed.fetch(none, listings, 1), "so is one without a signature");

    signature = good;
    const net::Result<bool> fresh = feed.fetch(none, listings, 1);
    expect(fresh && *fresh && apiNow() == "https://moved.example/latest",
           "a newer signed one is kept, and the catalog takes its releases");
    expect(EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/h", {}, &feed).sourcesRevision() == 1000,
           "which says its revision");
    const net::Result<bool> again = feed.fetch(none, listings, 1000);
    expect(again && !*again, "the one in use is not taken again");

    const Signer other;
    const SourceFeed stranger{
        SourceFeed::Places{.shipped = fs::path{OPENSU_ASSETS_DIR} / sourcesFile,
                           .kept = root / "kept",
                           .address = {}},
        other.key()};
    expect(!stranger.newer(), "a kept one another key signed does not count");

    published = R"({"revision": 1001, "sources": {"pcsx2": {"kind": "of a later openSU"}}})";
    signature = signer.sign(published);
    const net::Result<bool> later = feed.fetch(none, listings, 1000);
    expect(later && *later && apiNow() == shippedApi,
           "one this version cannot read leaves the shipped releases");
    json without = json::parse(sourcesOf(1002, "https://moved.example"));
    without["sources"]["pcsx2"] = nullptr;
    without["sources"]["unknown"] = json::object();
    published = without.dump();
    signature = signer.sign(published);
    expect(feed.fetch(none, listings, 1001) &&
               !EmulatorCatalog::shipped(OPENSU_ASSETS_DIR, "/h", {}, &feed).find("pcsx2")->release,
           "one can take a release away, and an emulator not known here is left out");
}

} // namespace

int main() try {
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "emulator_sources"};
    theShippedSourcesAreSigned();
    aNewerSignedOneCounts(scratch.path());
    std::printf("emulator_sources: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
