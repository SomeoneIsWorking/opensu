#include "achievement_server.hpp"

#include <utility>

#include "lucent/log.h"

namespace opensu::retro {
namespace {

/// The largest answer taken: a game's whole set is well under a megabyte.
constexpr std::size_t maxAnswer = std::size_t{16} << 20U;

} // namespace

AchievementServer::AchievementServer(std::string userAgent)
    : userAgent_{"User-Agent: " + std::move(userAgent)},
      thread_{[this](const std::stop_token& stop) {
          run(stop);
      }} {
}

AchievementServer::~AchievementServer() = default;

void AchievementServer::ask(std::string url, std::string form, std::string contentType, Done done) {
    {
        const std::scoped_lock lock{mutex_};
        queue_.push_back(
            Request{std::move(url), std::move(form), std::move(contentType), std::move(done)});
    }
    wake_.notify_one();
}

void AchievementServer::deliver() {
    std::vector<Answered> came;
    {
        const std::scoped_lock lock{mutex_};
        came.swap(answered_);
    }
    // Outside the lock: an answer may ask for the next request.
    for (const Answered& one : came) {
        one.done(one.answer);
    }
}

void AchievementServer::finish(std::chrono::milliseconds limit) {
    const auto until = std::chrono::steady_clock::now() + limit;
    while (true) {
        deliver();
        std::unique_lock lock{mutex_};
        if (!answered_.empty()) {
            continue;
        }
        if (queue_.empty() && !asking_) {
            return;
        }
        if (!answeredOne_.wait_until(lock, until, [this] {
                return !answered_.empty();
            })) {
            break;
        }
    }
    thread_.request_stop();
    thread_.join();
    deliver();
    std::deque<Request> left;
    left.swap(queue_);
    lucent::warn("achievements", "RetroAchievements did not answer in time; {} requests dropped",
                 left.size());
    for (const Request& request : left) {
        request.done(Answer{.body = "the game ended"});
    }
}

AchievementServer::Answer AchievementServer::send(const std::stop_token& stop,
                                                  const Request& request) const {
    std::vector<std::string> headers{userAgent_};
    net::WebClient::Sent sent;
    if (!request.form.empty()) {
        sent.body = request.form;
        headers.push_back("Content-Type: " + request.contentType);
    }
    const net::Result<net::WebClient::Answer> answer =
        web_.request(stop, request.url, headers, net::WebClient::Guard{.maxBody = maxAnswer}, sent);
    if (!answer) {
        return Answer{.body = answer.stopped() ? "the game ended" : answer.error()};
    }
    return Answer{.status = answer->status, .body = answer->body};
}

void AchievementServer::run(const std::stop_token& stop) {
    while (true) {
        Request request;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            if (stop.stop_requested()) {
                return;
            }
            request = std::move(queue_.front());
            queue_.pop_front();
            asking_ = true;
        }
        Answer answer = send(stop, request);
        {
            const std::scoped_lock lock{mutex_};
            answered_.push_back(Answered{std::move(request.done), std::move(answer)});
            asking_ = false;
        }
        answeredOne_.notify_one();
    }
}

} // namespace opensu::retro
