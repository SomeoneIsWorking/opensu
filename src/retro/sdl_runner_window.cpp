#include "sdl_runner_window.hpp"

#include <algorithm>
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <string>

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_video.h>
#include <SDL3/SDL_vulkan.h>

#include "lucent/log.h"
#include "touch/sdl_touch.hpp"

namespace opensu::retro {

SdlRunnerWindow::SdlRunnerWindow(const Options& options)
    : hidden_{options.hidden}, scale_{options.scale} {
    if (!SDL_InitSubSystem(SDL_INIT_VIDEO)) {
        throw std::runtime_error{std::string{"video: "} + SDL_GetError()};
    }
    // Hidden, it still has a Vulkan surface: a core builds its frontend swapchain from it
    // (Dolphin).
    SDL_WindowFlags flags = SDL_WINDOW_HIDDEN | SDL_WINDOW_VULKAN;
    if (!options.hidden) {
        // Full pixels on a high-density screen; the swapchain is sized by the window's pixels.
        flags = SDL_WINDOW_VULKAN | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY;
        if (options.fullscreen) {
            flags |= SDL_WINDOW_FULLSCREEN;
        }
    }
    window_ = SDL_CreateWindow(OPENSU_DISPLAY_NAME, options.width, options.height, flags);
    if (window_ == nullptr) {
        const std::string reason = SDL_GetError();
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        throw std::runtime_error{"window: " + reason};
    }
}

SdlRunnerWindow::~SdlRunnerWindow() {
    SDL_DestroyWindow(window_);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

std::span<const char* const> SdlRunnerWindow::surfaceExtensions() const {
    Uint32 count = 0;
    const char* const* names = SDL_Vulkan_GetInstanceExtensions(&count);
    if (names == nullptr) {
        throw std::runtime_error{std::string{"Vulkan window: "} + SDL_GetError()};
    }
    return {names, count};
}

VkSurfaceKHR SdlRunnerWindow::openSurface(VkInstance instance) {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(window_, instance, nullptr, &surface)) {
        throw std::runtime_error{std::string{"Vulkan surface: "} + SDL_GetError()};
    }
    return surface;
}

VkSurfaceKHR SdlRunnerWindow::makeSurface(VkInstance instance) {
    VkSurfaceKHR surface = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(window_, instance, nullptr, &surface)) {
        return VK_NULL_HANDLE;
    }
    return surface;
}

void SdlRunnerWindow::resize(unsigned width, unsigned height) {
    const int wide = static_cast<int>(width);
    const int high = static_cast<int>(height);
    // Gamescope fills the screen with a window unless its size hints fix its size.
    if (!SDL_SetWindowFullscreen(window_, false) || !SDL_SetWindowMinimumSize(window_, 0, 0) ||
        !SDL_SetWindowMaximumSize(window_, wide, high) ||
        !SDL_SetWindowMinimumSize(window_, wide, high) || !SDL_SetWindowSize(window_, wide, high)) {
        lucent::warn("retro", "the window stays its size: {}", SDL_GetError());
    }
}

void SdlRunnerWindow::destroySurface(VkInstance instance, VkSurfaceKHR surface) {
    SDL_Vulkan_DestroySurface(instance, surface, nullptr);
}

touch::Finger SdlRunnerWindow::heldMouse(float x, float y, touch::Finger::Phase phase) const {
    const float density = SDL_GetWindowPixelDensity(window_);
    return touch::Finger{.id = 0, .x = x * density, .y = y * density, .phase = phase};
}

WindowInput SdlRunnerWindow::poll() {
    WindowInput input;
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
        switch (event.type) {
        case SDL_EVENT_QUIT:
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
            input.quit = true;
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            input.resized = true;
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            input.focused = false;
            break;
        case SDL_EVENT_WINDOW_FOCUS_GAINED:
            input.focused = true;
            break;
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_CANCELED:
            input.fingers.push_back(touch::fingerOf(window_, event.tfinger));
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            if (event.button.button == SDL_BUTTON_LEFT && event.button.which != SDL_TOUCH_MOUSEID) {
                input.mouse.push_back(heldMouse(event.button.x, event.button.y,
                                                event.type == SDL_EVENT_MOUSE_BUTTON_DOWN
                                                    ? touch::Finger::Phase::Down
                                                    : touch::Finger::Phase::Up));
            }
            break;
        case SDL_EVENT_MOUSE_MOTION:
            if ((event.motion.state & SDL_BUTTON_LMASK) != 0 &&
                event.motion.which != SDL_TOUCH_MOUSEID) {
                input.mouse.push_back(
                    heldMouse(event.motion.x, event.motion.y, touch::Finger::Phase::Move));
            }
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            if (!event.key.repeat) {
                input.keys.push_back(
                    {static_cast<int>(event.key.scancode), event.type == SDL_EVENT_KEY_DOWN});
            }
            break;
        default:
            break;
        }
    }
    return input;
}

bool SdlRunnerWindow::hasSurface() const {
    return hidden_ ||
           SDL_GetPointerProperty(SDL_GetWindowProperties(window_),
                                  SDL_PROP_WINDOW_ANDROID_WINDOW_POINTER, nullptr) != nullptr;
}

VkExtent2D SdlRunnerWindow::pixels() const {
    int width = 0;
    int height = 0;
    SDL_GetWindowSizeInPixels(window_, &width, &height);
    return {static_cast<std::uint32_t>(std::max(width, 0)),
            static_cast<std::uint32_t>(std::max(height, 0))};
}

std::chrono::nanoseconds SdlRunnerWindow::refresh() const {
    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window_));
    if (mode == nullptr || mode->refresh_rate <= 0.0F) {
        return std::chrono::nanoseconds{0};
    }
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::duration<double>{1.0 / mode->refresh_rate});
}

touch::WindowSurface SdlRunnerWindow::surface(unsigned width, unsigned height) const {
    const float dp =
        scale_.of(window_, {.width = static_cast<int>(width), .height = static_cast<int>(height)});
    // A hidden window is on no screen: it has no safe area but its own size.
    if (hidden_) {
        return touch::WindowSurface{.width = width,
                                    .height = height,
                                    .safeWidth = static_cast<float>(width),
                                    .safeHeight = static_cast<float>(height),
                                    .dp = dp};
    }
    return touch::surfaceOf(window_, width, height, dp);
}

void SdlRunnerWindow::inject(const touch::Finger& finger) {
    SDL_Event event = touch::eventOf(window_, finger);
    if (!SDL_PushEvent(&event)) {
        lucent::warn("retro", "a finger was not queued: {}", SDL_GetError());
    }
}

} // namespace opensu::retro
