// The guarded request plugins fetch through: every redirect is asked about before it is followed,
// a body over the cap is refused, and any status comes back with its body. A download asks about
// its redirects the same way, and only the last hop's body is kept. A request with progress is
// told of its bytes and can be cancelled. Every kind of request ends Stopped as soon as its stop is
// requested, while it still waits for the answer, and one on a stop already requested is not made.
#ifndef _WIN32
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

#include "net/hold.hpp"
#include "net/web_client.hpp"
#include "support/loopback_server.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using test::expect;

#ifndef _WIN32
/// Answers one connection after another on the loopback with the bytes given, then closes it, and
/// keeps what each asked.
class BreakingServer {
  public:
    /// `away`: how long nothing listens after the first answer.
    explicit BreakingServer(std::vector<std::string> answers, std::chrono::milliseconds away = {}) {
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        listenAt(address);
        socklen_t size = sizeof address;
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the socket API's own cast
        expect(::getsockname(socket_, reinterpret_cast<sockaddr*>(&address), &size) == 0,
               "the breaking server has a port");
        port_ = ntohs(address.sin_port);
        thread_ = std::jthread{[this, address, away, answers = std::move(answers)] {
            for (const std::string& answer : answers) {
                const int peer = ::accept(socket_, nullptr, nullptr);
                std::string request(2048, '\0');
                const ssize_t got = ::recv(peer, request.data(), request.size(), 0);
                request.resize(got > 0 ? static_cast<std::size_t>(got) : 0);
                asked_.push_back(request);
                const bool leaves = away.count() > 0 && asked_.size() == 1;
                if (leaves) {
                    ::close(socket_);
                }
                (void)::send(peer, answer.data(), answer.size(), 0);
                ::close(peer);
                if (leaves) {
                    std::this_thread::sleep_for(away);
                    listenAt(address);
                }
            }
        }};
    }
    ~BreakingServer() {
        thread_.join();
        ::close(socket_);
    }
    BreakingServer(const BreakingServer&) = delete;
    BreakingServer& operator=(const BreakingServer&) = delete;

    [[nodiscard]] std::string url() const {
        return "http://127.0.0.1:" + std::to_string(port_) + "/file";
    }
    /// The requests, once every answer was given.
    [[nodiscard]] const std::vector<std::string>& asked() const {
        return asked_;
    }

  private:
    void listenAt(const sockaddr_in& address) {
        socket_ = ::socket(AF_INET, SOCK_STREAM, 0);
        const int again = 1;
        ::setsockopt(socket_, SOL_SOCKET, SO_REUSEADDR, &again, sizeof again);
        // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast): the socket API's own cast
        const auto* place = reinterpret_cast<const sockaddr*>(&address);
        expect(::bind(socket_, place, sizeof address) == 0 && ::listen(socket_, 4) == 0,
               "the breaking server listens");
    }

    int socket_{-1};
    std::uint16_t port_{0};
    std::vector<std::string> asked_;
    std::jthread thread_;
};

std::string contentOf(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    return {std::istreambuf_iterator<char>{in}, {}};
}

/// A download whose connection breaks goes on from what came, while the body is the same one.
void aBrokenDownloadGoesOn(const net::WebClient& web, const std::filesystem::path& file) {
    const std::string half = "HTTP/1.1 200 OK\r\nETag: \"one\"\r\nContent-Length: 10\r\n\r\n01234";
    std::uint64_t last = 0;
    const net::WebClient::Progress told = [&last](std::uint64_t received, std::uint64_t) {
        last = received;
        return true;
    };
    {
        const BreakingServer server{
            {half, "HTTP/1.1 206 Partial Content\r\nContent-Length: 5\r\n\r\n56789"}};
        const auto facts = web.download({}, server.url(), file, told);
        expect(facts.ok() && facts->length == 10 && contentOf(file) == "0123456789" && last == 10,
               "the rest is added to what came");
        expect(server.asked()[1].find("Range: bytes=5-") != std::string::npos &&
                   server.asked()[1].find("If-Range: \"one\"") != std::string::npos,
               "only the rest is asked for, of the same body");
    }
    {
        const BreakingServer server{
            {half, "HTTP/1.1 206 Partial Content\r\nContent-Length: 5\r\n\r\n56789"},
            std::chrono::milliseconds{1500}};
        expect(web.download({}, server.url(), file, told).ok() && contentOf(file) == "0123456789",
               "a network that goes away and returns costs nothing that came");
    }
    {
        const BreakingServer server{{half, "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nnew"}};
        expect(web.download({}, server.url(), file, told).ok() && contentOf(file) == "new",
               "a body that changed meanwhile is taken from its start");
    }
    {
        const BreakingServer server{{"HTTP/1.1 200 OK\r\nContent-Length: 10\r\n\r\n01234"}};
        expect(!web.download({}, server.url(), file, told).ok(),
               "without a way to know the body it fails");
    }
}
#endif

/// A held transfer waits until it is let go, or until its stop.
void aHeldTransferWaits() {
    net::Hold hold;
    hold.set(true);
    std::atomic<bool> passed{false};
    {
        const std::jthread waiter{[&hold, &passed] {
            passed = hold.pass({});
        }};
        std::this_thread::sleep_for(std::chrono::milliseconds{50});
        expect(!passed && hold.held(), "held, it waits");
        hold.set(false);
    }
    expect(passed, "let go, it goes on");
    hold.set(true);
    std::stop_source stop;
    stop.request_stop();
    expect(!hold.pass(stop.get_token()), "a stop ends the wait");
}

} // namespace

int main() try {
    test::LoopbackServer* self = nullptr;
    test::LoopbackServer server{[&self](const lucent::http::Request& request) {
        const std::string path{request.path()};
        if (path == "/hop") {
            lucent::http::Response moved = test::reply(302, "");
            moved.headers.push_back({"Location", self->base() + "/end"});
            return moved;
        }
        if (path == "/end") {
            return test::reply(200, "arrived");
        }
        if (path == "/big") {
            return test::reply(200, std::string(4096, 'x'));
        }
        if (path == "/slow") {
            std::this_thread::sleep_for(std::chrono::seconds{5});
            return test::reply(200, "late");
        }
        return test::reply(404, "none");
    }};
    self = &server;
    const net::WebClient web;
    const std::stop_token never;
    std::string asked;
    const net::WebClient::Guard open{.maxBody = 1024, .refusal = [&asked](const std::string& url) {
                                         asked += url + " ";
                                         return std::string{};
                                     }};
    const auto followed = web.request(never, server.base() + "/hop", {}, open);
    expect(followed && followed->status == 200 && followed->body == "arrived",
           "an allowed redirect is followed");
    expect(asked == server.base() + "/hop " + server.base() + "/end ", "each hop is asked about");

    const auto unguarded = web.request(never, server.base() + "/hop", {}, {.maxBody = 1024});
    expect(unguarded.ok(), "a guard without a refusal follows a redirect within its scheme");
    const net::WebClient::Guard closed{.maxBody = 1024, .refusal = [](const std::string& url) {
                                           return url.ends_with("/end") ? "no" : std::string{};
                                       }};
    const auto refused = web.request(never, server.base() + "/hop", {}, closed);
    expect(!refused && !refused.stopped() && refused.error() == "no",
           "a refused redirect is not followed, with the refusal's reason");
    expect(web.request(never, server.base() + "/big", {}, open).error() ==
               "the answer is over 1024 bytes",
           "a body over the cap is refused");
    const auto missing = web.request(never, server.base() + "/nothing", {}, open);
    expect(missing && missing->status == 404 && missing->body == "none",
           "another status comes back with its body");

    std::uint64_t seen = 0;
    std::uint64_t announced = 0;
    const net::WebClient::Guard told{.maxBody = 8192,
                                     .refusal = open.refusal,
                                     .progress = [&](std::uint64_t received, std::uint64_t total) {
                                         seen = received;
                                         announced = total;
                                         return true;
                                     }};
    const auto big = web.request(never, server.base() + "/big", {}, told);
    expect(big && big->body.size() == 4096 && seen == 4096 && announced == 4096,
           "a request with progress is told of its bytes and the announced size");
    const net::WebClient::Guard cancelling{
        .maxBody = 8192, .refusal = open.refusal, .progress = [](std::uint64_t, std::uint64_t) {
            return false;
        }};
    const auto cancelled = web.request(never, server.base() + "/big", {}, cancelling);
    expect(!cancelled && cancelled.stopped() && cancelled.error().empty(),
           "a request its progress cancels is stopped, with no error");

    const auto stoppedAfter = [](std::stop_source& source) {
        return std::jthread{[&source] {
            std::this_thread::sleep_for(std::chrono::milliseconds{200});
            source.request_stop();
        }};
    };
    const auto endsOnStop = [&](const std::string& what, const auto& ask) {
        std::stop_source source;
        const auto begun = std::chrono::steady_clock::now();
        bool stopped = false;
        {
            const std::jthread stopper = stoppedAfter(source);
            stopped = ask(source.get_token());
        }
        expect(stopped, (what + " whose stop is requested is stopped").c_str());
        expect(std::chrono::steady_clock::now() - begun < std::chrono::seconds{2},
               (what + " ends as its stop is requested, not when the answer comes").c_str());
    };
    const test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "web_client"};
    const std::filesystem::path file = scratch.path() / "body";
    const net::WebClient::Progress any = [](std::uint64_t, std::uint64_t) {
        return true;
    };
    endsOnStop("a request", [&](const std::stop_token& stop) {
        return web.request(stop, server.base() + "/slow", {}, open).stopped();
    });
    endsOnStop("a GET", [&](const std::stop_token& stop) {
        return web.get(stop, server.base() + "/slow").stopped();
    });
    endsOnStop("a HEAD", [&](const std::stop_token& stop) {
        return web.head(stop, server.base() + "/slow", open.refusal).stopped();
    });
    endsOnStop("a download", [&](const std::stop_token& stop) {
        return web.download(stop, server.base() + "/slow", file, any).stopped();
    });
#ifndef _WIN32
    aBrokenDownloadGoesOn(web, file);
#endif
    aHeldTransferWaits();
    std::stop_source already;
    already.request_stop();
    expect(web.get(already.get_token(), server.base() + "/end").stopped(),
           "a request on a stop already requested is not made");
    std::stop_source unused;
    const auto whole = web.request(unused.get_token(), server.base() + "/big", {}, told);
    expect(whole && whole->body.size() == 4096, "a request on a stop never requested completes");

    asked.clear();
    expect(web.download(never, server.base() + "/hop", file, any, open.refusal).ok(),
           "a download follows an allowed redirect");
    std::ifstream in{file, std::ios::binary};
    expect(std::string{std::istreambuf_iterator<char>{in}, std::istreambuf_iterator<char>{}} ==
                   "arrived" &&
               asked == server.base() + "/hop " + server.base() + "/end ",
           "asking about each hop and keeping only the last body");
    expect(web.download(never, server.base() + "/hop", file, any, closed.refusal).error() == "no",
           "a download does not follow a refused redirect");
    expect(web.download(never, server.base() + "/hop", file, any).ok(),
           "without a refusal, a redirect within the scheme is followed");
    std::printf("web_client: all checks passed\n");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
