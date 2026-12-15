// input_method_link — openSU's input method on the compositor's private connection (KWin hands
// it over in WAYLAND_SOCKET), speaking input-method-unstable-v1: `activate` and `deactivate` give
// and take the focused field's context, which takes committed text and keysyms; the keyboard's
// window gets the input panel role, docked at the bottom centre of the output it is on.
#pragma once

#include <cstdint>
#include <string_view>

struct wl_display;
struct wl_registry;
struct wl_output;
struct wl_surface;
struct zwp_input_method_v1;
struct zwp_input_method_context_v1;
struct zwp_input_panel_v1;

namespace opensu::input_method {

class InputMethodLink {
  public:
    /// Connects and binds the input method and the panel; throws std::runtime_error when the
    /// compositor offers neither (the program was not started as its input method).
    InputMethodLink();
    ~InputMethodLink();
    InputMethodLink(const InputMethodLink&) = delete;
    InputMethodLink& operator=(const InputMethodLink&) = delete;
    InputMethodLink(InputMethodLink&&) = delete;
    InputMethodLink& operator=(InputMethodLink&&) = delete;

    /// The connection, which SDL shares and dispatches.
    [[nodiscard]] wl_display* display() const noexcept {
        return display_;
    }
    /// Gives `surface` the input panel role, docked at the bottom centre of the first output.
    void dock(wl_surface* surface);
    /// Whether a field is focused, which the keyboard types into.
    [[nodiscard]] bool active() const noexcept {
        return context_ != nullptr;
    }
    /// The field takes `text` at its caret.
    void commit(std::string_view text);
    /// The field gets a press and release of the X keysym `keysym` (BackSpace, Return, Left).
    void key(std::uint32_t keysym);

    // Wayland's callbacks.
    static void global(void* self, wl_registry* registry, std::uint32_t name, const char* interface,
                       std::uint32_t version);
    static void globalRemove(void* self, wl_registry* registry, std::uint32_t name);
    static void activate(void* self, zwp_input_method_v1* method,
                         zwp_input_method_context_v1* context);
    static void deactivate(void* self, zwp_input_method_v1* method,
                           zwp_input_method_context_v1* context);
    static void commitState(void* self, zwp_input_method_context_v1* context, std::uint32_t serial);

  private:
    wl_display* display_{};
    wl_registry* registry_{};
    wl_output* output_{};
    zwp_input_method_v1* method_{};
    zwp_input_panel_v1* panel_{};
    zwp_input_method_context_v1* context_{};
    /// The context's last `commit_state` serial, which what it is sent answers.
    std::uint32_t serial_{0};
};

} // namespace opensu::input_method
