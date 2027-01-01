// pointer_lead — whether the window's pointer is a finger's or a mouse's, by its latest event.
#pragma once

namespace opensu::app {

class PointerLead {
  public:
    /// A motion of `x`, `y`. One of nothing is the pointer put back as its hold ends, which a
    /// finger causes: the finger keeps the lead.
    void moved(bool finger, float x, float y) noexcept {
        if (finger || x != 0.0F || y != 0.0F) {
            finger_ = finger;
        }
    }

    void pressed(bool finger) noexcept {
        finger_ = finger;
    }

    [[nodiscard]] bool finger() const noexcept {
        return finger_;
    }

  private:
    bool finger_{false};
};

} // namespace opensu::app
