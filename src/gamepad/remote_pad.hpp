// remote_pad — a pad on another openSU, played here: a virtual pad of openSU's own, set
// to each state the other side reports as a whole (buttons held, sticks, triggers' travel) through
// that side's mapping for the game (`ForwardMap`), applied as a pad held here applies its own
// (`PadTranslator`). Only what changed is written. A state's Guide, quick settings and back buttons
// reach the game only as what the mapping makes of them: Guide alone belongs to the openSU it is
// pressed on. On a DualShock 4 the other side's motion plays too, and at rest the
// pad stops turning.
#pragma once

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <thread>
#include <utility>
#include <vector>

#include "pad_translator.hpp"
#include "virtual_pad.hpp"

namespace opensu::gamepad {

/// A pad as it stands: the controls held (bit `Button` value), the sticks on `virtualStick`'s
/// scale and the triggers on `virtualTrigger`'s.
struct PadSnapshot {
    std::uint32_t buttons{0};
    Sticks sticks;
    std::int32_t leftTrigger{0};
    std::int32_t rightTrigger{0};

    [[nodiscard]] bool holds(Button button) const noexcept {
        return (buttons >> static_cast<unsigned>(button) & 1U) != 0;
    }
};

class RemotePad {
  public:
    /// Plays `seat`: when `lent`, a pad lent by this openSU's own pads, which answer its rumble;
    /// otherwise one made for this player, whose rumble it answers itself. With no seat it creates
    /// an Xbox pad and answers its rumble; throws `std::system_error` when uinput is unavailable.
    explicit RemotePad(const std::shared_ptr<VirtualPad>& seat, bool lent = true);

    /// Plays the pad with `map` from now on, a modifier alone a tap for `holdDelay`.
    void setMapping(ForwardMap map, std::chrono::milliseconds holdDelay);
    /// Takes the virtual pad to `pad`.
    void follow(const PadSnapshot& pad);
    /// Gives a DualShock 4 the other side's motion; a pad of Xbox kind has none.
    void move(const Motion& motion);
    /// Takes it back to rest, its motion still.
    void rest();
    /// What the game asked of the pad's motors since the last call, oldest first; always empty
    /// on a lent pad, whose own pads play it. Any thread.
    [[nodiscard]] std::vector<Rumble> takeRumble();
    /// The virtual pad's evdev node.
    [[nodiscard]] const std::filesystem::path& node() const noexcept {
        return pad_->node();
    }
    /// The virtual pad it plays, for the player here to take over.
    [[nodiscard]] const std::shared_ptr<VirtualPad>& pad() const noexcept {
        return pad_;
    }

  private:
    std::shared_ptr<VirtualPad> pad_;
    /// The other side's pad as a pad that reads like the virtual one, through the mapping.
    PadTranslator translator_;
    /// The buttons its chords start with.
    std::set<Button> modifiers_;
    /// The state given to the translator last, by (type, code).
    std::map<std::pair<std::uint16_t, std::uint16_t>, std::int32_t> state_;
    /// The motion given last, while there was one.
    std::optional<Motion> motion_;
    /// On a pad of its own, answers each effect the game uploads or erases: the kernel holds the
    /// game's thread until it is answered, up to 30 s, and a game reads its pad on that thread.
    /// What they asked of the motors goes to `rumble_` for remote play to carry to the player.
    std::mutex rumbleMutex_;
    std::vector<Rumble> rumble_;
    std::jthread answering_;
};

} // namespace opensu::gamepad
