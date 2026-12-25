#include "fake_gamescope.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <stdexcept>
#include <thread>
#include <vector>

#include <libeis.h>
#include <poll.h>
#include <signal.h>
#include <sys/signalfd.h>
#include <sys/wait.h>
#include <unistd.h>
#include <wayland-server-core.h>

#include "gamescope-windows-client-protocol.h"

namespace opensu::test {
namespace {

/// gamescope_root_properties' requests, in the protocol's order.
struct RootRequests {
    void (*destroy)(wl_client*, wl_resource*);
    void (*setCardinals)(wl_client*, wl_resource*, const char*, wl_array*);
    void (*setText)(wl_client*, wl_resource*, const char*, const char*);
};

/// gamescope_windows' version and its events, in the protocol's order.
constexpr int windowsVersion = 3;
enum WindowsEvent : std::uint8_t { Focusable, Focused, FocusedSize, CursorEmpty, Title };

std::filesystem::path runtimeFile(const char* stem, unsigned number) {
    return std::filesystem::path{std::getenv("XDG_RUNTIME_DIR")} / (stem + std::to_string(number));
}

void destroyResource(wl_client* /*client*/, wl_resource* resource) {
    wl_resource_destroy(resource);
}

class FakeGamescope {
  public:
    FakeGamescope() : wayland_{wl_display_create()}, eis_{eis_new(nullptr)} {
        while (wl_display_add_socket(wayland_, name().c_str()) != 0) {
            if (++number_ > 9) {
                throw std::runtime_error{"no free name"};
            }
        }
        if (eis_setup_backend_socket(eis_, (name() + "-ei").c_str()) != 0) {
            throw std::runtime_error{"no input emulation socket"};
        }
        wl_global_create(wayland_, &gamescope_windows_interface, windowsVersion, this, &bind);
        wl_global_create(wayland_, &gamescope_root_properties_interface, 1, this, &bindRoot);
    }

    int run(std::span<char* const> child) {
        sigset_t term;
        sigemptyset(&term);
        sigaddset(&term, SIGTERM);
        sigprocmask(SIG_BLOCK, &term, nullptr);
        const int ends = signalfd(-1, &term, SFD_CLOEXEC);
        pid_t running = -1;
        if (!child.empty()) {
            const std::string x11 = ":" + std::to_string(90 + number_);
            setenv("DISPLAY", x11.c_str(), 1);
            setenv("GAMESCOPE_WAYLAND_DISPLAY", name().c_str(), 1);
            setenv("LIBEI_SOCKET", (name() + "-ei").c_str(), 1);
            running = fork();
            if (running == 0) {
                sigprocmask(SIG_UNBLOCK, &term, nullptr);
                std::vector<char*> args{child.begin(), child.end()};
                args.push_back(nullptr);
                execv(args.front(), args.data());
                _exit(127);
            }
        }
        std::ofstream{fakeUp(number_)} << getpid() << '\n';
        wl_event_loop* loop = wl_display_get_event_loop(wayland_);
        std::array<pollfd, 3> ready{pollfd{wl_event_loop_get_fd(loop), POLLIN, 0},
                                    pollfd{eis_get_fd(eis_), POLLIN, 0}, pollfd{ends, POLLIN, 0}};
        while (running < 0 || waitpid(running, nullptr, WNOHANG) == 0) {
            wl_display_flush_clients(wayland_);
            ::poll(ready.data(), ready.size(), 100);
            if (ready[2].revents != 0) {
                eis_unref(eis_);
                wl_display_destroy_clients(wayland_);
                wl_display_destroy(wayland_);
                std::this_thread::sleep_for(std::chrono::seconds{1});
                return 0;
            }
            wl_event_loop_dispatch(loop, 0);
            takeInput();
        }
        return 0;
    }

  private:
    [[nodiscard]] std::string name() const {
        return "gamescope-" + std::to_string(number_);
    }

    static void bind(wl_client* client, void* data, std::uint32_t version, std::uint32_t id) {
        static constexpr std::array<void (*)(wl_client*, wl_resource*), 1> requests{
            destroyResource};
        const unsigned number = static_cast<FakeGamescope*>(data)->number_;
        std::ofstream{fakeClients(number), std::ios::app} << "client\n";
        wl_resource* resource =
            wl_resource_create(client, &gamescope_windows_interface, static_cast<int>(version), id);
        wl_resource_set_implementation(resource, static_cast<const void*>(requests.data()), nullptr,
                                       nullptr);
        const std::uint32_t window = fakeWindow(number);
        std::array<std::uint32_t, 3> triple{window, window, static_cast<std::uint32_t>(getpid())};
        wl_array list{.size = sizeof triple, .alloc = sizeof triple, .data = triple.data()};
        const std::string title = fakeTitle(number);
        wl_resource_post_event(resource, Title, window, title.c_str());
        wl_resource_post_event(resource, Focusable, &list);
        wl_resource_post_event(resource, Focused, window);
        wl_resource_post_event(resource, FocusedSize, 640U, 480U);
        wl_resource_post_event(resource, CursorEmpty, 0U);
    }

    static void bindRoot(wl_client* client, void* data, std::uint32_t version, std::uint32_t id) {
        static constexpr RootRequests requests{
            .destroy = destroyResource, .setCardinals = setCardinals, .setText = setText};
        wl_resource* resource = wl_resource_create(client, &gamescope_root_properties_interface,
                                                   static_cast<int>(version), id);
        wl_resource_set_implementation(resource, &requests, data, nullptr);
    }

    static std::ofstream properties(wl_resource* resource) {
        const auto* self = static_cast<FakeGamescope*>(wl_resource_get_user_data(resource));
        return std::ofstream{fakeProperties(self->number_), std::ios::app};
    }

    static void setCardinals(wl_client* /*client*/, wl_resource* resource, const char* name,
                             wl_array* values) {
        std::ofstream out = properties(resource);
        out << name << '=';
        const std::span<const std::uint32_t> list{static_cast<const std::uint32_t*>(values->data),
                                                  values->size / sizeof(std::uint32_t)};
        for (std::size_t i = 0; i < list.size(); ++i) {
            out << (i > 0 ? " " : "") << list[i];
        }
        out << '\n';
    }

    static void setText(wl_client* /*client*/, wl_resource* resource, const char* name,
                        const char* value) {
        properties(resource) << name << '=' << value << '\n';
    }

    void takeInput() {
        eis_dispatch(eis_);
        while (eis_event* event = eis_get_event(eis_)) {
            switch (eis_event_get_type(event)) {
            case EIS_EVENT_CLIENT_CONNECT: {
                eis_client* client = eis_event_get_client(event);
                eis_client_connect(client);
                eis_seat* seat = eis_client_new_seat(client, "seat");
                eis_seat_configure_capability(seat, EIS_DEVICE_CAP_KEYBOARD);
                eis_seat_add(seat);
                eis_seat_unref(seat);
                break;
            }
            case EIS_EVENT_SEAT_BIND:
                if (eis_event_seat_has_capability(event, EIS_DEVICE_CAP_KEYBOARD)) {
                    eis_device* keyboard = eis_seat_new_device(eis_event_get_seat(event));
                    eis_device_configure_name(keyboard, "keyboard");
                    eis_device_configure_capability(keyboard, EIS_DEVICE_CAP_KEYBOARD);
                    eis_device_add(keyboard);
                    eis_device_resume(keyboard);
                    eis_device_unref(keyboard);
                }
                break;
            case EIS_EVENT_KEYBOARD_KEY:
                std::ofstream{fakeKeys(number_), std::ios::app}
                    << eis_event_keyboard_get_key(event)
                    << (eis_event_keyboard_get_key_is_press(event) ? " down\n" : " up\n");
                break;
            default:
                break;
            }
            eis_event_unref(event);
        }
    }

    wl_display* wayland_;
    eis* eis_;
    unsigned number_{0};
};

std::string variable(const char* name) {
    const char* value = std::getenv(name);
    return value != nullptr ? value : "";
}

} // namespace

std::filesystem::path fakeUp(unsigned number) {
    return runtimeFile("up-", number);
}

std::filesystem::path fakeClients(unsigned number) {
    return runtimeFile("clients-", number);
}

std::filesystem::path fakeKeys(unsigned number) {
    return runtimeFile("keys-", number);
}

std::filesystem::path fakeProperties(unsigned number) {
    return runtimeFile("properties-", number);
}

std::filesystem::path fakeSocket(unsigned number) {
    return runtimeFile("gamescope-", number);
}

int runFakeGamescope(std::span<char* const> child) {
    return FakeGamescope{}.run(child);
}

display::GameDisplay displayFromFake() {
    return {.x11Display = variable("DISPLAY"),
            .waylandDisplay = variable("GAMESCOPE_WAYLAND_DISPLAY"),
            .eiSocket = variable("LIBEI_SOCKET")};
}

} // namespace opensu::test
