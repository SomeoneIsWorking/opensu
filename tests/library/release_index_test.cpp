// The release index served over loopback: a GitHub project's release is taken from it, one copy
// answers a whole check, and an index too old, of another shape or without the project says
// nothing.
#include "library/release_index.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <stop_token>
#include <string>

#include "library/emulator_release.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using library::roms::EmulatorRelease;
using library::roms::indexedRelease;
using library::roms::ReleaseAsset;
using library::roms::ReleaseSource;
using test::expect;

constexpr const char* api = "https://api.github.com/repos/o/r/releases/latest";

std::string indexMade(std::int64_t made) {
    return R"({"made":)" + std::to_string(made) + R"(,"releases":{")" + api +
           R"(":{"tag_name":"v3","assets":[{"id":7,"name":"r-3.tar.gz","size":5,"browser_download_url":"https://github.com/o/r/releases/download/v3/r-3.tar.gz","digest":"sha256:AB"}]}}})";
}

} // namespace

int main() try {
    constexpr std::int64_t now = 1'800'000'000;
    constexpr std::int64_t day = 86'400;
    expect(indexedRelease(indexMade(now - day), api, now).has_value(), "a day old it answers");
    expect(!indexedRelease(indexMade(now - 4 * day), api, now), "four days old it does not");
    expect(!indexedRelease(indexMade(now), "https://api.github.com/repos/o/other", now),
           "nor for a project it does not list");
    expect(!indexedRelease("<html>", api, now) && !indexedRelease("{}", api, now),
           "nor when it is no index");

    std::atomic<int> asked{0};
    const auto today = std::chrono::duration_cast<std::chrono::seconds>(
                           std::chrono::system_clock::now().time_since_epoch())
                           .count();
    test::LoopbackServer server{[&](const lucent::http::Request&) {
        ++asked;
        return test::reply(200, indexMade(today));
    }};
    const net::WebClient web;
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "release_index"};
    const EmulatorRelease releases{web, scratch.path(), server.base() + "/releases.json"};
    const ReleaseSource source{.api = api,
                               .asset = R"(r-[0-9]+\.tar\.gz)",
                               .downloads = "https://github.com/o/r/releases/download/"};
    const std::stop_source stop;
    const net::Result<ReleaseAsset> first = releases.latest(stop.get_token(), source);
    expect(first && *first == ReleaseAsset{.version = "v3",
                                           .assetId = "7",
                                           .name = "r-3.tar.gz",
                                           .url = "https://github.com/o/r/releases/download/v3/"
                                                  "r-3.tar.gz",
                                           .size = 5,
                                           .sha256 = "ab",
                                           .published = {}},
           "the project's release is the index's");
    expect(releases.latest(stop.get_token(), source) && asked == 1,
           "and the same copy answers the next question");

    std::puts("release_index: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
