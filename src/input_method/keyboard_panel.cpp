#include "keyboard_panel.hpp"

#include <optional>

#include <SDL3/SDL.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "lucent/log.h"

namespace opensu::input_method {
namespace {

/// The panel's share of the output's height, as the shell docks it.
constexpr int heightShare = 5;

/// The window, on the input method's connection, which SDL shares rather than opening its own.
gpu2d::WindowOptions sharing(InputMethodLink& link) {
    // SIGTERM ends the process: a present waiting on a compositor that already exited never
    // returns to read SDL's quit event.
    SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");
    SDL_SetPointerProperty(SDL_GetGlobalProperties(),
                           SDL_PROP_GLOBAL_VIDEO_WAYLAND_WL_DISPLAY_POINTER, link.display());
    return gpu2d::WindowOptions{.title = OPENSU_DISPLAY_NAME " keyboard",
                                .width = 1280,
                                .height = 160,
                                .videoDrivers = "wayland",
                                .customRole = true};
}

} // namespace

KeyboardPanel::KeyboardPanel(InputMethodLink& link, input::KeyboardStyle style,
                             const theme::Palette& palette, const std::filesystem::path& assets)
    : link_{link}, window_{sharing(link)}, canvas_{window_.device()}, text_{assets},
      painter_{prompts_, text_} {
    text_.load(window_.device());
    painter_.setPalette(palette);
    auto* surface = static_cast<wl_surface*>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window_.window()),
                               SDL_PROP_WINDOW_WAYLAND_SURFACE_POINTER, nullptr));
    link_.dock(surface);
    link_.wakeWith([type = wakeEvent_] {
        SDL_Event wake{};
        wake.type = type;
        SDL_PushEvent(&wake);
    });
    keyboard_.setStyle(style);
    keyboard_.open(false);
    lucent::info("input-method", "the panel's window is {}",
                 window_.translucent() ? "translucent" : "opaque");
    fit();
    SDL_ShowWindow(window_.window());
}

void KeyboardPanel::fit() {
    const std::optional<LogicalSize> output = link_.outputSize();
    if (!output) {
        lucent::warn("input-method", "the docked output's size is not known yet");
        return;
    }
    SDL_SetWindowSize(window_.window(), output->width, output->height / heightShare);
    frames_.change();
    lucent::info("input-method", "the panel is {}x{} on a {}x{} output", output->width,
                 output->height / heightShare, output->width, output->height);
}

std::optional<gpu2d::Point> KeyboardPanel::outputPixels() const {
    const std::optional<LogicalSize> output = link_.outputSize();
    if (!output) {
        return std::nullopt;
    }
    const float density = SDL_GetWindowPixelDensity(window_.window());
    return gpu2d::Point{static_cast<float>(output->width) * density,
                        static_cast<float>(output->height) * density};
}

void KeyboardPanel::run() {
    for (;;) {
        if (link_.takeOutputChange()) {
            fit();
        }
        if (link_.takeShown()) {
            frames_.shown();
        }
        for (const gamepad::Event& pad : pads_.takeEvents()) {
            hear(pad);
        }
        if (frames_.take()) {
            paint();
        }
        SDL_Event event;
        if (!SDL_WaitEvent(&event)) {
            lucent::error("input-method", "cannot wait for events: {}", SDL_GetError());
            return;
        }
        do {
            switch (event.type) {
            case SDL_EVENT_QUIT:
                return;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
                tap(event.button.x * SDL_GetWindowPixelDensity(window_.window()),
                    event.button.y * SDL_GetWindowPixelDensity(window_.window()));
                break;
            case SDL_EVENT_FINGER_DOWN: {
                const gpu2d::PixelSize size = window_.pixelSize();
                tap(event.tfinger.x * static_cast<float>(size.width),
                    event.tfinger.y * static_cast<float>(size.height));
                break;
            }
            case SDL_EVENT_WINDOW_EXPOSED:
            case SDL_EVENT_WINDOW_RESIZED:
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
                frames_.change();
                break;
            default:
                break;
            }
        } while (SDL_PollEvent(&event));
    }
}

void KeyboardPanel::hear(const gamepad::Event& event) {
    prompts_.device.notePad(event);
    if (event.kind != gamepad::Event::Kind::Button) {
        return;
    }
    frames_.change();
    if (event.stick) {
        switch (event.button) {
        case gamepad::Button::Up:
            keyboard_.stick(ui::Direction::Up, event.pressed);
            return;
        case gamepad::Button::Down:
            keyboard_.stick(ui::Direction::Down, event.pressed);
            return;
        case gamepad::Button::Left:
            keyboard_.stick(ui::Direction::Left, event.pressed);
            return;
        case gamepad::Button::Right:
            keyboard_.stick(ui::Direction::Right, event.pressed);
            return;
        default:
            break;
        }
    }
    if (!event.pressed) {
        return;
    }
    // The field holds the text, which the keyboard never sees: B deletes on the grid.
    const ui::ButtonPress press = ui::pressButton(keyboard_, event.button, false);
    if (press.caret) {
        link_.key(*press.caret ? XKB_KEY_Left : XKB_KEY_Right);
        return;
    }
    apply(press.key);
}

void KeyboardPanel::tap(float x, float y) {
    const std::optional<gpu2d::Point> shown = outputPixels();
    if (!shown) {
        return;
    }
    const gpu2d::Point output = *shown;
    const float top = output.y - static_cast<float>(window_.pixelSize().height);
    const float dp = scale_.of(window_.window(), {.width = static_cast<int>(output.x),
                                                  .height = static_cast<int>(output.y)});
    const ui::KeyboardLayout layout =
        ui::layoutKeyboard(ui::Rect{0.0f, 0.0f, output.x, output.y}, dp, keyboard_.style(), false);
    for (std::size_t i = 0; i < layout.keys.size(); ++i) {
        if (layout.keys[i].contains(x, y + top)) {
            keyboard_.focusKey(i);
            frames_.change();
            apply(keyboard_.press());
            return;
        }
    }
}

void KeyboardPanel::apply(const ui::KeyPress& press) {
    if (press.paste) {
        char* clipboard = SDL_GetClipboardText();
        link_.commit(clipboard == nullptr ? "" : clipboard);
        SDL_free(clipboard);
    }
    if (press.erase) {
        link_.key(XKB_KEY_BackSpace);
    }
    link_.commit(press.typed);
    if (press.done) {
        link_.key(XKB_KEY_Return);
    }
}

void KeyboardPanel::paint() {
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(&window_.device());
    if (commands == nullptr) {
        lucent::error("input-method", "cannot draw: {}", SDL_GetError());
        frames_.missed();
        return;
    }
    const std::optional<gpu2d::Point> shown = outputPixels();
    const std::optional<gpu2d::Surface> surface = window_.acquire(commands);
    if (surface) {
        link_.awaitShown();
    } else {
        frames_.missed();
    }
    if (surface && shown) {
        const gpu2d::Point output = *shown;
        const float top = output.y - static_cast<float>(window_.pixelSize().height);
        const float dp = scale_.of(window_.window(), {.width = static_cast<int>(output.x),
                                                      .height = static_cast<int>(output.y)});
        canvas_.begin(*surface, gpu2d::Colour{0, 0, 0, 0});
        canvas_.pushTransform(gpu2d::Transform{.scale = 1.0f, .offset = {0.0f, -top}});
        painter_.paint(canvas_, keyboard_, output, dp, ui::PanelLook{});
        canvas_.popTransform();
    }
    canvas_.submit(commands);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        lucent::error("input-method", "cannot present: {}", SDL_GetError());
    }
    text_.retire();
}

} // namespace opensu::input_method
