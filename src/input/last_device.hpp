// last_device — which device produced the shell's most recent real input, so prompts can name the
// controller's buttons or the keyboard's keys, the shell follows a pointer while one leads, and
// touch controls show while a finger does; and how many inputs came, so the loop knows the player
// is there.
#pragma once

#include <cstdint>
#include <string_view>

#include "gamepad/event.hpp"

namespace opensu::input {

enum class Device : std::uint8_t {
    Pad,
    KeyboardMouse,
    /// A finger on the screen; prompts show the controller's buttons.
    Touch,
    /// A TV remote: arrows, OK and Back.
    Remote,
};

class LastDevice {
  public:
    /// `start` is taken as the latest input until any comes.
    explicit LastDevice(Device start = Device::Pad) noexcept
        : current_{start}, pointing_{start == Device::Touch} {
    }

    [[nodiscard]] Device current() const noexcept {
        return current_;
    }
    /// Whether the latest input was a mouse or a finger, which the shell follows.
    [[nodiscard]] bool pointing() const noexcept {
        return pointing_;
    }
    /// Whether the latest input was a finger, which has no B or Guide: the touch controls show.
    [[nodiscard]] bool touching() const noexcept {
        return current_ == Device::Touch;
    }
    /// Whether it has the buttons that step between tabs, which a pointer and a TV remote have not.
    [[nodiscard]] bool stepsTabs() const noexcept {
        return !pointing_ && current_ != Device::Remote;
    }
    /// How many inputs came so far.
    [[nodiscard]] std::uint64_t inputs() const noexcept {
        return inputs_;
    }
    /// How many of them were pad buttons, which the desktop does not see.
    [[nodiscard]] std::uint64_t padInputs() const noexcept {
        return padInputs_;
    }

    /// A pad's event. Only a button change counts; a pad connecting or leaving is not input, and a
    /// stick below the pad translator's threshold never becomes a button event.
    void notePad(const gamepad::Event& event) noexcept;

    /// A key press or release.
    void noteKey() noexcept {
        current_ = Device::KeyboardMouse;
        pointing_ = false;
        ++inputs_;
    }

    /// A volume key: the player is there, but the machine's own volume buttons are no keyboard.
    void noteVolume() noexcept {
        ++inputs_;
    }

    /// A TV remote's key.
    void noteRemote() noexcept {
        current_ = Device::Remote;
        pointing_ = false;
        ++inputs_;
    }

    /// Keys a remote and a keyboard both have (the arrows), on a television: the keyboard's while
    /// one was used last, else the remote's.
    void noteSharedKey() noexcept {
        if (current_ == Device::KeyboardMouse) {
            noteKey();
        } else {
            noteRemote();
        }
    }

    /// The pointer this frame: how far it moved, whether a button went down or came up, and
    /// whether a finger drove it. A still pointer is not input.
    void notePointer(float dx, float dy, bool button, bool touch) noexcept;

  private:
    Device current_{Device::Pad};
    bool pointing_{false};
    std::uint64_t inputs_{0};
    std::uint64_t padInputs_{0};
};

/// The device as the control channel's `/state` spells it: "pad", "keyboard", "touch" or "remote".
[[nodiscard]] std::string_view name(Device device) noexcept;

} // namespace opensu::input
