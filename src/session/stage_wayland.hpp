// stage_wayland — a Wayland connection to a Gamescope fork's socket that binds the globals its
// owner asks for (the fork's gamescope_windows and gamescope_root_properties, the seat) and takes
// in their events without waiting. One per owner and thread; an owner reconnects it through
// `Reconnecting`.
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

struct wl_display;
struct wl_registry;
struct wl_registry_listener;
struct wl_seat;
struct gamescope_windows;
struct gamescope_root_properties;

namespace paintedwall::session {

class StageWayland {
  public:
    /// The fork's globals an owner binds.
    enum Global : std::uint8_t {
        Windows = 1U << 0U,
        RootProperties = 1U << 1U,
        Seat = 1U << 2U,
    };

    /// Connects to the Wayland display `display` (a socket name under XDG_RUNTIME_DIR) and binds
    /// `globals`. Throws std::runtime_error when it cannot connect or a global is not offered.
    StageWayland(const std::string& display, std::string_view purpose, std::uint8_t globals);
    ~StageWayland();

    StageWayland(const StageWayland&) = delete;
    StageWayland& operator=(const StageWayland&) = delete;
    StageWayland(StageWayland&&) = delete;
    StageWayland& operator=(StageWayland&&) = delete;

    /// Whether the connection failed, as when the stage's Gamescope ended.
    [[nodiscard]] bool lost() const noexcept;
    /// Takes in the events that have come and sends what was asked, without waiting.
    void dispatch();
    /// Sends what was asked and waits for the compositor to have handled it and answered.
    void roundtrip();

    [[nodiscard]] gamescope_windows* windows() const noexcept {
        return windows_;
    }
    [[nodiscard]] gamescope_root_properties* rootProperties() const noexcept {
        return rootProperties_;
    }
    [[nodiscard]] wl_seat* seat() const noexcept {
        return seat_;
    }

  private:
    static void global(void* data, wl_registry* registry, std::uint32_t name, const char* interface,
                       std::uint32_t version);
    static void globalRemove(void* data, wl_registry* registry, std::uint32_t name);
    void close() noexcept;

    static const wl_registry_listener registryListener;

    wl_display* display_;
    wl_registry* registry_{nullptr};
    std::uint8_t wanted_;
    gamescope_windows* windows_{nullptr};
    gamescope_root_properties* rootProperties_{nullptr};
    wl_seat* seat_{nullptr};
};

} // namespace paintedwall::session
