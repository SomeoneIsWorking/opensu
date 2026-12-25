// web_pictures — pictures the web has, by their address, for a page that shows many: asked for as
// the page needs them, downloaded in the background in the order asked and kept as files in a
// cache folder, which forgets those a month old.
#pragma once

#include <array>
#include <atomic>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <filesystem>
#include <map>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>

#include "net/web_client.hpp"

namespace opensu::artwork {

class WebPictures {
  public:
    /// Kept in `folder`.
    explicit WebPictures(std::filesystem::path folder);
    ~WebPictures();
    WebPictures(const WebPictures&) = delete;
    WebPictures& operator=(const WebPictures&) = delete;
    WebPictures(WebPictures&&) = delete;
    WebPictures& operator=(WebPictures&&) = delete;

    /// The picture at `url` as a file, asked for the first time it is wanted; empty until it is
    /// here, and for one that could not be had. The absolute path of a file on this device is
    /// itself.
    [[nodiscard]] std::filesystem::path want(const std::string& url);
    /// Whether `url` is asked for and has not come or failed.
    [[nodiscard]] bool loading(const std::string& url) const;
    /// Drops what is asked for and not started: the page that wanted it closed. One that could not
    /// be had is asked for again the next time it is wanted.
    void forget();
    /// Grows each time a picture arrives or fails.
    [[nodiscard]] std::uint64_t arrivals() const noexcept {
        return arrivals_.load();
    }

  private:
    struct Picture {
        std::filesystem::path file;
        bool here{false};
        bool ended{false};
    };

    void run(const std::stop_token& stop);
    [[nodiscard]] bool fetch(const std::stop_token& stop, const std::string& url,
                             const std::filesystem::path& file) const;
    /// Deletes the pictures downloaded over a month ago.
    void sweep() const;

    std::filesystem::path folder_;
    net::WebClient web_;
    mutable std::mutex mutex_;
    std::condition_variable_any wake_;
    std::map<std::string, Picture> pictures_;
    std::deque<std::string> queue_;
    std::atomic<std::uint64_t> arrivals_{0};
    std::once_flag swept_;
    /// Several, as each picture is a connection of its own. Last, so they are stopped and joined
    /// before the rest goes.
    std::array<std::jthread, 4> workers_;
};

} // namespace opensu::artwork
