// Kept listings against a loopback server standing in for GitHub: the first GET keeps the body and
// its ETag, the next asks conditionally and takes the kept body on 304, a refusal for the hourly
// limit answers from what is kept or says until when, one withheld for legal reasons says so, and
// nothing is kept without a directory.
#include "kept_listings.hpp"

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <string>

#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

/// What the server does next.
enum class Mode : std::uint8_t { Fresh, Limited, Withheld };

} // namespace

int main() try {
    std::atomic<Mode> mode{Mode::Fresh};
    std::atomic<int> conditional{0};
    test::LoopbackServer server{[&](const lucent::http::Request& request) {
        if (mode == Mode::Withheld) {
            return test::reply(451, R"({"message":"Repository access blocked"})");
        }
        if (mode == Mode::Limited) {
            lucent::http::Response refused = test::reply(403, R"({"message":"rate limit"})");
            refused.headers.push_back({"X-RateLimit-Remaining", "0"});
            refused.headers.push_back({"X-RateLimit-Reset", "1796580924"});
            return refused;
        }
        if (request.header("If-None-Match") == "\"v1\"") {
            ++conditional;
            return test::reply(304, "");
        }
        lucent::http::Response fresh = test::reply(200, R"({"tag_name":"v1"})");
        fresh.headers.push_back({"ETag", "\"v1\""});
        return fresh;
    }};
    const std::string url = server.base() + "/repos/owner/project/releases/latest";
    const std::stop_source stop;
    const net::WebClient web;
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "kept_listings"};
    const net::KeptListings kept{web, scratch.path() / "listings"};

    mode = Mode::Limited;
    const net::Result<std::string> nothingKept = kept.get(stop.get_token(), url, {});
    expect(!nothingKept && nothingKept.error().starts_with(
                               "the server's hourly limit for requests is used up until "),
           "with nothing kept a refusal for the limit says until when");

    mode = Mode::Fresh;
    const net::Result<std::string> first = kept.get(stop.get_token(), url, {});
    expect(first && *first == R"({"tag_name":"v1"})", "the first GET gives the body");
    const net::Result<std::string> again = kept.get(stop.get_token(), url, {});
    expect(again && *again == *first && conditional == 1,
           "the next asks with the ETag and takes the kept body on 304");

    mode = Mode::Limited;
    const net::Result<std::string> limited = kept.get(stop.get_token(), url, {});
    expect(limited && *limited == *first, "a refusal for the limit is answered from what is kept");

    mode = Mode::Withheld;
    const net::Result<std::string> withheld = kept.get(stop.get_token(), url, {});
    expect(!withheld && withheld.error() == "the server withholds it for legal reasons (HTTP 451)",
           "a repository withheld says so, not only its status");

    const net::KeptListings none{web, {}};
    mode = Mode::Fresh;
    const net::Result<std::string> plain = none.get(stop.get_token(), url, {});
    expect(plain && *plain == *first && conditional == 1, "without a directory nothing is kept");

    std::puts("kept_listings: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
