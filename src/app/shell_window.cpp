#include "shell_window.hpp"

#include <algorithm>
#include <utility>

#include <SDL3/SDL_clipboard.h>
#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_keyboard.h>
#include <SDL3/SDL_mouse.h>
#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_system.h>
#include <SDL3/SDL_timer.h>
#include <SDL3/SDL_touch.h>
#include <SDL3/SDL_video.h>

#include "gpu2d/gpu_error.hpp"
#include "gpu2d/render_target.hpp"

#include "content_insets.hpp"
#include "display/output.hpp"
#include "display/window_size.hpp"
#include "lucent/log.h"
#include "remote_key.hpp"
#include "sdl_keys.hpp"
#include "title_safe.hpp"
#include "touch/sdl_touch.hpp"

namespace opensu::app {
namespace {

/// `button`'s bit in `PointerFrame::held`, none for a button past the third.
unsigned heldBit(std::uint8_t button) {
    switch (button) {
    case SDL_BUTTON_LEFT:
        return 1U;
    case SDL_BUTTON_MIDDLE:
        return 2U;
    case SDL_BUTTON_RIGHT:
        return 4U;
    default:
        return 0U;
    }
}

/// The layout is computed from the window's size, but a window on a display smaller than this
/// crowds it, in dp.
constexpr display::Size minimumSize{.width = 960, .height = 600};
/// How long a game waits at most until the shell behind it hears it.
constexpr std::int32_t listensEveryMs = 250;

/// Sizes a window on a display in dp, so a scaled desktop gives the layouts the room a plain one
/// does: `dp` and the minimum by the display's content scale, inside its usable area.
void sizeInDp(SDL_Window* window, display::Size dp) {
    const SDL_DisplayID on = SDL_GetDisplayForWindow(window);
    const float scale = SDL_GetDisplayContentScale(on);
    SDL_Rect usable{};
    if (!SDL_GetDisplayUsableBounds(on, &usable)) {
        usable = SDL_Rect{};
    }
    const display::Size opened = display::windowOn(dp, scale, {usable.w, usable.h});
    const display::Size least = display::windowOn(minimumSize, scale, opened);
    SDL_SetWindowMinimumSize(window, least.width, least.height);
    lucent::info("shell", "window of {}x{} dp opens {}x{} on a display of {} per dp, {}x{} usable",
                 dp.width, dp.height, opened.width, opened.height, scale, usable.w, usable.h);
    if (opened.width == dp.width && opened.height == dp.height) {
        return;
    }
    SDL_SetWindowSize(window, opened.width, opened.height);
    SDL_SetWindowPosition(window, SDL_WINDOWPOS_CENTERED_DISPLAY(on),
                          SDL_WINDOWPOS_CENTERED_DISPLAY(on));
    SDL_SyncWindow(window);
}

/// A hidden window is on no screen: nothing scales it and no connector is its own.
display::ScaleSource scaleSource(const ShellWindow::Options& options) {
    display::ScaleSource source = options.scale;
    if (options.hidden) {
        source.unscaled = true;
        source.connector = false;
    }
#ifdef SDL_PLATFORM_ANDROID
    // A phone's density leaves less than the layouts need; a television is read from afar.
    if (!SDL_IsTV()) {
        source.leastShortSideDp = static_cast<float>(minimumSize.height);
    }
#endif
    return source;
}

gpu2d::WindowOptions windowOptions(const ShellWindow::Options& options) {
    return gpu2d::WindowOptions{.title = options.title,
                                .width = options.width,
                                .height = options.height,
                                .hidden = options.hidden,
                                .videoDrivers = options.waylandDesktop ? "wayland,x11" : ""};
}

/// Pixels per point of `window`: 2 on a Retina screen, where SDL gives the pointer in points and
/// the layouts are drawn in pixels.
float densityOf(SDL_Window* window) {
    const float density = SDL_GetWindowPixelDensity(window);
    return density > 0.0f ? density : 1.0f;
}

SDL_GPUCommandBuffer* acquireCommands(SDL_GPUDevice& device) {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(&device);
    if (commands == nullptr) {
        throw gpu2d::GpuError{"cannot acquire a command buffer"};
    }
    return commands;
}

} // namespace

void ShellWindow::keepTurningInBackground() {
    SDL_SetHint(SDL_HINT_ANDROID_BLOCK_ON_PAUSE, "0");
}

ShellWindow::ShellWindow(const Options& options)
    : window_{windowOptions(options)}, canvas_{window_.device()}, hidden_{options.hidden},
      television_{options.television || SDL_IsTV()}, scale_{scaleSource(options)},
      heard_{options.heard} {
    // A hidden window is the screen a tool names, whatever its size.
    if (!options.hidden) {
        sizeInDp(window_.window(), {.width = options.width, .height = options.height});
    }
    // The system's on-screen keyboard shows only when a field asks for it (`takeText`).
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, "0");
    // The window's close is told apart from a quit: while hosting games it only hides the window.
    SDL_SetHint(SDL_HINT_QUIT_ON_LAST_WINDOW_CLOSE, "0");
    // SDL inhibits the screensaver with its first window; openSU asks only while a game plays.
    keepScreenOn(false);
    // No text until a field takes it: SDL may start text input with the window.
    SDL_StopTextInput(window_.window());
    lucent::info("shell", "drawing on {} through {}, {} window, {}", window_.deviceName(),
                 window_.driver(), window_.translucent() ? "translucent" : "opaque",
                 window_.importsPictures() ? "pictures imported" : "no picture import");
    SDL_Rect safe{};
    int width = 0;
    int height = 0;
    SDL_GetWindowSize(window_.window(), &width, &height);
    SDL_GetWindowSafeArea(window_.window(), &safe);
    lucent::info("shell", "window {}x{}, safe area {}x{} at {},{}, {} screen keyboard{}", width,
                 height, safe.w, safe.h, safe.x, safe.y,
                 SDL_HasScreenKeyboardSupport() ? "a" : "no", television_ ? ", a television" : "");
    if (!SDL_AddEventWatch(&ShellWindow::watchLifecycle, this)) {
        lucent::warn("shell", "returns to the foreground cannot be watched: {}", SDL_GetError());
    }
}

ShellWindow::~ShellWindow() {
    SDL_RemoveEventWatch(&ShellWindow::watchLifecycle, this);
}

bool ShellWindow::watchLifecycle(void* self, SDL_Event* event) {
    ShellWindow& window = *static_cast<ShellWindow*>(self);
    if (event->type == SDL_EVENT_WILL_ENTER_BACKGROUND) {
        window.background_.store(true);
    } else if (event->type == SDL_EVENT_DID_ENTER_FOREGROUND) {
        window.background_.store(false);
        window.foreground_.store(true);
    }
    if (window.heard_) {
        window.heard_();
    }
    return true;
}

bool ShellWindow::displayPaces() const {
    // macOS stops holding an occluded window's presents to vsync.
    if (window_.presentMode() != SDL_GPU_PRESENTMODE_VSYNC ||
        (SDL_GetWindowFlags(window_.window()) & SDL_WINDOW_OCCLUDED) != 0) {
        return false;
    }
    const std::optional<display::Output> shown = output();
    return shown && shown->refreshHz > 0 &&
           interval_ <= std::chrono::nanoseconds{std::chrono::seconds{1}} / shown->refreshHz;
}

bool ShellWindow::followVblanks(std::chrono::nanoseconds refresh) {
    if (hidden_ || !displayPaces()) {
        leaveVblanks();
        return false;
    }
    window_.watchPresents(true);
    if (const std::optional<gpu2d::ShownPresent> shown = window_.lastShown()) {
        vblanks_.shown(shown->number, shown->at, refresh);
    }
    return true;
}

std::chrono::steady_clock::time_point ShellWindow::nextVblank(std::chrono::nanoseconds refresh) {
    const auto now = std::chrono::steady_clock::now();
    return followVblanks(refresh) ? vblanks_.vblankOf(window_.nextPresent(), now, refresh) : now;
}

std::chrono::steady_clock::time_point ShellWindow::drawAt(std::chrono::steady_clock::time_point due,
                                                          std::chrono::nanoseconds refresh) {
    return followVblanks(refresh) ? vblanks_.drawAt(due, refresh) : due;
}

std::chrono::steady_clock::time_point
ShellWindow::vblankNear(std::chrono::steady_clock::time_point planned,
                        std::chrono::nanoseconds refresh) {
    return followVblanks(refresh) ? vblanks_.nearest(planned, refresh) : planned;
}

bool ShellWindow::seesVblanks() const {
    return !hidden_ && displayPaces() && window_.lastShown().has_value();
}

void ShellWindow::leaveVblanks() {
    window_.watchPresents(false);
}

void* ShellWindow::cocoaWindow() const {
    return SDL_GetPointerProperty(SDL_GetWindowProperties(window_.window()),
                                  SDL_PROP_WINDOW_COCOA_WINDOW_POINTER, nullptr);
}

std::optional<display::Output> ShellWindow::output() const {
    return display::displayOutput(SDL_GetDisplayForWindow(window_.window()));
}

gpu2d::PixelSize ShellWindow::fillMonitor() {
    SDL_SetWindowFullscreen(window_.window(), true);
    SDL_SyncWindow(window_.window());
    return size();
}

void ShellWindow::setShown(bool shown) {
    if (shown) {
        SDL_ShowWindow(window_.window());
    } else {
        SDL_HideWindow(window_.window());
    }
}

void ShellWindow::raise() {
    SDL_RestoreWindow(window_.window());
    SDL_RaiseWindow(window_.window());
}

bool ShellWindow::hasTouchscreen() const noexcept {
    int count = 0;
    SDL_TouchID* devices = SDL_GetTouchDevices(&count);
    // A Mac's trackpad is a touch device too, an indirect one.
    const bool screen = std::any_of(devices, devices + count, [](SDL_TouchID device) {
        return SDL_GetTouchDeviceType(device) == SDL_TOUCH_DEVICE_DIRECT;
    });
    SDL_free(devices);
    return screen;
}

touch::WindowSurface ShellWindow::touchSurface() {
    const gpu2d::PixelSize window = size();
    return touch::surfaceOf(window_.window(), static_cast<unsigned>(window.width),
                            static_cast<unsigned>(window.height), displayDp());
}

gpu2d::ui::Insets ShellWindow::contentInsets() const {
    const gpu2d::ui::Insets covered = app::contentInsets(window_.window());
    return television_ ? titleSafe(covered, size()) : covered;
}

bool ShellWindow::hasScreenKeyboard() const noexcept {
    return SDL_HasScreenKeyboardSupport();
}

void ShellWindow::takeText(bool typing, bool screenKeyboard) {
    typing = typing || screenKeyboard;
    if (typing == typing_ && screenKeyboard == screenKeyboard_) {
        return;
    }
    if (screenKeyboard != screenKeyboard_) {
        lucent::info("shell", "system keyboard {}", screenKeyboard ? "shown" : "hidden");
    }
    typing_ = typing;
    screenKeyboard_ = screenKeyboard;
    // SDL reads the hint when text input starts, so input restarts under the new one.
    SDL_SetHint(SDL_HINT_ENABLE_SCREEN_KEYBOARD, screenKeyboard ? "1" : "0");
    SDL_StopTextInput(window_.window());
    if (typing) {
        SDL_StartTextInput(window_.window());
    }
}

void ShellWindow::keepScreenOn(bool on) {
    if (on) {
        SDL_DisableScreenSaver();
    } else {
        SDL_EnableScreenSaver();
    }
    lucent::info("shell", "the screen {}",
                 on ? "stays on while the game plays"
                    : "dims and the machine sleeps when the player is away");
}

void ShellWindow::holdPointer(bool held) {
    if (held == pointerLocked_) {
        return;
    }
    if (!SDL_SetWindowRelativeMouseMode(window_.window(), held)) {
        lucent::warn("shell", "cannot {} the pointer: {}", held ? "hold" : "let go of",
                     SDL_GetError());
        return;
    }
    pointerLocked_ = held;
    lucent::info("shell", "pointer {}", held ? "held" : "let go");
}

void ShellWindow::showPointer(bool shown) {
    if (shown == pointerShown_) {
        return;
    }
    if (!(shown ? SDL_ShowCursor() : SDL_HideCursor())) {
        lucent::warn("shell", "cannot {} the pointer: {}", shown ? "show" : "hide", SDL_GetError());
        return;
    }
    pointerShown_ = shown;
    lucent::info("shell", "pointer {}", shown ? "shown" : "hidden");
}

SDL_Window* ShellWindow::sdlWindow() const noexcept {
    return window_.window();
}

void ShellWindow::lower() {
    SDL_MinimizeWindow(window_.window());
}

bool ShellWindow::firstEvent(Behind behind, SDL_Event& event) const {
    if (background_ && behind == Behind::Stops) {
        return SDL_WaitEvent(&event);
    }
    if (background_ && behind == Behind::Listens) {
        return SDL_WaitEventTimeout(&event, listensEveryMs);
    }
    return SDL_PollEvent(&event);
}

bool ShellWindow::pollEvents(Behind behind) {
    closeAsked_ = false;
    keys_.nextFrame();
    pointer_ = PointerFrame{};
    fingers_.clear();
    systemBack_ = false;
    remoteMenu_ = false;
    otherKeys_ = false;
    screenKeyboardHidden_ = false;
    touched_ = false;
    SDL_Event event;
    for (bool more = firstEvent(behind, event); more; more = SDL_PollEvent(&event)) {
        touched_ = touched_ || isTouch(event);
        handle(event);
    }
    postStroke();
    pointer_.held = pointerHeld_;
    pointer_.touch = lead_.finger();
    // SDL moves a held pointer by distances, so its mouse of a finger is not where the finger is.
    if (pointerLocked_ && pointer_.touch && !fingers_.empty()) {
        posted_ = ui::Point{fingers_.front().x, fingers_.front().y};
        pointer_.point = posted_;
    }
    // A posted pointer stays where it was put, as it never moves SDL's mouse; the mouse's own
    // place stands once the mouse moves.
    if (!pointer_.point) {
        pointer_.point = posted_;
    }
    if (!pointer_.point && SDL_GetMouseFocus() == window_.window() && hasFocus()) {
        float x = 0.0f;
        float y = 0.0f;
        SDL_GetMouseState(&x, &y);
        const float density = densityOf(window_.window());
        pointer_.point = ui::Point{x * density, y * density};
    }
    return closeAsked_;
}

bool ShellWindow::takeRemoteKey(const SDL_KeyboardEvent& event) {
#ifdef SDL_PLATFORM_ANDROID
    constexpr bool android = true;
#else
    constexpr bool android = false;
#endif
    switch (remoteKeyOf(event.scancode, event.raw, android)) {
    case RemoteKey::Ok:
        if (event.down) {
            remoteOk_.down(std::chrono::steady_clock::now());
        } else {
            remoteOk_.up(std::chrono::steady_clock::now());
        }
        return true;
    case RemoteKey::Menu:
        remoteMenu_ = remoteMenu_ || (event.down && !event.repeat);
        return true;
    case RemoteKey::Shared:
        return false;
    case RemoteKey::None:
        break;
    }
    otherKeys_ = true;
    return false;
}

bool ShellWindow::isTouch(const SDL_Event& event) {
    switch (event.type) {
    case SDL_EVENT_KEY_DOWN:
        return !event.key.repeat && event.key.which != postedKeyboard;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
        return event.tfinger.touchID != touch::postedTouch;
    // SDL's mouse of a finger comes with the finger's own event.
    case SDL_EVENT_MOUSE_MOTION:
        // Letting go of a held pointer puts it back and sends a motion of nothing.
        return event.motion.which != postedMouse && event.motion.which != SDL_TOUCH_MOUSEID &&
               (event.motion.xrel != 0.0f || event.motion.yrel != 0.0f);
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        return event.button.which != postedMouse && event.button.which != SDL_TOUCH_MOUSEID;
    case SDL_EVENT_MOUSE_WHEEL:
        return event.wheel.which != postedMouse;
    default:
        return false;
    }
}

void ShellWindow::dropPresses() {
    keys_.dropPresses();
    std::erase(pointer_.primary, true);
    pointer_.delta = {};
    pointer_.counts = {};
    pointer_.wheel = 0.0f;
    pointer_.left = false;
    pointer_.right = false;
    pointer_.middle = false;
    std::erase_if(fingers_, [](const touch::Finger& finger) {
        return finger.phase != touch::Finger::Phase::Up;
    });
    systemBack_ = false;
    remoteMenu_ = false;
}

void ShellWindow::handle(const SDL_Event& event) {
    const float density = densityOf(window_.window());
    switch (event.type) {
    case SDL_EVENT_QUIT:
        closeAsked_ = true;
        break;
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        windowClose_ = true;
        break;
    case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
        resized_ = gpu2d::PixelSize{event.window.data1, event.window.data2};
        break;
    case SDL_EVENT_KEY_DOWN:
        systemBack_ =
            systemBack_ || (event.key.scancode == SDL_SCANCODE_AC_BACK && !event.key.repeat);
        if (const std::optional<int> key = keyOf(event.key.scancode);
            !(television_ && takeRemoteKey(event.key)) && key) {
            keys_.keyDown(*key, event.key.repeat);
        }
        if (event.key.scancode <= SDL_SCANCODE_RGUI &&
            std::ranges::find(keysHeld_, event.key.scancode) == keysHeld_.end()) {
            keysHeld_.push_back(static_cast<std::uint8_t>(event.key.scancode));
        }
        break;
    case SDL_EVENT_KEY_UP:
        if (const std::optional<int> key = keyOf(event.key.scancode);
            !(television_ && takeRemoteKey(event.key)) && key) {
            keys_.keyUp(*key);
        }
        if (event.key.scancode <= SDL_SCANCODE_RGUI) {
            std::erase(keysHeld_, static_cast<std::uint8_t>(event.key.scancode));
        }
        break;
    case SDL_EVENT_TEXT_INPUT:
        otherKeys_ = true;
        keys_.type(event.text.text);
        break;
    case SDL_EVENT_SCREEN_KEYBOARD_HIDDEN:
        screenKeyboardHidden_ = screenKeyboard_;
        break;
    case SDL_EVENT_FINGER_DOWN:
    case SDL_EVENT_FINGER_MOTION:
    case SDL_EVENT_FINGER_UP:
    case SDL_EVENT_FINGER_CANCELED:
        fingers_.push_back(touch::fingerOf(window_.window(), event.tfinger));
        break;
    // SDL makes a mouse of every touch device's fingers, a Mac's trackpad and Magic Mouse
    // included; only a touchscreen's is a finger on the screen.
    case SDL_EVENT_MOUSE_MOTION:
        // The desktop moves a pointer over a window another app has focus in: no hover then.
        if (!hasFocus() && event.motion.which != postedMouse &&
            event.motion.which != SDL_TOUCH_MOUSEID) {
            break;
        }
        pointer_.point = ui::Point{event.motion.x * density, event.motion.y * density};
        if (event.motion.which == SDL_TOUCH_MOUSEID) {
            posted_ = pointer_.point;
        } else if (event.motion.which != postedMouse) {
            posted_.reset();
        }
        pointer_.delta.x += event.motion.xrel * density;
        pointer_.delta.y += event.motion.yrel * density;
        pointer_.counts.x += event.motion.xrel;
        pointer_.counts.y += event.motion.yrel;
        lead_.moved(event.motion.which == SDL_TOUCH_MOUSEID && hasTouchscreen(), event.motion.xrel,
                    event.motion.yrel);
        break;
    case SDL_EVENT_MOUSE_BUTTON_UP:
        pointer_.point = ui::Point{event.button.x * density, event.button.y * density};
        if (event.button.which == SDL_TOUCH_MOUSEID) {
            posted_ = pointer_.point;
        }
        if (event.button.button == SDL_BUTTON_LEFT) {
            pointer_.primary.push_back(false);
        }
        pointerHeld_ = static_cast<std::uint8_t>(pointerHeld_ & ~heldBit(event.button.button));
        lead_.pressed(event.button.which == SDL_TOUCH_MOUSEID && hasTouchscreen());
        break;
    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        pointer_.point = ui::Point{event.button.x * density, event.button.y * density};
        if (event.button.which == SDL_TOUCH_MOUSEID) {
            posted_ = pointer_.point;
        }
        if (event.button.button == SDL_BUTTON_LEFT) {
            pointer_.primary.push_back(true);
        }
        pointerHeld_ = static_cast<std::uint8_t>(pointerHeld_ | heldBit(event.button.button));
        lead_.pressed(event.button.which == SDL_TOUCH_MOUSEID && hasTouchscreen());
        pointer_.left = pointer_.left || event.button.button == SDL_BUTTON_LEFT;
        pointer_.right = pointer_.right || event.button.button == SDL_BUTTON_RIGHT;
        pointer_.middle = pointer_.middle || event.button.button == SDL_BUTTON_MIDDLE;
        break;
    case SDL_EVENT_MOUSE_WHEEL: {
        pointer_.point = ui::Point{event.wheel.mouse_x * density, event.wheel.mouse_y * density};
        // A sideways scroll moves along the library too: right is on, like down.
        const float notches = event.wheel.y - event.wheel.x;
        pointer_.wheel += event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -notches : notches;
        break;
    }
    default:
        break;
    }
}

void ShellWindow::press(input::Combo combo) {
    Stroke stroke;
    if (combo.ctrl) {
        stroke.keys.push_back(SDL_SCANCODE_LCTRL);
    }
    if (combo.shift) {
        stroke.keys.push_back(SDL_SCANCODE_LSHIFT);
    }
    if (combo.alt) {
        stroke.keys.push_back(SDL_SCANCODE_LALT);
    }
    const std::optional<SDL_Scancode> key = scancodeOf(combo.key);
    if (!key) {
        lucent::warn("shell", "no key gives code {}, so it is not pressed", combo.key);
        return;
    }
    stroke.keys.push_back(*key);
    strokes_.push_back(std::move(stroke));
}

void ShellWindow::type(std::string text) {
    strokes_.push_back(Stroke{.keys = {}, .text = std::move(text)});
}

void ShellWindow::movePointer(ui::Point at) {
    posted_ = at;
    SDL_Event event{};
    event.motion.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(window_.window());
    event.motion.x = at.x / densityOf(window_.window());
    event.motion.y = at.y / densityOf(window_.window());
    // A posted move always moves, so it hovers even onto the spot the pointer was last put.
    event.motion.which = postedMouse;
    event.motion.xrel = 1.0f;
    event.motion.yrel = 1.0f;
    post(event);
}

void ShellWindow::nudgePointer(ui::Point counts) {
    float x = 0.0f;
    float y = 0.0f;
    SDL_GetMouseState(&x, &y);
    SDL_Event event{};
    event.motion.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(window_.window());
    event.motion.x = x;
    event.motion.y = y;
    event.motion.which = postedMouse;
    event.motion.xrel = counts.x;
    event.motion.yrel = counts.y;
    post(event);
}

void ShellWindow::pressPointer(ui::Point at, std::uint8_t button, bool down) {
    if (down) {
        posted_ = at;
    }
    SDL_Event event{};
    event.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    event.button.windowID = SDL_GetWindowID(window_.window());
    event.button.which = postedMouse;
    event.button.button = button;
    event.button.down = down;
    event.button.clicks = 1;
    event.button.x = at.x / densityOf(window_.window());
    event.button.y = at.y / densityOf(window_.window());
    post(event);
}

void ShellWindow::leavePointer() {
    posted_.reset();
}

void ShellWindow::tapPointer(ui::Point at) {
    SDL_Event event{};
    event.motion.type = SDL_EVENT_MOUSE_MOTION;
    event.motion.windowID = SDL_GetWindowID(window_.window());
    event.motion.which = SDL_TOUCH_MOUSEID;
    event.motion.x = at.x / densityOf(window_.window());
    event.motion.y = at.y / densityOf(window_.window());
    event.motion.xrel = 1.0f;
    event.motion.yrel = 1.0f;
    post(event);
    for (const bool down : {true, false}) {
        SDL_Event press{};
        press.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
        press.button.windowID = SDL_GetWindowID(window_.window());
        press.button.which = SDL_TOUCH_MOUSEID;
        press.button.button = SDL_BUTTON_LEFT;
        press.button.down = down;
        press.button.clicks = 1;
        press.button.x = at.x / densityOf(window_.window());
        press.button.y = at.y / densityOf(window_.window());
        post(press);
    }
}

void ShellWindow::postFinger(ui::Point at, touch::Finger::Phase phase) {
    SDL_Event finger = touch::eventOf(window_.window(),
                                      touch::Finger{.id = 1, .x = at.x, .y = at.y, .phase = phase});
    post(finger);
    const float density = densityOf(window_.window());
    SDL_Event mouse{};
    if (phase == touch::Finger::Phase::Move) {
        mouse.motion.type = SDL_EVENT_MOUSE_MOTION;
        mouse.motion.windowID = SDL_GetWindowID(window_.window());
        mouse.motion.which = SDL_TOUCH_MOUSEID;
        mouse.motion.state = SDL_BUTTON_LMASK;
        mouse.motion.x = at.x / density;
        mouse.motion.y = at.y / density;
        mouse.motion.xrel = 1.0f;
        post(mouse);
        return;
    }
    const bool down = phase == touch::Finger::Phase::Down;
    mouse.button.type = down ? SDL_EVENT_MOUSE_BUTTON_DOWN : SDL_EVENT_MOUSE_BUTTON_UP;
    mouse.button.windowID = SDL_GetWindowID(window_.window());
    mouse.button.which = SDL_TOUCH_MOUSEID;
    mouse.button.button = SDL_BUTTON_LEFT;
    mouse.button.down = down;
    mouse.button.clicks = 1;
    mouse.button.x = at.x / density;
    mouse.button.y = at.y / density;
    post(mouse);
}

void ShellWindow::turnWheel(ui::Point at, float notches, float sideways) {
    SDL_Event event{};
    event.wheel.type = SDL_EVENT_MOUSE_WHEEL;
    event.wheel.windowID = SDL_GetWindowID(window_.window());
    event.wheel.which = postedMouse;
    event.wheel.y = notches;
    event.wheel.x = sideways;
    event.wheel.direction = SDL_MOUSEWHEEL_NORMAL;
    event.wheel.mouse_x = at.x / densityOf(window_.window());
    event.wheel.mouse_y = at.y / densityOf(window_.window());
    post(event);
}

void ShellWindow::postStroke() {
    if (strokes_.empty()) {
        return;
    }
    const Stroke& stroke = strokes_.front();
    if (strokeDown_) {
        for (auto key = stroke.keys.rbegin(); key != stroke.keys.rend(); ++key) {
            postKey(*key, false);
        }
        strokes_.pop_front();
        strokeDown_ = false;
        return;
    }
    for (const SDL_Scancode key : stroke.keys) {
        postKey(key, true);
    }
    if (!stroke.text.empty()) {
        SDL_Event event{};
        event.text.type = SDL_EVENT_TEXT_INPUT;
        event.text.windowID = SDL_GetWindowID(window_.window());
        event.text.text = stroke.text.c_str();
        post(event);
    }
    strokeDown_ = true;
}

std::string ShellWindow::clipboard() const {
    char* held = SDL_GetClipboardText();
    if (held == nullptr) {
        return {};
    }
    std::string text{held};
    SDL_free(held);
    return text;
}

void ShellWindow::setClipboard(const std::string& text) {
    if (!SDL_SetClipboardText(text.c_str())) {
        lucent::error("shell", "could not set the clipboard: {}", SDL_GetError());
    }
}

void ShellWindow::postKey(SDL_Scancode key, bool down) {
    SDL_Event event{};
    event.key.type = down ? SDL_EVENT_KEY_DOWN : SDL_EVENT_KEY_UP;
    event.key.windowID = SDL_GetWindowID(window_.window());
    event.key.which = postedKeyboard;
    event.key.scancode = key;
    event.key.key = SDL_GetKeyFromScancode(key, SDL_KMOD_NONE, false);
    event.key.down = down;
    post(event);
}

bool ShellWindow::hasFocus() const {
    return (SDL_GetWindowFlags(window_.window()) & SDL_WINDOW_INPUT_FOCUS) != 0;
}

void ShellWindow::post(SDL_Event& event) {
    if (!SDL_PushEvent(&event)) {
        lucent::error("shell", "could not post an injected event: {}", SDL_GetError());
    }
}

float ShellWindow::displayDp() {
    const gpu2d::PixelSize pixels = size();
    return scale_.of(window_.window(), {.width = pixels.width, .height = pixels.height});
}

bool ShellWindow::takeForeground() noexcept {
    return foreground_.exchange(false);
}

std::optional<gpu2d::PixelSize> ShellWindow::takeResize() noexcept {
    return std::exchange(resized_, std::nullopt);
}

void ShellWindow::submit(SDL_GPUCommandBuffer* commands) {
    canvas_.submit(commands);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        throw gpu2d::GpuError{"cannot submit a frame"};
    }
}

bool ShellWindow::pending() {
    SDL_PumpEvents();
    return SDL_HasEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
}

ShellWindow::Presented ShellWindow::present(const Draw& draw) {
    const auto began = std::chrono::steady_clock::now();
    SDL_GPUCommandBuffer* commands = acquireCommands(device());
    // A hidden window gets no image, but asks: SDL frees finished frames' resources only when a
    // command buffer asked for the window's image.
    std::optional<gpu2d::Surface> surface = window_.acquire(commands);
    if (hidden_) {
        surface = offscreen();
    }
    const auto acquired = std::chrono::steady_clock::now();
    if (surface) {
        draw(canvas_, *surface);
    }
    submit(commands);
    const Presented presented{.began = began,
                              .acquired = acquired,
                              .submitted = std::chrono::steady_clock::now(),
                              .drawn = surface.has_value()};
    pace();
    return presented;
}

gpu2d::image::Bitmap ShellWindow::render(const Draw& draw) {
    const gpu2d::PixelSize frame = size();
    const gpu2d::RenderTarget target{device(), frame.width, frame.height};
    draw(canvas_, target.surface());
    submit(acquireCommands(device()));
    return target.read();
}

gpu2d::Surface ShellWindow::offscreen() {
    const gpu2d::PixelSize frame = size();
    if (!offscreen_ || offscreen_->width() != frame.width || offscreen_->height() != frame.height) {
        offscreen_.emplace(device(), frame.width, frame.height);
    }
    return offscreen_->surface();
}

void ShellWindow::pace() {
    const auto now = std::chrono::steady_clock::now();
    if (displayPaces()) {
        nextFrame_ = now;
        return;
    }
    if (now < nextFrame_) {
        SDL_DelayPrecise(static_cast<Uint64>((nextFrame_ - now).count()));
    }
    nextFrame_ = std::max(nextFrame_ + interval_, std::chrono::steady_clock::now());
}

} // namespace opensu::app
