#include "input_method_link.hpp"

#include <stdexcept>
#include <string>
#include <string_view>

#include <wayland-client.h>
#include <xkbcommon/xkbcommon-keysyms.h>

#include "input-method-unstable-v1-client-protocol.h"
#include "lucent/log.h"

namespace opensu::input_method {
namespace {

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
    if (context_ != nullptr) {
        zwp_input_method_context_v1_destroy(context_);
    }
    if (panel_ != nullptr) {
        zwp_input_panel_v1_destroy(panel_);
    }
    if (output_ != nullptr) {
        wl_output_destroy(output_);
    }
    if (registry_ != nullptr) {
        wl_registry_destroy(registry_);
    }
    wl_display_disconnect(display_);
}

void InputMethodLink::global(void* self, wl_registry* registry, std::uint32_t name,
                             const char* interface, std::uint32_t /*version*/) {
    auto* link = static_cast<InputMethodLink*>(self);
    const std::string_view named{interface};
    if (named == zwp_input_method_v1_interface.name) {
        link->method_ = static_cast<zwp_input_method_v1*>(
            wl_registry_bind(registry, name, &zwp_input_method_v1_interface, 1));
    } else if (named == zwp_input_panel_v1_interface.name) {
        link->panel_ = static_cast<zwp_input_panel_v1*>(
            wl_registry_bind(registry, name, &zwp_input_panel_v1_interface, 1));
    } else if (named == wl_output_interface.name && link->output_ == nullptr) {
        link->output_ =
            static_cast<wl_output*>(wl_registry_bind(registry, name, &wl_output_interface, 1));
    }
}

void InputMethodLink::globalRemove(void* /*self*/, wl_registry* /*registry*/,
                                   std::uint32_t /*name*/) {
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
    zwp_input_panel_surface_v1* role = zwp_input_panel_v1_get_input_panel_surface(panel_, surface);
    zwp_input_panel_surface_v1_set_toplevel(role, output_,
                                            ZWP_INPUT_PANEL_SURFACE_V1_POSITION_CENTER_BOTTOM);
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
