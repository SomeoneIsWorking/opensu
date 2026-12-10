#include "flatpak_watch.hpp"

#include <utility>

namespace opensu::library {

FlatpakWatch::FlatpakWatch(std::vector<std::filesystem::path> exports) {
    folders_.reserve(exports.size());
    for (std::filesystem::path& share : exports) {
        share /= "applications";
        folders_.push_back(std::move(share));
    }
    seen_ = stamps();
}

std::vector<FlatpakWatch::Stamp> FlatpakWatch::stamps() const {
    std::vector<Stamp> out;
    out.reserve(folders_.size());
    for (const std::filesystem::path& folder : folders_) {
        std::error_code error;
        const std::filesystem::file_time_type written =
            std::filesystem::last_write_time(folder, error);
        out.push_back(error ? Stamp{} : Stamp{written});
    }
    return out;
}

bool FlatpakWatch::changed(std::chrono::steady_clock::time_point now) {
    if (now - lookedAt_ < period) {
        return false;
    }
    lookedAt_ = now;
    std::vector<Stamp> current = stamps();
    if (current == seen_) {
        return false;
    }
    seen_ = std::move(current);
    return true;
}

} // namespace opensu::library
