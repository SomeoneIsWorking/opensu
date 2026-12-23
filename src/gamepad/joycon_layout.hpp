// joycon_layout — Joy-Cons as ordinary pads. Linux's hid-nintendo gives each half one evdev device
// with Nintendo's USB ids: the left one its stick on ABS_X/ABS_Y, the d-pad as BTN_DPAD_*, L and
// ZL as BTN_TL/BTN_TL2, minus as BTN_SELECT, capture as BTN_Z and SL/SR as BTN_TR/BTN_TR2; the
// right one its stick on ABS_RX/ABS_RY, A/B/X/Y by place, R and ZR as BTN_TR/BTN_TR2, plus as
// BTN_START, Home as BTN_MODE and SL/SR as BTN_TL/BTN_TL2. Joined, the two halves are one pad and
// SL/SR are not read. Alone, a half is held sideways with its rail up: its stick is the left stick
// and its d-pad or face buttons the face buttons, turned a quarter, SL and SR its shoulders.
#pragma once

#include <cstdint>
#include <optional>

#include "pad_translator.hpp"

namespace opensu::gamepad {

enum class JoyConSide : std::uint8_t { Left, Right };

/// The half of a Joy-Con pair the evdev device with these ids is; nothing for anything else.
[[nodiscard]] std::optional<JoyConSide> joyConSideOf(std::uint16_t vendor, std::uint16_t product);

[[nodiscard]] constexpr JoyConSide otherHalf(JoyConSide side) {
    return side == JoyConSide::Left ? JoyConSide::Right : JoyConSide::Left;
}

/// What is held on one half of what splits a pair or joins two halves on a Switch, from the half's
/// own codes: SL and SR on its rail, and its L or R.
class JoyConHold {
  public:
    void take(JoyConSide side, const PadEvent& in);
    /// SL and SR together, which splits a joined pair.
    [[nodiscard]] bool rail() const noexcept {
        return sl_ && sr_;
    }
    /// L on a left half, R on a right one; both together join them.
    [[nodiscard]] bool shoulder() const noexcept {
        return shoulder_;
    }

  private:
    bool sl_{false};
    bool sr_{false};
    bool shoulder_{false};
};

class JoyConLayout {
  public:
    /// A left and a right half read as one pad.
    [[nodiscard]] static JoyConLayout joined();
    /// `side` alone, held sideways.
    [[nodiscard]] static JoyConLayout sideways(JoyConSide side);

    /// `in` from the `from` half in gamepad codes; nothing for an input the pad has no place for.
    [[nodiscard]] std::optional<PadEvent> map(JoyConSide from, const PadEvent& in) const;
    /// What the `from` half that reports `reports` adds to the pad.
    [[nodiscard]] PadCapabilities capabilities(JoyConSide from,
                                               const PadCapabilities& reports) const;

    [[nodiscard]] bool isJoined() const noexcept {
        return !alone_;
    }

  private:
    explicit JoyConLayout(std::optional<JoyConSide> alone) : alone_{alone} {
    }

    /// The half held sideways, or nothing when joined.
    std::optional<JoyConSide> alone_;
};

} // namespace opensu::gamepad
