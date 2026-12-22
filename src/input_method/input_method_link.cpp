#include "input_method_link.hpp"

#include <algorithm>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include <wayland-client.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "input-method-unstable-v1-client-protocol.h"
#include "lucent/log.h"
#include "xdg-output-unstable-v1-client-protocol.h"

namespace opensu::input_method {
namespace {

constexpr wl_callback_listener frameListener{
    .done = &InputMethodLink::frameShown,
};

constexpr wl_registry_listener registryListener{
    .global = &InputMethodLink::global,
    .global_remove = &InputMethodLink::globalRemove,
};

void ignoreSurrounding(void* /*self*/, zwp_input_method_context_v1* /*context*/,
                       const char* /*text*/, std::uint32_t /*cursor*/, std::uint32_t /*anchor*/) {
}
void ignoreReset(void* /*self*/, zwp_input_method_context_v1* /*context*/) {
}
void ignoreContentType(void* /*self*/, zwp_input_method_context_v1* /*context*/,
                       std::uint32_t /*hint*/, std::uint32_t /*purpose*/) {
}
void ignoreAction(void* /*self*/, zwp_input_method_context_v1* /*context*/,
                  std::uint32_t /*button*/, std::uint32_t /*index*/) {
}
void ignoreLanguage(void* /*self*/, zwp_input_method_context_v1* /*context*/,
                    const char* /*language*/) {
}

constexpr zwp_input_method_v1_listener methodListener{
    .activate = &InputMethodLink::activate,
    .deactivate = &InputMethodLink::deactivate,
};

constexpr zwp_input_method_context_v1_listener contextListener{
    .surrounding_text = ignoreSurrounding,
    .reset = ignoreReset,
    .content_type = ignoreContentType,
    .invoke_action = ignoreAction,
    .commit_state = &InputMethodLink::commitState,
    .preferred_language = ignoreLanguage,
};

void ignorePosition(void* /*self*/, zxdg_output_v1* /*output*/, std::int32_t /*x*/,
                    std::int32_t /*y*/) {
}
void ignoreDone(void* /*self*/, zxdg_output_v1* /*output*/) {
}
void ignoreName(void* /*self*/, zxdg_output_v1* /*output*/, const char* /*name*/) {
}

constexpr zxdg_output_v1_listener logicalListener{
    .logical_position = ignorePosition,
    .logical_size = &InputMethodLink::logicalSize,
    .done = ignoreDone,
    .name = ignoreName,
    .description = ignoreName,
};

// Version 2 adds the name and description, which go unread; 3 leaves `done` to wl_output's.
constexpr std::uint32_t outputManagerVersion = 2;

} // namespace

InputMethodLink::InputMethodLink() : display_{wl_display_connect(nullptr)} {
    if (display_ == nullptr) {
        throw std::runtime_error{"cannot connect to the compositor"};
    }
    registry_ = wl_display_get_registry(display_);
    wl_registry_add_listener(registry_, &registryListener, this);
    wl_display_roundtrip(display_);
    if (method_ == nullptr || panel_ == nullptr) {
        throw std::runtime_error{"the compositor offers no input method here: start "
                                 "opensu-input-method as its input method"};
    }
    zwp_input_method_v1_add_listener(method_, &methodListener, this);
    wl_display_roundtrip(display_);
}

InputMethodLink::~InputMethodLink() {
    if (frame_ != nullptr) {
        wl_callback_destroy(frame_);
    }
    if (context_ != nullptr) {
        zwp_input_method_context_v1_destroy(context_);
    }
    if (role_ != nullptr) {
        zwp_input_panel_surface_v1_destroy(role_);
    }
    if (panel_ != nullptr) {
        zwp_input_panel_v1_destroy(panel_);
    }
    for (const Output& output : outputs_) {
        if (output.logical != nullptr) {
            zxdg_output_v1_destroy(output.logical);
        }
        wl_output_destroy(output.output);
    }
    if (outputManager_ != nullptr) {
        zxdg_output_manager_v1_destroy(outputManager_);
    }
    if (registry_ != nullptr) {
        wl_registry_destroy(registry_);
    }
    wl_display_disconnect(display_);
}

void InputMethodLink::global(void* self, wl_registry* registry, std::uint32_t name,
                             const char* interface, std::uint32_t version) {
    auto* link = static_cast<InputMethodLink*>(self);
    const std::string_view named{interface};
    if (named == zwp_input_method_v1_interface.name) {
        link->method_ = static_cast<zwp_input_method_v1*>(
            wl_registry_bind(registry, name, &zwp_input_method_v1_interface, 1));
    } else if (named == zwp_input_panel_v1_interface.name) {
        link->panel_ = static_cast<zwp_input_panel_v1*>(
            wl_registry_bind(registry, name, &zwp_input_panel_v1_interface, 1));
    } else if (named == zxdg_output_manager_v1_interface.name) {
        link->outputManager_ = static_cast<zxdg_output_manager_v1*>(
            wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface,
                             std::min(version, outputManagerVersion)));
        for (Output& output : link->outputs_) {
            link->follow(output);
        }
    } else if (named == wl_output_interface.name) {
        link->outputs_.push_back({.name = name,
                                  .output = static_cast<wl_output*>(
                                      wl_registry_bind(registry, name, &wl_output_interface, 1)),
                                  .logical = nullptr,
                                  .size = std::nullopt});
        link->follow(link->outputs_.back());
        if (link->docked_ == 0 && link->role_ != nullptr) {
            link->redock();
        }
    }
}

void InputMethodLink::globalRemove(void* self, wl_registry* /*registry*/, std::uint32_t name) {
    auto* link = static_cast<InputMethodLink*>(self);
    const auto gone = std::ranges::find(link->outputs_, name, &Output::name);
    if (gone == link->outputs_.end()) {
        return;
    }
    if (gone->logical != nullptr) {
        zxdg_output_v1_destroy(gone->logical);
    }
    wl_output_destroy(gone->output);
    link->outputs_.erase(gone);
    lucent::info("input-method", "an output went away; {} left", link->outputs_.size());
    if (link->docked_ == name) {
        link->docked_ = 0;
        link->redock();
    }
}

void InputMethodLink::logicalSize(void* self, zxdg_output_v1* output, std::int32_t width,
                                  std::int32_t height) {
    auto* link = static_cast<InputMethodLink*>(self);
    const auto found = std::ranges::find(link->outputs_, output, &Output::logical);
    if (found == link->outputs_.end()) {
        return;
    }
    found->size = LogicalSize{.width = width, .height = height};
    if (found->name == link->docked_) {
        link->noteOutputChange();
    }
}

void InputMethodLink::follow(Output& output) {
    if (outputManager_ == nullptr || output.logical != nullptr) {
        return;
    }
    output.logical = zxdg_output_manager_v1_get_xdg_output(outputManager_, output.output);
    zxdg_output_v1_add_listener(output.logical, &logicalListener, this);
}

void InputMethodLink::redock() {
    if (role_ == nullptr || outputs_.empty()) {
        return;
    }
    docked_ = outputs_.front().name;
    zwp_input_panel_surface_v1_set_toplevel(role_, outputs_.front().output,
                                            ZWP_INPUT_PANEL_SURFACE_V1_POSITION_CENTER_BOTTOM);
    noteOutputChange();
}

void InputMethodLink::noteOutputChange() {
    outputChanged_ = true;
    if (wake_) {
        wake_();
    }
}

std::optional<LogicalSize> InputMethodLink::outputSize() const {
    const auto found = std::ranges::find(outputs_, docked_, &Output::name);
    return found == outputs_.end() ? std::nullopt : found->size;
}

bool InputMethodLink::takeOutputChange() noexcept {
    return std::exchange(outputChanged_, false);
}

bool InputMethodLink::takeActivated() noexcept {
    return std::exchange(activated_, false);
}

void InputMethodLink::wakeWith(std::function<void()> wake) {
    wake_ = std::move(wake);
}

void InputMethodLink::awaitShown() {
    if (surface_ == nullptr || frame_ != nullptr) {
        return;
    }
    frame_ = wl_surface_frame(surface_);
    wl_callback_add_listener(frame_, &frameListener, this);
}

bool InputMethodLink::takeShown() noexcept {
    return std::exchange(shown_, false);
}

void InputMethodLink::frameShown(void* self, wl_callback* callback, std::uint32_t /*time*/) {
    auto* link = static_cast<InputMethodLink*>(self);
    wl_callback_destroy(callback);
    link->frame_ = nullptr;
    link->shown_ = true;
    if (link->wake_) {
        link->wake_();
    }
}

void InputMethodLink::activate(void* self, zwp_input_method_v1* /*method*/,
                               zwp_input_method_context_v1* context) {
    auto* link = static_cast<InputMethodLink*>(self);
    if (link->context_ != nullptr) {
        zwp_input_method_context_v1_destroy(link->context_);
    }
    link->context_ = context;
    link->serial_ = 0;
    zwp_input_method_context_v1_add_listener(context, &contextListener, link);
    lucent::info("input-method", "a field is focused");
    link->activated_ = true;
    if (link->wake_) {
        link->wake_();
    }
}

void InputMethodLink::deactivate(void* self, zwp_input_method_v1* /*method*/,
                                 zwp_input_method_context_v1* context) {
    auto* link = static_cast<InputMethodLink*>(self);
    if (link->context_ == context) {
        zwp_input_method_context_v1_destroy(context);
        link->context_ = nullptr;
        lucent::info("input-method", "no field is focused");
    }
}

void InputMethodLink::commitState(void* self, zwp_input_method_context_v1* /*context*/,
                                  std::uint32_t serial) {
    static_cast<InputMethodLink*>(self)->serial_ = serial;
}

void InputMethodLink::dock(wl_surface* surface) {
    surface_ = surface;
    role_ = zwp_input_panel_v1_get_input_panel_surface(panel_, surface);
    redock();
}

void InputMethodLink::commit(std::string_view text) {
    if (context_ == nullptr || text.empty()) {
        return;
    }
    const std::string owned{text};
    zwp_input_method_context_v1_commit_string(context_, serial_, owned.c_str());
    wl_display_flush(display_);
}

void InputMethodLink::key(std::uint32_t keysym) {
    if (context_ == nullptr) {
        return;
    }
    zwp_input_method_context_v1_keysym(context_, serial_, 0, keysym, WL_KEYBOARD_KEY_STATE_PRESSED,
                                       0);
    zwp_input_method_context_v1_keysym(context_, serial_, 0, keysym, WL_KEYBOARD_KEY_STATE_RELEASED,
                                       0);
    wl_display_flush(display_);
}

} // namespace opensu::input_method
