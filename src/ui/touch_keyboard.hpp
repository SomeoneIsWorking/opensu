// touch_keyboard — the on-screen keyboard as fingers type on it over a running game: see-through
// keys along the bottom of the screen, or along its top after its handle was dragged there, with
// the game at its whole size behind them. It types the same letters as the pad's keyboard
// (`keyboard_letters`), any number of fingers at once: a key types as its finger lifts, or as the
// next finger lands, so a slip can be put right by sliding; Backspace and the arrows act at once
// and again while held. The line on its top shows what it typed, never the game's own text. Pure
// state, tested without a window; `touch_keyboard_painter` draws it.
#pragma once

#include <array>
#include <chrono>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "home_layout.hpp"
#include "input/keyboard_style.hpp"
#include "touch/touch_surface.hpp"

namespace opensu::ui {

enum class TouchKey : std::uint8_t {
    /// Types `TouchKeyPlace::plain`, or `capital` with Shift.
    Character,
    Space,
    Backspace,
    Enter,
    Escape,
    Tab,
    Left,
    Right,
    Up,
    Down,
    Shift,
    /// Letters, or digits and signs.
    Page,
    /// The next language.
    Language,
    /// Hands over to the system's own keyboard.
    System,
    /// Dragged, it moves the keyboard to the screen's other half.
    Handle,
    /// The typed line, which only shows.
    Line,
    /// Blanks the typed line, or shows it again.
    HideTyping,
    /// The size and see-through keys in the typed line's place.
    Settings,
    Smaller,
    Larger,
    Clearer,
    Fainter,
    Close,
};

/// One key and where it is, in pixels.
struct TouchKeyPlace {
    TouchKey key{TouchKey::Character};
    std::string_view plain{};
    std::string_view capital{};
    Rect at{};
};

struct TouchKeyboardLayout {
    Rect panel;
    /// Pixels per dp in it.
    float unit{};
    std::vector<TouchKeyPlace> keys;

    /// The key under a finger; null beside them. The gaps are the nearest key's.
    [[nodiscard]] const TouchKeyPlace* at(float x, float y) const noexcept;
};

/// A key a finger pressed.
struct TouchPress {
    TouchKey key{TouchKey::Character};
    /// What it types; empty for one that types nothing.
    std::string typed{};
};

class TouchKeyboard {
  public:
    using Clock = std::chrono::steady_clock;

    enum class Shift : std::uint8_t { Off, Once, Locked };
    enum class Page : std::uint8_t { Letters, Signs };

    /// How long a key is held before it repeats, and how often it then does.
    static constexpr std::chrono::milliseconds repeatDelay{400};
    static constexpr std::chrono::milliseconds repeatStep{50};
    /// Two presses of Shift within this lock it.
    static constexpr std::chrono::milliseconds lockWithin{350};
    /// How long a key stays filled in after its finger left.
    static constexpr std::chrono::milliseconds glow{120};

    /// The screen's part it may cover and pixels per finger dp.
    void setRoom(const Rect& room, float dp) noexcept;
    /// Whether there is a system keyboard to hand over to.
    void setSystemKeyboard(bool available) noexcept {
        system_ = available;
    }
    /// The size, how see-through it is and its language, which `system` is without one.
    void setChoice(const input::KeyboardChoice& choice, input::KeyboardLanguage system) noexcept;

    /// Up, in the top or bottom half, or where it last was.
    void open(std::optional<bool> top = {}) noexcept;
    void close() noexcept;
    [[nodiscard]] bool isOpen() const noexcept {
        return open_;
    }
    [[nodiscard]] TouchKeyboardLayout layout() const;

    /// Follows the fingers: the keys they pressed since the last call, in order.
    [[nodiscard]] std::vector<TouchPress> follow(std::span<const touch::Finger> fingers,
                                                 Clock::time_point now);
    /// What was typed is echoed, or its last character goes.
    void echo(std::string_view typed);
    void echoErase() noexcept;
    void clearTyped() noexcept {
        typed_.clear();
    }

    [[nodiscard]] const std::string& typed() const noexcept {
        return typed_;
    }
    [[nodiscard]] bool hidesTyping() const noexcept {
        return hidden_;
    }
    [[nodiscard]] Shift shift() const noexcept {
        return shift_;
    }
    [[nodiscard]] Page page() const noexcept {
        return page_;
    }
    [[nodiscard]] bool settingsOpen() const noexcept {
        return settings_;
    }
    [[nodiscard]] bool top() const noexcept {
        return top_;
    }
    [[nodiscard]] input::KeyboardLanguage language() const noexcept;
    [[nodiscard]] const input::KeyboardChoice& choice() const noexcept {
        return choice_;
    }
    /// Whether `place` is pressed, or was a moment before `now`.
    [[nodiscard]] bool lit(const TouchKeyPlace& place, Clock::time_point now) const noexcept;
    /// Whether a finger is on it now, when its letter shows above the finger.
    [[nodiscard]] bool held(const TouchKeyPlace& place) const noexcept;
    /// What it shows now, but for the frame's time.
    [[nodiscard]] std::uint64_t print() const;
    /// Whether it changes by itself soon: a key glows or repeats.
    [[nodiscard]] bool moving() const noexcept;

  private:
    struct Hold {
        std::uint64_t finger{};
        TouchKeyPlace place{};
        /// It has done what it does: a key that acts as it goes down.
        bool done{false};
        Clock::time_point next{};
        /// Where the handle was taken.
        float from{};
    };
    /// A key still filled in after its finger left.
    struct Glow {
        TouchKeyPlace place{};
        Clock::time_point until{};
    };

    [[nodiscard]] float unit() const noexcept;
    void press(const TouchKeyPlace& place, Clock::time_point now, std::vector<TouchPress>& out);
    void let(Hold& hold, Clock::time_point now, std::vector<TouchPress>& out);

    Rect room_;
    float dp_{1.0F};
    bool system_{false};
    input::KeyboardChoice choice_;
    input::KeyboardLanguage systemLanguage_{input::KeyboardLanguage::English};
    bool open_{false};
    bool top_{false};
    float dragged_{0.0F};
    Shift shift_{Shift::Off};
    Clock::time_point shifted_{};
    Page page_{Page::Letters};
    bool settings_{false};
    bool hidden_{false};
    std::string typed_;
    std::vector<Hold> holds_;
    std::vector<Glow> glows_;
};

} // namespace opensu::ui
