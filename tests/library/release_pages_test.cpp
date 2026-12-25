// A project's newest release from GitHub's pages, served over loopback with the API refusing for
// its hourly limit: the newest tag that fits, its file with the SHA-256 shown, the latest page's
// redirect, and the API's own reason when the pages do not answer either.
#include "library/release_pages.hpp"

#include <cstdio>
#include <stop_token>
#include <string>
#include <string_view>

#include "library/emulator_release.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using library::roms::EmulatorRelease;
using library::roms::ReleaseAsset;
using library::roms::ReleaseSource;
using test::expect;

constexpr std::string_view sumsDigest =
    "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
constexpr std::string_view tarDigest =
    "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb";

std::string row(const std::string& file, std::string_view digest) {
    const std::string hex{digest};
    return R"(<li><a href="/o/r/releases/download/)" + file +
           R"(" rel="nofollow">x</a><span>sha256:)" + hex +
           R"(</span><clipboard-copy value="sha256:)" + hex + R"("></li>)";
}

lucent::http::Response answer(const lucent::http::Request& request) {
    const std::string path{request.path()};
    if (path.starts_with("/api/")) {
        lucent::http::Response refused = test::reply(403, "{}");
        refused.headers.push_back({"X-RateLimit-Remaining", "0"});
        refused.headers.push_back({"X-RateLimit-Reset", "1796580924"});
        return refused;
    }
    if (path == "/o/r/releases.atom") {
        return test::reply(200, R"(<link rel="alternate" href="https://github.com/o/r/releases"/>
            <link rel="alternate" href="https://github.com/o/r/releases/tag/layers-9"/>
            <link rel="alternate" href="https://github.com/o/r/releases/tag/wine-3"/>
            <link rel="alternate" href="https://github.com/o/r/releases/tag/wine-2"/>)");
    }
    if (path == "/o/r/releases/latest") {
        lucent::http::Response moved = test::reply(302, "");
        moved.headers.push_back({"Location", "https://github.com/o/r/releases/tag/wine-2"});
        return moved;
    }
    if (path == "/o/r/releases/expanded_assets/wine-3") {
        return test::reply(200, row("wine-3/wine-3.sha512sum", sumsDigest) +
                                    row("wine-3/wine-3.tar.gz", tarDigest) +
                                    R"(<a href="/o/r/archive/refs/tags/wine-3.tar.gz">)");
    }
    if (path == "/o/r/releases/expanded_assets/wine-2") {
        return test::reply(200, row("wine-2/wine-2.tar.gz", "short"));
    }
    return test::reply(404, "");
}

} // namespace

int main() try {
    test::LoopbackServer server{answer};
    const net::WebClient web;
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "release_pages"};
    const EmulatorRelease releases{web, scratch.path()};
    const std::stop_source stop;
    ReleaseSource source{.api = server.base() + "/api/o/r/releases",
                         .asset = R"(wine-[0-9]+\.tar\.gz)",
                         .downloads = server.base() + "/o/r/releases/download/",
                         .tag = "wine-[0-9]+"};

    const net::Result<ReleaseAsset> refused = releases.latest(stop.get_token(), source);
    expect(!refused && refused.limited(), "the API's refusal for its limit is told apart");

    const net::Result<ReleaseAsset> newest = releases.latestByTag(stop.get_token(), source);
    expect(newest && *newest == ReleaseAsset{.version = "wine-3",
                                             .assetId = "wine-3",
                                             .name = "wine-3.tar.gz",
                                             .url = server.base() +
                                                    "/o/r/releases/download/wine-3/wine-3.tar.gz",
                                             .sha256 = std::string{tarDigest}},
           "the newest tag that fits gives its file and SHA-256");

    source.api += "/latest";
    source.tag.clear();
    const net::Result<ReleaseAsset> latest = releases.latestByTag(stop.get_token(), source);
    expect(latest && latest->version == "wine-2" && latest->sha256.empty(),
           "the latest page names the tag, and a broken digest is none");

    source.downloads = server.base() + "/o/gone/releases/download/";
    const net::Result<ReleaseAsset> gone = releases.latestByTag(stop.get_token(), source);
    expect(!gone && gone.error().find("hourly limit") != std::string::npos,
           "with no page either, the API's reason stands");

    std::puts("release_pages: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
