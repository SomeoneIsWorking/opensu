#include "window_focus.hpp"

#include <algorithm>
#include <iterator>

namespace opensu::session {

std::vector<FocusableWindow> parseFocusable(std::span<const std::uint32_t> values) {
    std::vector<FocusableWindow> windows;
    for (std::size_t i = 0; i + 2 < values.size(); i += 3) {
        windows.push_back(FocusableWindow{values[i], values[i + 1],
                                          static_cast<launch::ProcessId>(values[i + 2])});
    }
    return windows;
}

std::vector<FocusableWindow> ownedBy(const std::vector<FocusableWindow>& windows,
                                     const std::vector<launch::ProcessId>& pids) {
    std::vector<FocusableWindow> owned;
    std::ranges::copy_if(windows, std::back_inserter(owned), [&pids](const FocusableWindow& one) {
        return std::ranges::find(pids, one.pid) != pids.end();
    });
    return owned;
}

display::FocusedWindow describeFocus(std::uint64_t window,
                                     const std::vector<FocusableWindow>& focusable) {
    display::FocusedWindow focused{.window = window};
    const auto found = std::ranges::find(focusable, window, &FocusableWindow::window);
    if (window != 0 && found != focusable.end()) {
        focused.appId = found->appId;
        focused.pid = found->pid;
    }
    return focused;
}

} // namespace opensu::session
