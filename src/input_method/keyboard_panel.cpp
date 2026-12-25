#include "keyboard_panel.hpp"

#include <algorithm>
#include <cmath>
#include <optional>
#include <string>
#include <utility>

#include <SDL3/SDL.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "keyboard_language.hpp"
#include "lucent/log.h"
#include "settings/keyboard_setting.hpp"

namespace opensu::input_method {
namespace {

/// The panel's least share of the output's height, the default keyboard's as the shell docks it.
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

KeyboardPanel::KeyboardPanel(InputMethodLink& link, std::filesystem::path settings,
                             const theme::Palette& palette, const std::filesystem::path& assets)
    : link_{link}, settings_{std::move(settings)}, window_{sharing(link)},
      canvas_{window_.device()}, text_{assets}, painter_{prompts_, text_} {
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
    keyboard_.setLanguage({}, ui::systemKeyboardLanguage());
    keyboard_.open(false);
    adopt();
    lucent::info("input-method", "the panel's window is {}",
                 window_.translucent() ? "translucent" : "opaque");
    fit();
    SDL_ShowWindow(window_.window());
}

void KeyboardPanel::fit() {
    const std::optional<LogicalSize> output = link_.outputSize();
    const std::optional<Room> room = this->room();
    if (!output || !room) {
        lucent::warn("input-method", "the docked output's size is not known yet");
        return;
    }
    frames_.change();
    keyboard_.setRoom(room->output, room->dp);
    const ui::KeyboardLayout dock = layoutIn(*room);
    const float top =
        keyboard_.settingsOpen() ? ui::layoutKeyboardSettings(dock).panel.y : dock.panel.y;
    const float share = 1.0f - top / room->output.height;
    const LogicalSize wanted{
        .width = output->width,
        .height =
            std::max(output->height / heightShare,
                     static_cast<int>(std::lround(static_cast<float>(output->height) * share)))};
    if (wanted == asked_) {
        return;
    }
    asked_ = wanted;
    SDL_SetWindowSize(window_.window(), wanted.width, wanted.height);
    lucent::info("input-method", "the panel is {}x{} on a {}x{} output", wanted.width,
                 wanted.height, output->width, output->height);
}

void KeyboardPanel::adopt() {
    const std::optional<input::KeyboardChoice> saved = settings::readKeyboardChoice(settings_);
    if (!saved || *saved == keyboard_.choice()) {
        return;
    }
    keyboard_.setStyle(saved->style);
    keyboard_.setSize(saved->size);
    keyboard_.setLanguage(saved->language, ui::systemKeyboardLanguage());
    keyboard_.setSeeThrough(saved->seeThrough);
    keyboard_.open(false);
    fit();
}

void KeyboardPanel::settle(const ui::ButtonPress& press) {
    if (press.chosen) {
        std::string error;
        if (!settings::writeKeyboardChoice(settings_, keyboard_.choice(), error)) {
            lucent::error("input-method", "the keyboard's settings are not kept: {}", error);
        }
    }
    fit();
}

std::optional<KeyboardPanel::Room> KeyboardPanel::room() {
    const std::optional<LogicalSize> output = link_.outputSize();
    if (!output) {
        return std::nullopt;
    }
    const float density = SDL_GetWindowPixelDensity(window_.window());
    const float width = static_cast<float>(output->width) * density;
    const float height = static_cast<float>(output->height) * density;
    const float dp = scale_.of(
        window_.window(), {.width = static_cast<int>(width), .height = static_cast<int>(height)});
    return Room{.output = ui::Rect{0.0f, 0.0f, width, height}, .dp = dp};
}

ui::KeyboardLayout KeyboardPanel::layoutIn(const Room& room) const {
    return ui::layoutKeyboard(room.output, room.dp, keyboard_.style(), false, keyboard_.size(),
                              keyboard_.language());
}

float KeyboardPanel::windowTop(const Room& room) const {
    return room.output.height - static_cast<float>(window_.pixelSize().height);
}

void KeyboardPanel::run() {
    for (;;) {
        if (link_.takeOutputChange()) {
            fit();
        }
        if (link_.takeActivated()) {
            adopt();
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
                frames_.change();
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            case SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED:
                fit();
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
    // The stick walks the open settings as the D-pad does.
    if (event.stick && !keyboard_.settingsOpen()) {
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
    if (press.settings || press.chosen) {
        settle(press);
        return;
    }
    if (press.caret) {
        link_.key(*press.caret ? XKB_KEY_Left : XKB_KEY_Right);
        return;
    }
    apply(press.key);
}

void KeyboardPanel::tap(float x, float y) {
    const std::optional<Room> room = this->room();
    if (!room) {
        return;
    }
    y += windowTop(*room);
    const ui::KeyboardLayout layout = layoutIn(*room);
    if (layout.settings.contains(x, y)) {
        settle(ui::pressSettings(keyboard_, ui::KeyboardSettingsPart::Toggle));
        return;
    }
    if (keyboard_.settingsOpen()) {
        const ui::KeyboardSettingsLayout card = ui::layoutKeyboardSettings(layout);
        for (std::size_t i = 0; i < card.parts.size(); ++i) {
            if (card.parts[i].contains(x, y)) {
                settle(ui::pressSettings(keyboard_, static_cast<ui::KeyboardSettingsPart>(i)));
                return;
            }
        }
        return;
    }
    for (std::size_t i = 0; i < layout.keys.size(); ++i) {
        if (layout.keys[i].contains(x, y)) {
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
    const std::optional<Room> room = this->room();
    const std::optional<gpu2d::Surface> surface = window_.acquire(commands);
    if (surface) {
        link_.awaitShown();
    } else {
        frames_.missed();
    }
    if (surface && room) {
        canvas_.begin(*surface, gpu2d::Colour{0, 0, 0, 0});
        canvas_.pushTransform(gpu2d::Transform{.scale = 1.0f, .offset = {0.0f, -windowTop(*room)}});
        painter_.paint(canvas_, keyboard_, gpu2d::Point{room->output.width, room->output.height},
                       room->dp, ui::PanelLook{});
        canvas_.popTransform();
    }
    canvas_.submit(commands);
    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        lucent::error("input-method", "cannot present: {}", SDL_GetError());
    }
    text_.retire();
}

} // namespace opensu::input_method
