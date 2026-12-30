// joypad — the pads and the keyboard as RetroPads, with one fixed mapping: their buttons
// (RETRO_DEVICE_JOYPAD), positions following the Xbox layout (A bottom is libretro's B) so every
// core sees the same buttons, and their two sticks (RETRO_DEVICE_ANALOG). For one player every
// source is port 0; for more, each pad takes the lowest free port when it is first heard from and
// keeps it until it leaves, and the keyboard is port 0.
#pragma once

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <span>
#include <string>
#include <vector>

#include "gamepad/event.hpp"
#include "gamepad/pad_translator.hpp"
#include "port_input.hpp"

namespace opensu::retro {

/// The most ports a launch spreads pads over.
inline constexpr unsigned maxPlayers = 8;

/// A key and the RETRO_DEVICE_ID_JOYPAD_* it drives.
struct ButtonKey {
    int scancode{0};
    unsigned id{0};

    bool operator==(const ButtonKey&) const = default;
};

class Joypad final : public PortInput {
  public:
    /// The ports pads are spread over; at least one.
    explicit Joypad(unsigned players = 1);

    /// The RETRO_DEVICE_ID_JOYPAD_* a control drives, or nothing (Guide).
    [[nodiscard]] static std::optional<unsigned> idOf(gamepad::Button button);
    /// The control that drives RETRO_DEVICE_ID_JOYPAD_* `id`, or nothing.
    [[nodiscard]] static std::optional<gamepad::Button> buttonOf(unsigned id);
    /// The RETRO_DEVICE_ID_JOYPAD_* an SDL scancode drives, or nothing.
    [[nodiscard]] std::optional<unsigned> idOfKey(int scancode) const;
    /// The letters drive `keys` alone, in place of a console pad's buttons.
    void letterKeys(std::vector<ButtonKey> keys);

    /// A press, release or pad leaving from the pads' reader.
    void apply(const gamepad::Event& event);
    /// The pad named `source` holds `held` alone: what it held before is let go.
    void hold(const std::string& source, std::span<const gamepad::Button> held);
    /// A key going down or up, by SDL scancode.
    void key(int scancode, bool down);
    /// Where the sticks of the pad named `source` stand now.
    void sticks(const std::string& source, const gamepad::Sticks& sticks);

    [[nodiscard]] std::int16_t state(unsigned port, unsigned id) const override;
    /// Of the port's pads, the one furthest from centre.
    [[nodiscard]] std::int16_t analog(unsigned port, unsigned index, unsigned id) const override;
    /// The port `source` plays on, or nothing when every port is taken.
    [[nodiscard]] std::optional<unsigned> portOf(const std::string& source) const;
    /// The pad last played on `port`; empty when none was, or it left.
    [[nodiscard]] std::string lastOn(unsigned port) const;

  private:
    static constexpr std::size_t buttons = 16;

    [[nodiscard]] std::uint16_t mask(unsigned port) const;
    /// `source`'s port, given to it now when it has none.
    std::optional<unsigned> join(const std::string& source);
    void release(const std::string& source);

    /// `source` was just played on its port.
    void played(const std::string& source);

    unsigned players_;
    /// The pad last played on each port.
    std::map<unsigned, std::string> last_;
    /// Each pad's port while there is more than one.
    std::map<std::string, unsigned, std::less<>> ports_;

    /// Presses per button per pad: a pad's hat and stick report the same direction separately.
    std::map<std::string, std::array<int, buttons>, std::less<>> pads_;
    std::map<std::string, gamepad::Sticks, std::less<>> sticks_;
    /// The letters' buttons; the arrows, Enter and Right Shift never change.
    std::vector<ButtonKey> letters_;
    std::array<bool, buttons> keys_{};
};

} // namespace opensu::retro
