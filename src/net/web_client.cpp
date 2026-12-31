#include "web_client.hpp"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <fstream>
#include <memory>
#include <mutex>
#include <stop_token>

#include <curl/curl.h>

#include "lucent/text.h"

namespace opensu::net {
namespace {

struct HeaderListDeleter {
    void operator()(curl_slist* list) const noexcept {
        curl_slist_free_all(list);
    }
};

struct EasyDeleter {
    void operator()(CURL* handle) const noexcept {
        curl_easy_cleanup(handle);
    }
};

using Easy = std::unique_ptr<CURL, EasyDeleter>;

struct MultiDeleter {
    void operator()(CURLM* handle) const noexcept {
        curl_multi_cleanup(handle);
    }
};

/// A request handle that trusts `trust`; null when libcurl cannot start one.
Easy newEasy(const TrustStore& trust) {
    Easy handle{curl_easy_init()};
    if (handle != nullptr && !trust.pem().empty()) {
        curl_blob blob{const_cast<char*>(trust.pem().data()), trust.pem().size(), CURL_BLOB_NOCOPY};
        curl_easy_setopt(handle.get(), CURLOPT_CAINFO_BLOB, &blob);
    }
    return handle;
}

std::size_t append(char* data, std::size_t size, std::size_t count, void* body) {
    static_cast<std::string*>(body)->append(data, size * count);
    return size * count;
}

/// A body that stops taking bytes past its cap.
struct CappedBody {
    std::string bytes;
    std::size_t cap{0};
    bool over{false};
};

std::size_t appendCapped(char* data, std::size_t size, std::size_t count, void* sink) {
    auto& body = *static_cast<CappedBody*>(sink);
    if (body.bytes.size() + size * count > body.cap) {
        body.over = true;
        return 0;
    }
    body.bytes.append(data, size * count);
    return size * count;
}

constexpr long httpOk = 200;
constexpr long httpPartial = 206;

/// A download's file: the body of a 200, or the rest of one after what the file holds from a
/// broken transfer (206). Any other answer's body is dropped.
struct FileBody {
    CURL* curl{nullptr};
    const std::filesystem::path& file;
    /// What the file holds of the body before this transfer.
    std::uint64_t kept{0};
    std::ofstream out{};

    bool open() {
        if (out.is_open()) {
            return true;
        }
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (status != httpPartial) {
            kept = 0;
        }
        out.open(file, std::ios::binary | (kept > 0 ? std::ios::app : std::ios::trunc));
        return out.is_open();
    }
    [[nodiscard]] bool wanted() const {
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        return status == httpOk || status == httpPartial;
    }
};

std::size_t write(char* data, std::size_t size, std::size_t count, void* sink) {
    auto& body = *static_cast<FileBody*>(sink);
    if (!body.wanted()) {
        return size * count;
    }
    if (!body.open()) {
        return 0;
    }
    body.out.write(data, static_cast<std::streamsize>(size * count));
    return body.out ? size * count : 0;
}

/// Each header line of the hop under way as name and value; a status line starts a new hop.
std::size_t collectHeader(char* data, std::size_t size, std::size_t count, void* sink) {
    auto& headers = *static_cast<std::vector<std::pair<std::string, std::string>>*>(sink);
    std::string_view line{data, size * count};
    if (line.starts_with("HTTP/")) {
        headers.clear();
        return size * count;
    }
    const std::size_t colon = line.find(':');
    if (colon != std::string_view::npos) {
        std::string_view value = line.substr(colon + 1);
        while (!value.empty() && (value.front() == ' ' || value.front() == '\t')) {
            value.remove_prefix(1);
        }
        while (!value.empty() && (value.back() == '\r' || value.back() == '\n')) {
            value.remove_suffix(1);
        }
        headers.emplace_back(std::string{line.substr(0, colon)}, std::string{value});
    }
    return size * count;
}

int report(void* progress, curl_off_t total, curl_off_t received, curl_off_t, curl_off_t) {
    const auto& callback = *static_cast<const WebClient::Progress*>(progress);
    return callback(static_cast<std::uint64_t>(received), static_cast<std::uint64_t>(total)) ? 0
                                                                                             : 1;
}

/// A download's progress, counted from the start of its body.
struct FileProgress {
    const WebClient::Progress& progress;
    const FileBody& body;
};

int reportFile(void* sink, curl_off_t total, curl_off_t received, curl_off_t, curl_off_t) {
    const auto& file = *static_cast<const FileProgress*>(sink);
    if (!file.body.wanted()) {
        return file.progress(file.body.kept, 0) ? 0 : 1;
    }
    const std::uint64_t kept = file.body.kept;
    return file.progress(kept + static_cast<std::uint64_t>(received),
                         total > 0 ? kept + static_cast<std::uint64_t>(total) : 0)
               ? 0
               : 1;
}

/// Whether `result` is a connection that broke while the body came.
bool brokeOff(CURLcode result) {
    return result == CURLE_PARTIAL_FILE || result == CURLE_RECV_ERROR ||
           result == CURLE_OPERATION_TIMEDOUT || result == CURLE_HTTP2_STREAM ||
           result == CURLE_GOT_NOTHING;
}

/// Whether `result` is a host that cannot be reached now, as while a phone changes networks.
bool outOfReach(CURLcode result) {
    return result == CURLE_COULDNT_RESOLVE_HOST || result == CURLE_COULDNT_CONNECT ||
           result == CURLE_SSL_CONNECT_ERROR || result == CURLE_OPERATION_TIMEDOUT;
}

/// How long a download that has begun waits for a network that is gone, and how often it asks.
constexpr std::chrono::minutes networkPatience{5};
constexpr std::chrono::seconds networkRetry{1};

/// Waits until the next ask; false once `stop` is requested.
bool waitToAskAgain(const std::stop_token& stop) {
    std::mutex mutex;
    std::condition_variable_any wake;
    std::unique_lock lock{mutex};
    return !wake.wait_for(lock, stop, networkRetry, [&stop] {
        return stop.stop_requested();
    });
}

/// What tells the server this is still the body it was serving: its ETag, else its date; empty
/// where it said neither or its ETag is a weak one.
std::string validatorOf(const std::vector<std::pair<std::string, std::string>>& headers) {
    std::string date;
    for (const auto& [name, value] : headers) {
        if (lucent::text::ascii_iequals(name, "ETag") && !value.starts_with("W/")) {
            return value;
        }
        if (lucent::text::ascii_iequals(name, "Last-Modified")) {
            date = value;
        }
    }
    return date;
}

constexpr long connectTimeoutSeconds = 10;
/// A download slower than this many bytes a second for `stallSeconds` has stalled.
constexpr long stallBytesPerSecond = 1024;
constexpr long stallSeconds = 30;
constexpr long timeoutSeconds = 30;
constexpr long redirectLimit = 5;

/// The longest a transfer on a stop token waits for its sockets before looking again.
constexpr int pollMilliseconds = 1000;

/// `curl`'s transfer; a requested `stop` wakes it and ends it at once (CURLE_ABORTED_BY_CALLBACK).
CURLcode perform(CURL* curl, const std::stop_token& stop) {
    if (stop.stop_requested()) {
        return CURLE_ABORTED_BY_CALLBACK;
    }
    if (!stop.stop_possible()) {
        return curl_easy_perform(curl);
    }
    const std::unique_ptr<CURLM, MultiDeleter> multi{curl_multi_init()};
    if (multi == nullptr || curl_multi_add_handle(multi.get(), curl) != CURLM_OK) {
        return CURLE_FAILED_INIT;
    }
    CURLcode result = CURLE_ABORTED_BY_CALLBACK;
    {
        const std::stop_callback wake{stop, [handle = multi.get()] {
                                          curl_multi_wakeup(handle);
                                      }};
        int running = 1;
        CURLMcode status = CURLM_OK;
        while (running > 0 && status == CURLM_OK && !stop.stop_requested()) {
            status = curl_multi_perform(multi.get(), &running);
            if (status == CURLM_OK && running > 0) {
                status = curl_multi_poll(multi.get(), nullptr, 0, pollMilliseconds, nullptr);
            }
        }
        if (status != CURLM_OK) {
            result = CURLE_FAILED_INIT;
        }
        int queued = 0;
        while (const CURLMsg* message = curl_multi_info_read(multi.get(), &queued)) {
            if (message->msg == CURLMSG_DONE && running == 0) {
                result = message->data.result;
            }
        }
    }
    curl_multi_remove_handle(multi.get(), curl);
    // NOLINTNEXTLINE(clang-analyzer-core.StackAddressEscape): `wake` has left `stop`
    return result;
}

WebClient::BodyFacts factsOf(CURL* curl) {
    curl_off_t modified = -1;
    curl_off_t length = -1;
    curl_easy_getinfo(curl, CURLINFO_FILETIME_T, &modified);
    curl_easy_getinfo(curl, CURLINFO_CONTENT_LENGTH_DOWNLOAD_T, &length);
    return WebClient::BodyFacts{static_cast<std::int64_t>(modified),
                                static_cast<std::int64_t>(length)};
}

/// `refusal`, or for none one that keeps to the scheme of `url`.
WebClient::Refusal orOwnScheme(const WebClient::Refusal& refusal, const std::string& url) {
    if (refusal) {
        return refusal;
    }
    return [scheme = url.substr(0, url.find(':') + 1)](const std::string& next) {
        return next.starts_with(scheme) ? std::string{} : next + " leaves " + scheme;
    };
}

} // namespace

std::string originOf(std::string_view url) {
    const std::size_t scheme = url.find("://");
    if (scheme == std::string_view::npos) {
        return {};
    }
    const std::size_t path = url.find('/', scheme + 3);
    return std::string{url.substr(0, path == std::string_view::npos ? url.size() : path)} + "/";
}

std::string httpsHostOf(std::string_view url, std::string& why) {
    constexpr std::string_view scheme = "https://";
    const auto lower = [](std::string_view text) {
        std::string out{text};
        std::ranges::transform(out, out.begin(), [](char c) {
            return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
        });
        return out;
    };
    if (lower(url.substr(0, scheme.size())) != scheme) {
        why = std::string{url} + " is not HTTPS";
        return {};
    }
    const std::string_view rest = url.substr(scheme.size());
    const std::string_view authority = rest.substr(0, rest.find_first_of("/?#\\"));
    if (authority.find('@') != std::string_view::npos) {
        why = std::string{url} + " carries credentials";
        return {};
    }
    return lower(authority.substr(0, authority.find(':')));
}

std::string percentEncodePath(std::string_view path) {
    std::string encoded;
    for (std::size_t slash = path.find('/'); slash != std::string_view::npos;
         slash = path.find('/')) {
        encoded += percentEncode(path.substr(0, slash)) + '/';
        path.remove_prefix(slash + 1);
    }
    return encoded + percentEncode(path);
}

std::string percentDecode(std::string_view text) {
    const auto hexValue = [](char c) {
        if (c >= '0' && c <= '9') {
            return c - '0';
        }
        if (c >= 'a' && c <= 'f') {
            return c - 'a' + 10;
        }
        return c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
    };
    std::string out;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '%' && i + 2 < text.size()) {
            const int high = hexValue(text[i + 1]);
            const int low = hexValue(text[i + 2]);
            if (high >= 0 && low >= 0) {
                out.push_back(static_cast<char>((high * 16) + low));
                i += 2;
                continue;
            }
        }
        out.push_back(text[i]);
    }
    return out;
}

bool isNotFound(std::string_view error) noexcept {
    return error == "HTTP 404";
}

std::string percentEncode(std::string_view text) {
    constexpr std::string_view hex = "0123456789ABCDEF";
    std::string out;
    for (const char c : text) {
        const bool plain = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~';
        if (plain) {
            out.push_back(c);
            continue;
        }
        const auto byte = static_cast<unsigned char>(c);
        out.push_back('%');
        out.push_back(hex[byte >> 4U]);
        out.push_back(hex[byte & 0x0FU]);
    }
    return out;
}

WebClient::WebClient() {
    curl_global_init(CURL_GLOBAL_DEFAULT);
}

WebClient::~WebClient() {
    curl_global_cleanup();
}

Result<std::string> WebClient::get(const std::stop_token& stop, const std::string& url,
                                   const std::vector<std::string>& headers) const {
    const Easy handle = newEasy(trust_);
    if (handle == nullptr) {
        return Failure{"libcurl could not start a request"};
    }
    std::string body;
    CURL* curl = handle.get();
    curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
    curl_easy_setopt(curl, CURLOPT_FOLLOWLOCATION, 1L);
    curl_easy_setopt(curl, CURLOPT_MAXREDIRS, redirectLimit);
    curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connectTimeoutSeconds);
    curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
    curl_easy_setopt(curl, CURLOPT_USERAGENT, "opensu");
    curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, append);
    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
    curl_slist* list = nullptr;
    for (const std::string& header : headers) {
        list = curl_slist_append(list, header.c_str());
    }
    const std::unique_ptr<curl_slist, HeaderListDeleter> sent{list};
    if (list != nullptr) {
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
    }
    const CURLcode result = perform(curl, stop);
    if (result == CURLE_ABORTED_BY_CALLBACK) {
        return Stopped{};
    }
    if (result != CURLE_OK) {
        return Failure{curl_easy_strerror(result)};
    }
    long status = 0;
    curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
    if (status != httpOk) {
        return Failure{"HTTP " + std::to_string(status)};
    }
    return body;
}

std::string WebClient::Answer::header(std::string_view name) const {
    const auto found = std::ranges::find_if(headers, [name](const auto& entry) {
        return lucent::text::ascii_iequals(entry.first, name);
    });
    return found != headers.end() ? found->second : std::string{};
}

Result<WebClient::Answer> WebClient::request(const std::stop_token& stop, const std::string& url,
                                             const std::vector<std::string>& headers,
                                             const Guard& guard, const Sent& sent) const {
    curl_slist* list = nullptr;
    for (const std::string& header : headers) {
        list = curl_slist_append(list, header.c_str());
    }
    const std::unique_ptr<curl_slist, HeaderListDeleter> owned{list};
    const Refusal allowed = orOwnScheme(guard.refusal, url);
    std::string next = url;
    for (long hop = 0; hop <= redirectLimit; ++hop) {
        if (std::string refused = allowed(next); !refused.empty()) {
            return Failure{std::move(refused)};
        }
        const Easy handle = newEasy(trust_);
        if (handle == nullptr) {
            return Failure{"libcurl could not start a request"};
        }
        CappedBody body;
        body.cap = guard.maxBody;
        std::vector<std::pair<std::string, std::string>> received;
        CURL* curl = handle.get();
        curl_easy_setopt(curl, CURLOPT_URL, next.c_str());
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, collectHeader);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &received);
        if (sent.body) {
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE_LARGE,
                             static_cast<curl_off_t>(sent.body->size()));
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, sent.body->data());
        }
        if (!sent.method.empty()) {
            curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, sent.method.c_str());
        }
        // Credentials never follow a redirect to another origin.
        if (!sent.user.empty() && originOf(next) == originOf(url)) {
            curl_easy_setopt(curl, CURLOPT_HTTPAUTH, CURLAUTH_BASIC);
            curl_easy_setopt(curl, CURLOPT_USERNAME, sent.user.c_str());
            curl_easy_setopt(curl, CURLOPT_PASSWORD, sent.password.c_str());
        }
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connectTimeoutSeconds);
        if (guard.progress) {
            curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, stallBytesPerSecond);
            curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, stallSeconds);
            curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
            curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, report);
            curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &guard.progress);
        } else {
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
        }
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "opensu");
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, appendCapped);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
        if (list != nullptr) {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
        }
        const CURLcode result = perform(curl, stop);
        if (body.over) {
            return Failure{"the answer is over " + std::to_string(guard.maxBody) + " bytes"};
        }
        if (result == CURLE_ABORTED_BY_CALLBACK) {
            return Stopped{};
        }
        if (result != CURLE_OK) {
            return Failure{curl_easy_strerror(result)};
        }
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        char* location = nullptr;
        curl_easy_getinfo(curl, CURLINFO_REDIRECT_URL, &location);
        if (location == nullptr || !sent.follow) {
            return Answer{status, std::move(body.bytes), std::move(received)};
        }
        next = location;
    }
    return Failure{"more than " + std::to_string(redirectLimit) + " redirects"};
}

Result<WebClient::Answer> WebClient::request(const std::stop_token& stop, const std::string& url,
                                             const std::vector<std::string>& headers,
                                             const Guard& guard) const {
    return request(stop, url, headers, guard, Sent{});
}

Result<WebClient::BodyFacts> WebClient::head(const std::stop_token& stop, const std::string& url,
                                             const Refusal& refusal) const {
    const Refusal allowed = orOwnScheme(refusal, url);
    std::string next = url;
    for (long hop = 0; hop <= redirectLimit; ++hop) {
        if (std::string refused = allowed(next); !refused.empty()) {
            return Failure{std::move(refused)};
        }
        const Easy handle = newEasy(trust_);
        if (handle == nullptr) {
            return Failure{"libcurl could not start a request"};
        }
        CURL* curl = handle.get();
        curl_easy_setopt(curl, CURLOPT_URL, next.c_str());
        curl_easy_setopt(curl, CURLOPT_NOBODY, 1L);
        curl_easy_setopt(curl, CURLOPT_FILETIME, 1L);
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connectTimeoutSeconds);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, timeoutSeconds);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "opensu");
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        const CURLcode result = perform(curl, stop);
        if (result == CURLE_ABORTED_BY_CALLBACK) {
            return Stopped{};
        }
        if (result != CURLE_OK) {
            return Failure{curl_easy_strerror(result)};
        }
        char* location = nullptr;
        curl_easy_getinfo(curl, CURLINFO_REDIRECT_URL, &location);
        if (location != nullptr) {
            next = location;
            continue;
        }
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (status != httpOk) {
            return Failure{"HTTP " + std::to_string(status)};
        }
        return factsOf(curl);
    }
    return Failure{"more than " + std::to_string(redirectLimit) + " redirects"};
}

Result<WebClient::BodyFacts> WebClient::download(const std::stop_token& stop,
                                                 const std::string& url,
                                                 const std::filesystem::path& file,
                                                 const Progress& progress,
                                                 const Refusal& refusal) const {
    const Refusal allowed = orOwnScheme(refusal, url);
    std::string next = url;
    std::uint64_t kept = 0;
    std::string validator;
    auto lastHeard = std::chrono::steady_clock::now();
    for (long hop = 0; hop <= redirectLimit; ++hop) {
        if (std::string refused = allowed(next); !refused.empty()) {
            return Failure{std::move(refused)};
        }
        const Easy handle = newEasy(trust_);
        if (handle == nullptr) {
            return Failure{"libcurl could not start a request"};
        }
        CURL* curl = handle.get();
        FileBody body{.curl = curl, .file = file, .kept = kept};
        FileProgress told{.progress = progress, .body = body};
        std::vector<std::pair<std::string, std::string>> headers;
        curl_easy_setopt(curl, CURLOPT_URL, next.c_str());
        curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, connectTimeoutSeconds);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_LIMIT, stallBytesPerSecond);
        curl_easy_setopt(curl, CURLOPT_LOW_SPEED_TIME, stallSeconds);
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "opensu");
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_HEADERFUNCTION, collectHeader);
        curl_easy_setopt(curl, CURLOPT_HEADERDATA, &headers);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &body);
        curl_easy_setopt(curl, CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(curl, CURLOPT_XFERINFOFUNCTION, reportFile);
        curl_easy_setopt(curl, CURLOPT_XFERINFODATA, &told);
        curl_easy_setopt(curl, CURLOPT_FILETIME, 1L);
        curl_slist* list = nullptr;
        if (kept > 0) {
            list = curl_slist_append(list, ("Range: bytes=" + std::to_string(kept) + "-").c_str());
            list = curl_slist_append(list, ("If-Range: " + validator).c_str());
        }
        const std::unique_ptr<curl_slist, HeaderListDeleter> sent{list};
        if (list != nullptr) {
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
        }
        const CURLcode result = perform(curl, stop);
        if (result == CURLE_ABORTED_BY_CALLBACK) {
            return Stopped{};
        }
        if (brokeOff(result) && body.out.is_open()) {
            // The rest is asked for from the start of the redirects, as their targets expire.
            const auto held = static_cast<std::uint64_t>(body.out.tellp());
            body.out.close();
            validator = validatorOf(headers);
            if (held > kept && !validator.empty()) {
                kept = held;
                lastHeard = std::chrono::steady_clock::now();
                next = url;
                hop = -1;
                continue;
            }
        } else if (outOfReach(result) && kept > 0 &&
                   std::chrono::steady_clock::now() - lastHeard < networkPatience) {
            if (!waitToAskAgain(stop) || !progress(kept, 0)) {
                return Stopped{};
            }
            next = url;
            hop = -1;
            continue;
        }
        if (result != CURLE_OK) {
            return Failure{curl_easy_strerror(result)};
        }
        char* location = nullptr;
        curl_easy_getinfo(curl, CURLINFO_REDIRECT_URL, &location);
        if (location != nullptr) {
            next = location;
            continue;
        }
        long status = 0;
        curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
        if (status != httpOk && status != httpPartial) {
            return Failure{"HTTP " + std::to_string(status)};
        }
        if (!body.open() || !body.out.flush()) {
            return Failure{"cannot write " + file.string()};
        }
        BodyFacts facts = factsOf(curl);
        if (facts.length >= 0) {
            facts.length += static_cast<std::int64_t>(body.kept);
        }
        return facts;
    }
    return Failure{"more than " + std::to_string(redirectLimit) + " redirects"};
}

} // namespace opensu::net
