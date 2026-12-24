// nearby_copy — a paired openSU's install of a Steam game as a source fumarole reads while it
// installs that game here (`FUMAROLE_NEARBY`): a server on this device's loopback, at an address
// nobody can guess, answering ranges of the install's files from the LAN's install file service.
// It lives for one install; fumarole checks each piece and fetches from Steam what this one lacks.
#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <semaphore>
#include <stop_token>
#include <string>
#include <string_view>

#include "lan_door.hpp"
#include "lucent/http.h"

namespace opensu::app {

class NearbyCopy {
  public:
    /// The size of each file, by its path in the game's folder.
    using Files = std::map<std::string, std::uint64_t, std::less<>>;
    /// `length` bytes from `offset` of the file `path`; nothing when the device does not give them.
    using Read = std::function<std::optional<std::string>(
        const std::stop_token& stop, const std::string& path, std::uint64_t offset,
        std::uint64_t length)>;
    /// Looks for a copy of a Steam game, whichever system its build is for: fumarole checks each
    /// piece, and takes what matches. Blocks.
    using Finder = std::function<std::unique_ptr<NearbyCopy>(const std::stop_token& stop,
                                                             const std::string& appId)>;

    /// `device` is the other openSU's name.
    NearbyCopy(std::string device, Files files, Read read);
    ~NearbyCopy();
    NearbyCopy(const NearbyCopy&) = delete;
    NearbyCopy& operator=(const NearbyCopy&) = delete;
    NearbyCopy(NearbyCopy&&) = delete;
    NearbyCopy& operator=(NearbyCopy&&) = delete;

    /// Looks among the paired openSUs `door` reaches.
    [[nodiscard]] static Finder through(std::shared_ptr<LanDoor> door);

    /// Where fumarole reads it; empty when the server could not start.
    [[nodiscard]] std::string address() const;
    [[nodiscard]] const std::string& device() const noexcept {
        return device_;
    }
    /// The bytes handed out so far.
    [[nodiscard]] std::uint64_t served() const noexcept {
        return served_;
    }

  private:
    [[nodiscard]] lucent::http::Response answer(const lucent::http::Request& request);

    /// A paired openSU's listener serves eight at once; the rest of the LAN's calls need some.
    static constexpr std::ptrdiff_t readsAtOnce = 6;

    std::string device_;
    Files files_;
    Read read_;
    std::string prefix_;
    std::stop_source stopping_;
    std::counting_semaphore<readsAtOnce> reads_{readsAtOnce};
    std::atomic<std::uint64_t> served_{0};
    lucent::http::Server server_;
};

} // namespace opensu::app
