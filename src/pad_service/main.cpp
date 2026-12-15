// Command opensu-pads is openSU's pad service (`pad_service::PadService`), run by the system unit
// packaging/systemd/opensu-pads.service; with --udev it is the udev rule's classifier of the
// controllers it serves, whose nodes the rule then keeps from the user at the seat.
#include <csignal>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <string>
#include <string_view>
#include <system_error>

#include <sys/signalfd.h>

#include "gamepad/evdev_device.hpp"
#include "gamepad/pad_service_lock.hpp"
#include "launch/descriptor.hpp"
#include "lucent/log.h"
#include "pad_service.hpp"

namespace {

constexpr std::string_view usage =
    "usage: opensu-pads [--inputs DIR] | --udev NODE\n"
    "\n" OPENSU_DISPLAY_NAME "'s pad service: it holds every controller for the whole system and\n"
    "gives every program a virtual pad of each, calibrated and rumbling as the seat "
    "user's\n" OPENSU_DISPLAY_NAME
    " settings say and read again when they change, with Guide and the back\n"
    "buttons; a handheld's own buttons beside the screen (the ROG Ally's) are Guide and the quick\n"
    "menu on its pad, and its back buttons L4 and R4. It runs as root; the user reads its pads.\n"
    "\n"
    "  --inputs DIR  read the pads linked into DIR rather than /dev/input\n"
    "  --udev NODE   print OPENSU_PADS_SERVED=1 when the service serves the controller at\n"
    "                /dev/input/NODE (an event or js node), and nothing otherwise\n"
    "\n"
    "Exit status: 0 on SIGTERM or SIGINT, and after --udev; 1 when it cannot run (another\n"
    "opensu-pads runs, the system cannot be watched).\n";

void serve(const std::filesystem::path& inputs) {
    sigset_t stops{};
    sigemptyset(&stops);
    sigaddset(&stops, SIGTERM);
    sigaddset(&stops, SIGINT);
    // Blocked before any thread starts, so every thread leaves them to the signalfd.
    if (pthread_sigmask(SIG_BLOCK, &stops, nullptr) != 0) {
        throw std::system_error{errno, std::generic_category(), "pthread_sigmask"};
    }
    const opensu::launch::Descriptor stopped{signalfd(-1, &stops, SFD_CLOEXEC)};
    if (stopped.get() < 0) {
        throw std::system_error{errno, std::generic_category(), "signalfd"};
    }
    opensu::pad_service::PadService service{inputs, std::string{opensu::gamepad::padServiceDir}};
    service.run(stopped.get());
}

} // namespace

int main(int argc, char** argv) try {
    std::filesystem::path inputs{"/dev/input"};
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg{argv[i]};
        if (arg == "--help" || arg == "-h") {
            std::fwrite(usage.data(), 1, usage.size(), stdout);
            return 0;
        }
        if (arg == "--inputs" && i + 1 < argc) {
            inputs = argv[++i];
            continue;
        }
        if (arg == "--udev" && i + 1 == argc - 1) {
            if (opensu::gamepad::EvdevDevice::servedAt(inputs / argv[i + 1])) {
                std::puts("OPENSU_PADS_SERVED=1");
            }
            return 0;
        }
        std::fwrite(usage.data(), 1, usage.size(), stderr);
        return 1;
    }
    serve(inputs);
    return 0;
} catch (const std::exception& error) {
    lucent::error("pads", "{}", error.what());
    return 1;
}
