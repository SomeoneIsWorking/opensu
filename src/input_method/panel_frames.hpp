// panel_frames — when the keyboard panel draws: only when what it shows has changed and the
// compositor has shown its last frame. A hidden panel's frame is never shown, so while hidden the
// panel draws at most the one frame it is waiting on, and while unchanged it draws none.
#pragma once

namespace opensu::input_method {

class PanelFrames {
  public:
    /// What the panel shows changed.
    void change() noexcept {
        changed_ = true;
    }
    /// The compositor showed the last frame drawn.
    void shown() noexcept {
        waiting_ = false;
    }
    /// The frame `take` allowed was not drawn (no swapchain image): it is still owed.
    void missed() noexcept {
        changed_ = true;
        waiting_ = false;
    }
    /// Whether to draw now; the frame drawn is then waited on until it is shown.
    [[nodiscard]] bool take() noexcept {
        if (!changed_ || waiting_) {
            return false;
        }
        changed_ = false;
        waiting_ = true;
        return true;
    }

  private:
    /// The first frame is owed: nothing is on the surface yet.
    bool changed_{true};
    bool waiting_{false};
};

} // namespace opensu::input_method
