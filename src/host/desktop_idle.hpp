// desktop_idle — whether the player is away by the desktop's own reckoning: no input for as long
// as desktops wait before they dim the screen, the desktop's inhibitors counted.
#pragma once

#include <chrono>

namespace opensu::host {

/// How long without input KDE Plasma and GNOME wait by default before they dim the screen.
inline constexpr std::chrono::minutes dimsAfter{5};

class DesktopIdle {
  public:
    DesktopIdle() = default;
    virtual ~DesktopIdle() = default;
    DesktopIdle(const DesktopIdle&) = delete;
    DesktopIdle& operator=(const DesktopIdle&) = delete;
    DesktopIdle(DesktopIdle&&) = delete;
    DesktopIdle& operator=(DesktopIdle&&) = delete;

    /// Whether nobody has touched the machine for `dimsAfter`; takes in the desktop's news
    /// without waiting.
    [[nodiscard]] virtual bool away() = 0;
};

} // namespace opensu::host
