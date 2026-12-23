#include "stage_keymap.hpp"

#include <stdexcept>
#include <string_view>

#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon.h>

#include "wayland_link.hpp"

namespace opensu::session {
namespace {

/// XKB numbers its keycodes from 8 above evdev's.
constexpr std::uint32_t xkbKeycodeOffset = 8;

} // namespace

struct StageKeymap::Connection {
    Connection(const std::string& name, std::string_view purpose)
        : stage{name, purpose, WaylandLink::Seat}, context{xkb_context_new(XKB_CONTEXT_NO_FLAGS)} {
        if (context == nullptr) {
            throw std::runtime_error{"cannot make an XKB context"};
        }
        keyboard = wl_seat_get_keyboard(stage.seat());
        wl_keyboard_add_listener(keyboard, &listener, this);
        // The keyboard's first event is its map.
        stage.roundtrip();
        if (keymap == nullptr) {
            release();
            throw std::runtime_error{"the Wayland display " + name + " sent no XKB key map"};
        }
    }

    Connection(const Connection&) = delete;
    Connection& operator=(const Connection&) = delete;
    Connection(Connection&&) = delete;
    Connection& operator=(Connection&&) = delete;

    ~Connection() {
        release();
    }

    [[nodiscard]] bool lost() const noexcept {
        return stage.lost();
    }

    WaylandLink stage;
    xkb_context* context;
    wl_keyboard* keyboard{nullptr};
    xkb_keymap* keymap{nullptr};

  private:
    void release() noexcept {
        if (keymap != nullptr) {
            xkb_keymap_unref(keymap);
        }
        if (keyboard != nullptr) {
            wl_keyboard_destroy(keyboard);
        }
        xkb_context_unref(context);
    }

    static void onKeymap(void* data, wl_keyboard* /*keyboard*/, std::uint32_t format,
                         std::int32_t fd, std::uint32_t size) {
        auto* self = static_cast<Connection*>(data);
        if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1) {
            void* text = ::mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
            if (text != MAP_FAILED) {
                xkb_keymap* read = xkb_keymap_new_from_string(
                    self->context, static_cast<const char*>(text), XKB_KEYMAP_FORMAT_TEXT_V1,
                    XKB_KEYMAP_COMPILE_NO_FLAGS);
                ::munmap(text, size);
                if (read != nullptr) {
                    if (self->keymap != nullptr) {
                        xkb_keymap_unref(self->keymap);
                    }
                    self->keymap = read;
                }
            }
        }
        ::close(fd);
    }
    static void onEnter(void* /*data*/, wl_keyboard* /*keyboard*/, std::uint32_t /*serial*/,
                        wl_surface* /*surface*/, wl_array* /*keys*/) {
    }
    static void onLeave(void* /*data*/, wl_keyboard* /*keyboard*/, std::uint32_t /*serial*/,
                        wl_surface* /*surface*/) {
    }
    static void onKey(void* /*data*/, wl_keyboard* /*keyboard*/, std::uint32_t /*serial*/,
                      std::uint32_t /*time*/, std::uint32_t /*key*/, std::uint32_t /*state*/) {
    }
    static void onModifiers(void* /*data*/, wl_keyboard* /*keyboard*/, std::uint32_t /*serial*/,
                            std::uint32_t /*depressed*/, std::uint32_t /*latched*/,
                            std::uint32_t /*locked*/, std::uint32_t /*group*/) {
    }

    static constexpr wl_keyboard_listener listener{.keymap = onKeymap,
                                                   .enter = onEnter,
                                                   .leave = onLeave,
                                                   .key = onKey,
                                                   .modifiers = onModifiers,
                                                   .repeat_info = nullptr};
};

StageKeymap::StageKeymap(const display::GameDisplaySource& display)
    : connection_{display, &display::GameDisplay::waylandDisplay,
                  "to read the game stage's key map"} {
}

StageKeymap::~StageKeymap() = default;

std::optional<KeyStroke> StageKeymap::strokeFor(std::uint32_t keysym) {
    Connection& connection = connection_.get();
    connection.stage.dispatch();
    xkb_keymap* keymap = connection.keymap;
    for (xkb_keycode_t code = xkb_keymap_min_keycode(keymap);
         code <= xkb_keymap_max_keycode(keymap); ++code) {
        for (const xkb_level_index_t level : {0U, 1U}) {
            const xkb_keysym_t* syms = nullptr;
            const int count = xkb_keymap_key_get_syms_by_level(keymap, code, 0, level, &syms);
            if (count == 1 && syms[0] == keysym && code >= xkbKeycodeOffset) {
                return KeyStroke{.key = code - xkbKeycodeOffset, .shifted = level == 1};
            }
        }
    }
    return std::nullopt;
}

} // namespace opensu::session
