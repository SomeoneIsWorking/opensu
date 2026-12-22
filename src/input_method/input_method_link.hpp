// input_method_link — openSU's input method on the compositor's private connection (KWin hands
// it over in WAYLAND_SOCKET), speaking input-method-unstable-v1: `activate` and `deactivate` give
// and take the focused field's context, which takes committed text and keysyms; the keyboard's
// window gets the input panel role, docked at the bottom centre of an output. The outputs are
// followed as they come and go, each with its logical size (xdg-output): when the docked one goes,
// the panel is docked on the first one left. Each frame the panel draws asks the compositor to say
// when it shows it, which it never does while the panel is hidden.
#pragma once

#include <cstdint>
#include <functional>
#include <optional>
#include <string_view>
#include <vector>

struct wl_callback;
struct wl_display;
struct wl_registry;
struct wl_output;
struct wl_surface;
struct zwp_input_method_v1;
struct zwp_input_method_context_v1;
struct zwp_input_panel_v1;
struct zwp_input_panel_surface_v1;
struct zxdg_output_manager_v1;
struct zxdg_output_v1;

namespace opensu::input_method {

/// An output's size in logical units.
struct LogicalSize {
    int width{0};
    int height{0};

    bool operator==(const LogicalSize&) const = default;
};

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
    /// The logical size of the output the panel is docked on, once the compositor has said it.
    [[nodiscard]] std::optional<LogicalSize> outputSize() const;
    /// Whether the docked output or its size changed since the last call.
    [[nodiscard]] bool takeOutputChange() noexcept;
    /// Whether a field was focused since the last call.
    [[nodiscard]] bool takeActivated() noexcept;
    /// `wake` runs inside the connection's dispatch when the docked output changes, a field is
    /// focused or a frame is shown, to wake the loop that takes them; it does nothing else.
    void wakeWith(std::function<void()> wake);
    /// The next commit of the docked surface asks the compositor to say when it shows that frame.
    void awaitShown();
    /// Whether the frame `awaitShown` asked about was shown since the last call.
    [[nodiscard]] bool takeShown() noexcept;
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
    static void logicalSize(void* self, zxdg_output_v1* output, std::int32_t width,
                            std::int32_t height);
    static void frameShown(void* self, wl_callback* callback, std::uint32_t time);

  private:
    struct Output {
        std::uint32_t name{0};
        wl_output* output{};
        zxdg_output_v1* logical{};
        std::optional<LogicalSize> size;
    };

    /// Follows `output`'s logical size, once the xdg-output manager is bound.
    void follow(Output& output);
    /// Docks the panel on the first output, the one `outputSize` then reads.
    void redock();
    void noteOutputChange();

    wl_display* display_{};
    wl_registry* registry_{};
    zxdg_output_manager_v1* outputManager_{};
    std::vector<Output> outputs_;
    /// The output the panel is docked on, by its global name; 0 for none.
    std::uint32_t docked_{0};
    zwp_input_panel_surface_v1* role_{};
    wl_surface* surface_{};
    /// The frame callback of the last frame drawn, until the compositor shows it.
    wl_callback* frame_{};
    bool shown_{false};
    std::function<void()> wake_;
    bool outputChanged_{false};
    bool activated_{false};
    zwp_input_method_v1* method_{};
    zwp_input_panel_v1* panel_{};
    zwp_input_method_context_v1* context_{};
    /// The context's last `commit_state` serial, which what it is sent answers.
    std::uint32_t serial_{0};
};

} // namespace opensu::input_method
