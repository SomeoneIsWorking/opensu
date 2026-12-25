#include "kept_listings.hpp"

#include <array>
#include <charconv>
#include <cstddef>
#include <ctime>
#include <fstream>
#include <iterator>
#include <optional>
#include <span>
#include <system_error>
#include <utility>

#include "clock/local_time.hpp"
#include "lucent/content.h"
#include "lucent/log.h"

namespace opensu::net {
namespace {

namespace fs = std::filesystem;

/// A listing is a few hundred KiB at most; anything larger is not one.
constexpr std::size_t maxListing = std::size_t{8} << 20U;
constexpr long notModified = 304;
/// Unavailable for legal reasons: GitHub's answer for a repository taken down.
constexpr long withheld = 451;

std::optional<std::string> readAll(const fs::path& file) {
    std::ifstream in{file, std::ios::binary};
    if (!in) {
        return std::nullopt;
    }
    return std::string{std::istreambuf_iterator<char>{in}, {}};
}

/// Writes `text` to `file` through a file beside it, so a reader never sees half of it.
void writeWhole(const fs::path& file, const std::string& text) {
    const fs::path part = fs::path{file} += ".part";
    {
        std::ofstream out{part, std::ios::binary | std::ios::trunc};
        out << text;
        if (!out) {
            return;
        }
    }
    std::error_code error;
    fs::rename(part, file, error);
}

/// Whether `file` was written, or found unchanged, less than `age` ago.
bool younger(const fs::path& file, std::chrono::seconds age) {
    std::error_code error;
    const fs::file_time_type written = fs::last_write_time(file, error);
    return !error && fs::file_time_type::clock::now() - written < age;
}

/// "until 21:15" for a rate limit's reset header (Unix time), or empty when it has none.
std::string untilOf(const std::string& reset) {
    std::int64_t when = 0;
    const auto [end, error] = std::from_chars(reset.data(), reset.data() + reset.size(), when);
    if (error != std::errc{} || end != reset.data() + reset.size()) {
        return {};
    }
    const std::tm local = clock::localTime(static_cast<std::time_t>(when));
    std::array<char, 16> text{};
    const std::size_t length = std::strftime(text.data(), text.size(), "%H:%M", &local);
    return length == 0 ? std::string{} : " until " + std::string{text.data(), length};
}

} // namespace

KeptListings::KeptListings(const WebClient& web, fs::path dir) : web_{web}, dir_{std::move(dir)} {
}

fs::path KeptListings::bodyOf(const std::string& url) const {
    const auto bytes = std::as_bytes(std::span{url.data(), url.size()});
    return dir_ / (lucent::content::sha256_hex(lucent::content::sha256(bytes)) + ".body");
}

Result<std::string> KeptListings::get(const std::stop_token& stop, const std::string& url,
                                      std::vector<std::string> headers,
                                      std::chrono::seconds fresh) const {
    if (dir_.empty()) {
        return web_.get(stop, url, headers);
    }
    const fs::path body = bodyOf(url);
    const fs::path tag = fs::path{body}.replace_extension(".etag");
    const std::optional<std::string> kept = readAll(body);
    if (kept && younger(body, fresh)) {
        return *kept;
    }
    const std::optional<std::string> keptTag = kept ? readAll(tag) : std::nullopt;
    if (keptTag && !keptTag->empty()) {
        headers.push_back("If-None-Match: " + *keptTag);
    }
    const Result<WebClient::Answer> answer =
        web_.request(stop, url, headers,
                     WebClient::Guard{.maxBody = maxListing, .refusal = [](const std::string&) {
                                          return std::string{};
                                      }});
    if (answer.stopped()) {
        return Stopped{};
    }
    if (!answer) {
        if (kept) {
            lucent::info("net", "{} cannot be reached ({}); the listing kept answers", url,
                         answer.error());
            return *kept;
        }
        return Failure{answer.error()};
    }
    if (answer->status == notModified && kept) {
        std::error_code error;
        fs::last_write_time(body, fs::file_time_type::clock::now(), error);
        return *kept;
    }
    if (answer->status == 200) {
        std::error_code error;
        fs::create_directories(dir_, error);
        writeWhole(body, answer->body);
        writeWhole(tag, answer->header("ETag"));
        return answer->body;
    }
    const bool limited = (answer->status == 403 || answer->status == 429) &&
                         answer->header("X-RateLimit-Remaining") == "0";
    if (limited) {
        const std::string until = untilOf(answer->header("X-RateLimit-Reset"));
        if (kept) {
            lucent::info("net",
                         "{}: the server's hourly limit is used up{}; the listing kept answers",
                         url, until);
            return *kept;
        }
        return Failure{"the server's hourly limit for requests is used up" + until};
    }
    if (answer->status == withheld) {
        return Failure{"the server withholds it for legal reasons (HTTP 451)"};
    }
    return Failure{"HTTP " + std::to_string(answer->status)};
}

} // namespace opensu::net
