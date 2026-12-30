#include "screen_mode.hpp"

#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstdint>
#include <format>
#include <fstream>
#include <functional>

#include <drm/drm.h>
#include <drm/drm_mode.h>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

namespace opensu::host {
namespace {

/// Below this a menu cannot be read on a TV, and no game here wants it.
constexpr int lowestHeight = 720;
constexpr std::uint32_t connectedStatus = 1;

class Card {
  public:
    explicit Card(const std::filesystem::path& device)
        : handle_{open(device.c_str(), O_RDWR | O_CLOEXEC)} {
    }
    Card(const Card&) = delete;
    Card& operator=(const Card&) = delete;
    Card(Card&&) = delete;
    Card& operator=(Card&&) = delete;
    ~Card() {
        if (handle_ >= 0) {
            close(handle_);
        }
    }

    /// The modes of `connector`, as the kernel last read them.
    [[nodiscard]] std::vector<drm_mode_modeinfo> modes(std::uint32_t connector) const {
        drm_mode_get_connector asked{};
        asked.connector_id = connector;
        if (!ask(asked) || asked.connection != connectedStatus) {
            return {};
        }
        std::vector<drm_mode_modeinfo> modes(asked.count_modes);
        drm_mode_get_connector filled{};
        filled.connector_id = connector;
        filled.count_modes = asked.count_modes;
        filled.modes_ptr = reinterpret_cast<std::uintptr_t>(modes.data());
        if (modes.empty() || !ask(filled)) {
            return {};
        }
        // A screen changed in between has another count, and more than fit are not written.
        modes.resize(filled.count_modes <= modes.size() ? filled.count_modes : 0);
        return modes;
    }

  private:
    bool ask(drm_mode_get_connector& asked) const {
        int result = -1;
        do {
            result = ioctl(handle_, DRM_IOCTL_MODE_GETCONNECTOR, &asked);
        } while (result != 0 && (errno == EINTR || errno == EAGAIN));
        return result == 0;
    }

    int handle_;
};

/// The number `text` starts with, taken off it with the `end` after it; nothing when it is none.
std::optional<int> taken(std::string_view& text, std::string_view end) {
    int number = 0;
    const auto [rest, error] = std::from_chars(text.data(), text.data() + text.size(), number);
    if (error != std::errc{} || number <= 0) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(rest - text.data()));
    if (!text.starts_with(end)) {
        return std::nullopt;
    }
    text.remove_prefix(end.size());
    return number;
}

} // namespace

std::string label(const ScreenMode& mode) {
    return std::format("{} x {} at {} Hz", mode.width, mode.height, mode.hz);
}

std::string spelling(const ScreenMode& mode) {
    return std::format("{}x{}@{}", mode.width, mode.height, mode.hz);
}

std::optional<ScreenMode> screenModeSpelled(std::string_view text) {
    const std::optional<int> width = taken(text, "x");
    const std::optional<int> height = width ? taken(text, "@") : std::nullopt;
    const std::optional<int> hz = height ? taken(text, "") : std::nullopt;
    if (!hz || !text.empty()) {
        return std::nullopt;
    }
    return ScreenMode{*width, *height, *hz};
}

std::vector<ScreenMode> modesOf(const std::filesystem::path& connector,
                                const std::filesystem::path& devices) {
    std::uint32_t id = 0;
    std::ifstream{connector / "connector_id"} >> id;
    const std::string folder = connector.filename().string();
    if (id == 0) {
        return {};
    }
    std::vector<ScreenMode> modes;
    for (const drm_mode_modeinfo& mode :
         Card{devices / folder.substr(0, folder.find('-'))}.modes(id)) {
        // Gamescope takes no 4096 x 2160, a cinema size a TV stretches.
        const bool cinema = mode.hdisplay == 4096 && mode.vdisplay == 2160;
        if ((mode.flags & DRM_MODE_FLAG_INTERLACE) == 0 && !cinema &&
            mode.vdisplay >= lowestHeight) {
            modes.push_back({mode.hdisplay, mode.vdisplay, static_cast<int>(mode.vrefresh)});
        }
    }
    std::ranges::sort(modes, std::greater{});
    const auto again = std::ranges::unique(modes);
    modes.erase(again.begin(), again.end());
    return modes;
}

} // namespace opensu::host
