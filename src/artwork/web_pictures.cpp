#include "web_pictures.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <system_error>
#include <utility>

#include "fileio/atomic_write.hpp"
#include "gpu2d/fingerprint.hpp"
#include "lucent/log.h"

namespace opensu::artwork {
namespace {

namespace fs = std::filesystem;

constexpr auto keptFor = std::chrono::days{30};

std::string nameOf(const std::string& url) {
    gpu2d::Fingerprint print;
    print.add(std::string_view{url});
    std::array<char, 17> name{};
    std::snprintf(name.data(), name.size(), "%016llx",
                  static_cast<unsigned long long>(print.value()));
    return name.data();
}

bool isFile(const fs::path& file) {
    std::error_code ec;
    return fs::is_regular_file(file, ec);
}

} // namespace

WebPictures::WebPictures(fs::path folder) : folder_{std::move(folder)} {
    for (std::jthread& worker : workers_) {
        worker = std::jthread{[this](const std::stop_token& stop) {
            run(stop);
        }};
    }
}

WebPictures::~WebPictures() {
    for (std::jthread& worker : workers_) {
        worker.request_stop();
    }
}

fs::path WebPictures::want(const std::string& url) {
    if (url.empty()) {
        return {};
    }
    if (fs::path here{url}; here.is_absolute()) {
        return isFile(here) ? here : fs::path{};
    }
    {
        const std::lock_guard lock{mutex_};
        const auto [at, fresh] = pictures_.try_emplace(url);
        if (!fresh) {
            return at->second.here ? at->second.file : fs::path{};
        }
        at->second.file = folder_ / nameOf(url);
        if (isFile(at->second.file)) {
            at->second.here = true;
            at->second.ended = true;
            return at->second.file;
        }
        queue_.push_back(url);
    }
    wake_.notify_all();
    return {};
}

bool WebPictures::loading(const std::string& url) const {
    const std::lock_guard lock{mutex_};
    const auto found = pictures_.find(url);
    return found != pictures_.end() && !found->second.ended;
}

void WebPictures::forget() {
    const std::lock_guard lock{mutex_};
    for (const std::string& url : queue_) {
        pictures_.erase(url);
    }
    queue_.clear();
    std::erase_if(pictures_, [](const auto& each) {
        return each.second.ended && !each.second.here;
    });
}

bool WebPictures::fetch(const std::stop_token& stop, const std::string& url,
                        const fs::path& file) const {
    const net::Result<std::string> bytes = web_.get(stop, url);
    if (bytes.stopped()) {
        return false;
    }
    std::string error = bytes.error();
    if (!bytes || !fileio::writeWhole(file, *bytes, error)) {
        lucent::warn("artwork", "{}: {}", url, error);
        return false;
    }
    return true;
}

void WebPictures::sweep() const {
    const auto oldest = fs::file_time_type::clock::now() - keptFor;
    std::error_code ec;
    for (const fs::directory_entry& entry : fs::directory_iterator{folder_, ec}) {
        std::error_code ignored;
        if (entry.is_regular_file(ignored) && entry.last_write_time(ignored) < oldest) {
            fs::remove(entry.path(), ignored);
        }
    }
}

void WebPictures::run(const std::stop_token& stop) {
    while (!stop.stop_requested()) {
        std::string url;
        fs::path file;
        {
            std::unique_lock lock{mutex_};
            if (!wake_.wait(lock, stop, [this] {
                    return !queue_.empty();
                })) {
                return;
            }
            url = std::move(queue_.front());
            queue_.pop_front();
            file = pictures_.at(url).file;
        }
        std::call_once(swept_, [this] {
            sweep();
        });
        const bool here = fetch(stop, url, file);
        {
            const std::lock_guard lock{mutex_};
            Picture& picture = pictures_.at(url);
            picture.here = here;
            picture.ended = true;
        }
        ++arrivals_;
    }
}

} // namespace opensu::artwork
