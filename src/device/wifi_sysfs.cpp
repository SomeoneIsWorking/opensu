#include "wifi.hpp"

#include <algorithm>
#include <charconv>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>
#include <vector>

namespace opensu::device {
namespace {

namespace fs = std::filesystem;

/// The first line of `file`, or empty when it cannot be read.
std::string firstLine(const fs::path& file) {
    std::ifstream in{file};
    std::string line;
    std::getline(in, line);
    return line;
}

/// The interfaces under `net` with a `wireless` directory, by name.
std::vector<fs::path> wirelessUnder(const fs::path& net) {
    std::error_code error;
    std::vector<fs::path> found;
    for (const fs::directory_entry& entry : fs::directory_iterator{net, error}) {
        if (fs::is_directory(entry.path() / "wireless", error)) {
            found.push_back(entry.path());
        }
    }
    std::ranges::sort(found);
    return found;
}

/// The whole-number part of a /proc/net/wireless figure ("-56." or "54").
std::optional<int> figure(const std::string& text) {
    int value = 0;
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end == text.data()) {
        return std::nullopt;
    }
    return value;
}

/// The signal strength /proc/net/wireless gives `name`, 0 to 100; nothing when it lists none.
std::optional<int> strengthOf(const fs::path& wireless, const std::string& name) {
    std::ifstream in{wireless};
    std::string line;
    const std::string key = name + ":";
    while (std::getline(in, line)) {
        std::istringstream fields{line};
        std::string face;
        std::string status;
        std::string link;
        std::string level;
        if (!(fields >> face >> status >> link >> level) || face != key) {
            continue;
        }
        // A level of 0 or below is in dBm; some drivers give only the link quality out of 70.
        if (const std::optional<int> dbm = figure(level); dbm && *dbm < 0) {
            return WifiReader::percentOf(*dbm);
        }
        if (const std::optional<int> quality = figure(link)) {
            return std::clamp(*quality * 100 / 70, 0, 100);
        }
        return std::nullopt;
    }
    return std::nullopt;
}

} // namespace

WifiReader::WifiReader(std::optional<WifiStatus> standIn)
    : net_{"/sys/class/net"}, wireless_{"/proc/net/wireless"}, standIn_{standIn} {
}

WifiReader::WifiReader(std::filesystem::path net, std::filesystem::path wireless)
    : net_{std::move(net)}, wireless_{std::move(wireless)} {
}

std::optional<WifiStatus> WifiReader::read() const {
    if (standIn_) {
        return standIn_;
    }
    const std::vector<fs::path> interfaces = wirelessUnder(net_);
    if (interfaces.empty()) {
        return std::nullopt;
    }
    for (const fs::path& interface : interfaces) {
        if (firstLine(interface / "operstate") != "up") {
            continue;
        }
        const std::optional<int> strength = strengthOf(wireless_, interface.filename().string());
        return WifiStatus{true, strength};
    }
    return WifiStatus{};
}

} // namespace opensu::device
