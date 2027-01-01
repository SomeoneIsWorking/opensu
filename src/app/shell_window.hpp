// shell_window — the shell's SDL window on gpu2d: the window and GPU device, the canvas the shell
// draws on, a frame to the window or to an offscreen target, and the window's events as the
// frame's keyboard, pointer, resize and close. Keys, text and pointer events injected over the
// control channel are posted to the same event queue, so they reach the shell exactly as the
// keyboard's and mouse's do.
#pragma once

#include <utility>

#include <atomic>
#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <optional>
#include <string>
#include <vector>

#include <SDL3/SDL_events.h>
#include <SDL3/SDL_scancode.h>

#include "gpu2d/canvas.hpp"
#include "gpu2d/gpu_window.hpp"
#include "gpu2d/image/bitmap.hpp"
#include "gpu2d/render_target.hpp"
#include "gpu2d/surface.hpp"
#include "gpu2d/ui/widget.hpp"

#include "display/output.hpp"
#include "display/scale.hpp"
#include "display/vblank_clock.hpp"
#include "input/key_names.hpp"
#include "input/keyboard_bindings.hpp"
#include "input/remote_ok.hpp"
#include "pointer_lead.hpp"
#include "touch/touch_surface.hpp"
#include "ui/paint.hpp"

namespace opensu::app {

/// The pointer as one frame saw it.
struct PointerFrame {
    /// The pointer inside the window, or nothing.
    std::optional<ui::Point> point;
    /// How far it moved since the last frame.
    ui::Point delta{};
    /// The same in the mouse's own counts, as a held pointer moves too (`holdPointer`).
    ui::Point counts{};
    /// Wheel notches this frame: positive is away from the player.
    float wheel{};
    /// Buttons that went down this frame.
    bool left{false};
    bool right{false};
    bool middle{false};
    /// Buttons held as the frame ends: bit 0 left, 1 middle, 2 right.
    std::uint8_t held{0};
    /// The primary button's or the finger's changes this frame, in order: true down, false up.
    std::vector<bool> primary;
    /// The pointer is a finger's: its latest event, this frame or before, came from SDL's touch
    /// mouse, so a finger held still keeps it.
    bool touch{false};
};

class ShellWindow {
  public:
    struct Options {
        std::string title;
        /// The size: dp for a window on a display, pixels for a hidden one.
        int width{};
        int height{};
        /// Unmapped and without vsync, for maintainer runs and still renders.
        bool hidden{false};
        /// Where the display's pixels per dp come from.
        display::ScaleSource scale;
        /// A television's screen, whatever SDL calls it.
        bool television{false};
        /// A window of a Wayland desktop: Wayland first, so a scaled screen is drawn at its own
        /// pixels rather than stretched from Xwayland's.
        bool waylandDesktop{false};
        /// An event was pushed; called on the thread that pushed it.
        std::function<void()> heard{};
    };

    /// The loop while Android has the app in the background: it goes on, turns a few times a second
    /// to hear a game in front, or stops until the next event.
    enum class Behind : std::uint8_t { Turns, Listens, Stops };

    /// Records a frame into a target on the canvas.
    using Draw = std::function<void(gpu2d::Canvas& canvas, const gpu2d::Surface& target)>;

    /// Leaves it to `pollEvents` whether the loop stops while Android has openSU in the background.
    /// SDL reads it once, as its first subsystem starts: call it before anything starts one.
    static void keepTurningInBackground();

    /// Opens the window, its GPU device and the canvas; throws gpu2d::GpuError when it cannot.
    explicit ShellWindow(const Options& options);
    ~ShellWindow();
    ShellWindow(const ShellWindow&) = delete;
    ShellWindow& operator=(const ShellWindow&) = delete;
    ShellWindow(ShellWindow&&) = delete;
    ShellWindow& operator=(ShellWindow&&) = delete;

    [[nodiscard]] SDL_GPUDevice& device() const noexcept {
        return window_.device();
    }
    /// Whether what the window leaves clear shows what lies below it.
    [[nodiscard]] bool translucent() const noexcept {
        return window_.translucent();
    }
    /// Whether the device samples pictures in other memory: a DMA-BUF, or an IOSurface on a Mac
    /// (`gpu2d::ImportedPicture`).
    [[nodiscard]] bool importsPictures() const noexcept {
        return window_.importsPictures();
    }
    [[nodiscard]] gpu2d::PixelSize size() const {
        return window_.pixelSize();
    }
    /// Whether the desktop gives this window the keyboard: the pointer is the player's here, and
    /// on a desktop the pads are the shell's (`PadOwner`).
    [[nodiscard]] bool hasFocus() const;
    /// The X11 window id, which Gamescope's overlay property names.
    [[nodiscard]] std::uint64_t x11Window() const {
        return window_.x11Window();
    }
    /// The NSWindow on macOS, null elsewhere.
    [[nodiscard]] void* cocoaWindow() const;
    /// The size and refresh rate of the monitor the window is on.
    [[nodiscard]] std::optional<display::Output> output() const;

    /// Covers the window's monitor, fullscreen; returns the size it now has.
    gpu2d::PixelSize fillMonitor();
    /// Maps or unmaps the window.
    void setShown(bool shown);
    /// Puts the window in front and gives it the focus, restoring it when it was lowered.
    void raise();
    /// Minimizes the window, so whatever is behind it comes to the front.
    void lower();

    /// Takes the window's events since the last call; true when the OS asked openSU to quit
    /// among them (⌘Q, a stop signal). `behind` is how the loop goes on while Android has the app
    /// in the background.
    [[nodiscard]] bool pollEvents(Behind behind);
    /// Whether the player touched the machine this frame through the window: a key, a finger or the
    /// mouse, but nothing posted here.
    [[nodiscard]] bool touched() const noexcept {
        return touched_;
    }
    /// Whether a key, a mouse button or a finger is down.
    [[nodiscard]] bool held() const noexcept {
        return !keysHeld_.empty() || pointerHeld_ != 0;
    }
    /// Forgets what went down, moved or was typed this frame; what let go stays.
    void dropPresses();
    /// Whether the window's own close (its close button, Alt+F4) was asked since the last call.
    [[nodiscard]] bool takeWindowClose() noexcept {
        return std::exchange(windowClose_, false);
    }
    /// The SDL window, for the session that hides it.
    [[nodiscard]] SDL_Window* sdlWindow() const noexcept;
    /// The keyboard and text the last `pollEvents` gave.
    [[nodiscard]] const input::KeyFrame& keys() const noexcept {
        return keys_;
    }
    /// Every physical key held now, as SDL's scancodes (USB HID usages), oldest first.
    [[nodiscard]] const std::vector<std::uint8_t>& keysHeld() const noexcept {
        return keysHeld_;
    }
    /// The pointer as the last `pollEvents` left it.
    [[nodiscard]] const PointerFrame& pointer() const noexcept {
        return pointer_;
    }
    /// Keeps the screen from dimming and the machine from idling to sleep while a game is played,
    /// or leaves both to the system; a pad's presses are not activity the desktop sees.
    void keepScreenOn(bool on);
    /// Holds the pointer in the window, hidden, so it reports only motion (`PointerFrame::counts`),
    /// or lets it go.
    void holdPointer(bool held);
    /// Shows the mouse pointer over the window or hides it.
    void showPointer(bool shown);
    /// The system's own Back (Android's gesture or button) came this frame.
    [[nodiscard]] bool systemBack() const noexcept {
        return systemBack_;
    }
    /// What OK on a TV remote says now, once each.
    [[nodiscard]] input::RemoteOk::Said takeRemoteOk() noexcept {
        return remoteOk_.take(std::chrono::steady_clock::now());
    }
    /// A TV remote's Menu key went down this frame.
    [[nodiscard]] bool remoteMenu() const noexcept {
        return remoteMenu_;
    }
    /// On a television, whether the keys of this frame were all ones a remote has too (the arrows).
    [[nodiscard]] bool sharedKeysOnly() const noexcept {
        return television_ && !otherKeys_;
    }
    /// What the fingers did this frame, oldest first.
    [[nodiscard]] const std::vector<touch::Finger>& fingers() const noexcept {
        return fingers_;
    }
    /// Whether this machine has a touchscreen.
    [[nodiscard]] bool hasTouchscreen() const noexcept;
    /// The window as an on-screen pad covers it.
    [[nodiscard]] touch::WindowSurface touchSurface();
    /// Pixels in from each edge the interface keeps clear of (`contentInsets`, on a television no
    /// less than its title-safe margin: `titleSafe`).
    [[nodiscard]] gpu2d::ui::Insets contentInsets() const;
    /// Whether this is an Android TV.
    [[nodiscard]] bool television() const noexcept {
        return television_;
    }
    /// Whether the system has an on-screen keyboard (Android's) a text field can ask for.
    [[nodiscard]] bool hasScreenKeyboard() const noexcept;
    /// Takes typed text while `typing`, on the system's on-screen keyboard when `screenKeyboard`.
    /// Off, the window asks for no text: on Wayland text input is what calls up the desktop's
    /// own on-screen keyboard.
    void takeText(bool typing, bool screenKeyboard);
    /// The system's on-screen keyboard was put away this frame, by the player or the system.
    [[nodiscard]] bool screenKeyboardHidden() const noexcept {
        return screenKeyboardHidden_;
    }
    /// The system clipboard's text; empty when it holds none.
    [[nodiscard]] std::string clipboard() const;
    /// Puts `text` on the system clipboard.
    void setClipboard(const std::string& text);
    /// Posts `combo` to the event queue as the keyboard presses it: down in one frame, up in the
    /// next, after whatever was posted before it.
    void press(input::Combo combo);
    /// Posts `text` to the event queue as the keyboard types it, after whatever was posted before.
    void type(std::string text);
    /// Posts the mouse moving to `at` in window pixels.
    void movePointer(ui::Point at);
    /// Posts the mouse moving by `counts` and staying where it is, as a held pointer's motion.
    void nudgePointer(ui::Point counts);
    /// Posts the mouse's `button` (an `SDL_BUTTON_*`) going down or up at `at`.
    void pressPointer(ui::Point at, std::uint8_t button, bool down);
    /// The posted mouse is gone from the window: the next frame's pointer leaves, unless SDL's
    /// own mouse is over it.
    void leavePointer();
    /// Posts what SDL makes of a finger's tap at `at`.
    void tapPointer(ui::Point at);
    /// Posts one finger touching, sliding to or lifting at `at`, and the mouse SDL makes of it.
    void postFinger(ui::Point at, touch::Finger::Phase phase);
    /// Posts the wheel turning `notches` at `at`, positive away from the player, and `sideways`,
    /// positive to the right.
    void turnWheel(ui::Point at, float notches, float sideways);

    /// Pixels per dp of the display the window is on (`display::DisplayScale`).
    [[nodiscard]] float displayDp();
    /// The session moved to another screen, whose scale may differ at the same size.
    void screenChanged() noexcept {
        scale_.screenChanged();
    }

    /// The window's new size, once per resize.
    [[nodiscard]] std::optional<gpu2d::PixelSize> takeResize() noexcept;
    /// Whether the app came back to the foreground (Android's resume), once per return.
    [[nodiscard]] bool takeForeground() noexcept;
    /// Whether Android has the app in the background, where it has no surface to draw on.
    [[nodiscard]] bool inBackground() const noexcept {
        return background_;
    }

    /// A frame `present` submitted: when, and whether the window had a surface to draw it into.
    /// A hidden window draws into an offscreen target of its size, so a maintainer run does the
    /// frame work the shown one does.
    struct Presented {
        /// When the pass began asking for the window's image, got it, and submitted.
        std::chrono::steady_clock::time_point began;
        std::chrono::steady_clock::time_point acquired;
        std::chrono::steady_clock::time_point submitted;
        bool drawn{false};
    };
    /// How often the shell presents unless told otherwise.
    static constexpr int shellHz = 60;
    /// The mouse of the events the control channel posts, which move it with or without focus.
    static constexpr SDL_MouseID postedMouse = 0x506f7374;
    /// The keyboard of the keys it posts.
    static constexpr SDL_KeyboardID postedKeyboard = 0x506f7374;
    /// Draws one frame into the window and presents it, at most one each `presentEvery`.
    Presented present(const Draw& draw);
    /// Takes in what the system has for SDL's queue; whether an event waits there.
    [[nodiscard]] static bool pending();
    /// The least time between two presents.
    [[nodiscard]] std::chrono::nanoseconds frameInterval() const noexcept {
        return interval_;
    }
    /// Presents at most one frame each `interval` from now on.
    void presentEvery(std::chrono::nanoseconds interval) noexcept {
        interval_ = interval;
    }
    /// The swapchain waits for the display and `presentEvery` asks no less often, so `pace` adds no
    /// sleep of its own: two clocks beside each other drift, and a frame then misses its vsync. Not
    /// while the window is occluded, whose presents macOS does not hold to the display.
    [[nodiscard]] bool displayPaces() const;
    /// The vblank to choose the next present's picture by, on a display refreshing every `refresh`:
    /// from when the display showed the presents before, where the display paces and the driver
    /// says so; now elsewhere. The presents are watched from the first call on.
    [[nodiscard]] std::chrono::steady_clock::time_point
    nextVblank(std::chrono::nanoseconds refresh);
    /// When to draw a picture due at `due` (`display::VblankClock::drawAt`), watching the presents
    /// as `nextVblank` does; `due` itself where no vblanks are seen.
    [[nodiscard]] std::chrono::steady_clock::time_point
    drawAt(std::chrono::steady_clock::time_point due, std::chrono::nanoseconds refresh);
    /// The vblank a generated picture planned for `planned` shows from
    /// (`display::VblankClock::nearest`); `planned` itself where no vblanks are seen.
    [[nodiscard]] std::chrono::steady_clock::time_point
    vblankNear(std::chrono::steady_clock::time_point planned, std::chrono::nanoseconds refresh);
    /// Whether `nextVblank` goes by vblanks the display showed, not by the clock.
    [[nodiscard]] bool seesVblanks() const;
    /// Stops watching the presents.
    void leaveVblanks();
    /// Draws one frame the window's size into an offscreen target and reads it back
    /// (premultiplied RGBA).
    [[nodiscard]] gpu2d::image::Bitmap render(const Draw& draw);

  private:
    /// A key combination or text waiting to be posted.
    struct Stroke {
        /// Modifiers first, then the key.
        std::vector<SDL_Scancode> keys;
        std::string text;
    };

    /// Has the presents watched and the vblanks follow them; false where the display does not pace.
    bool followVblanks(std::chrono::nanoseconds refresh);
    /// Posts the next step of the oldest stroke: its keys down and its text, or its keys up.
    void postStroke();
    void postKey(SDL_Scancode key, bool down);
    void post(SDL_Event& event);
    /// Encodes the canvas's frame into `commands` and submits it.
    void submit(SDL_GPUCommandBuffer* commands);
    void handle(const SDL_Event& event);
    /// Whether `event` is the player's own touch: a key or button going down, a finger, a move.
    [[nodiscard]] static bool isTouch(const SDL_Event& event);
    /// The first event of a turn, after the wait `behind` asks for.
    [[nodiscard]] bool firstEvent(Behind behind, SDL_Event& event) const;
    /// Takes `event`, a key's on a television, when it is one only a remote has; `Back` is
    /// `systemBack`.
    bool takeRemoteKey(const SDL_KeyboardEvent& event);
    /// Waits out what is left of the frame's interval.
    void pace();
    /// Where a hidden window draws: an offscreen target the window's size.
    [[nodiscard]] gpu2d::Surface offscreen();

    gpu2d::GpuWindow window_;
    gpu2d::Canvas canvas_;
    bool hidden_;
    /// An Android TV, which may show less than the whole picture.
    bool television_;
    std::optional<gpu2d::RenderTarget> offscreen_;
    input::KeyFrame keys_;
    bool touched_{false};
    std::vector<std::uint8_t> keysHeld_;
    std::vector<touch::Finger> fingers_;
    PointerFrame pointer_;
    bool pointerLocked_{false};
    bool pointerShown_{true};
    /// The mouse's buttons held, as `PointerFrame::held`; kept across frames.
    std::uint8_t pointerHeld_{0};
    /// Whether a finger leads the pointer, as `PointerFrame::touch`; kept across frames.
    PointerLead lead_;
    /// Where a posted mouse or a finger last put the pointer, which SDL's mouse does not follow,
    /// until `leavePointer` or the mouse moves: the pointer's place in frames that post nothing.
    std::optional<ui::Point> posted_;
    std::optional<gpu2d::PixelSize> resized_;
    display::DisplayScale scale_;
    display::VblankClock vblanks_;
    /// SDL hands app lifecycle events only to watchers, on whichever thread sends them.
    static bool watchLifecycle(void* self, SDL_Event* event);
    std::atomic<bool> foreground_{false};
    std::function<void()> heard_;
    std::atomic<bool> background_{false};
    /// Strokes to post; the front one's keys are down while `strokeDown_`. Its text stays here
    /// until the event naming it was taken.
    std::deque<Stroke> strokes_;
    bool strokeDown_{false};
    /// The OS asked openSU to quit among the last poll's events.
    bool closeAsked_{false};
    bool windowClose_{false};
    bool systemBack_{false};
    input::RemoteOk remoteOk_;
    bool remoteMenu_{false};
    /// A key no remote has went down or up this frame, or text was typed.
    bool otherKeys_{false};
    bool typing_{false};
    bool screenKeyboard_{false};
    bool screenKeyboardHidden_{false};
    std::chrono::steady_clock::time_point nextFrame_{std::chrono::steady_clock::now()};
    std::chrono::nanoseconds interval_{std::chrono::nanoseconds{std::chrono::seconds{1}} / shellHz};
};

} // namespace opensu::app
