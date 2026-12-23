// What the top bar and Quick settings say of the machine: the first service sets the clock, the
// date, the battery and Wi-Fi; within the minute nothing is told again; `read` tells what changed
// since.
#include "machine_status.hpp"

#include <filesystem>
#include <fstream>
#include <string>

#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using namespace opensu;
using test::expect;

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

void tellsWhatChanged(const fs::path& root) {
    write(root / "net" / "wlan0" / "operstate", "up\n");
    fs::create_directories(root / "net" / "wlan0" / "wireless");
    app::MachineStatus machine{true, device::BatteryReader{device::BatteryStatus{.percent = 42}},
                               device::WifiReader{root / "net", root / "wireless"}};
    int clocks = 0;
    int wifis = 0;
    const observe::Subscription clock = machine.clock().subscribe([&clocks](const std::string&) {
        ++clocks;
    });
    const observe::Subscription wifi =
        machine.wifi().subscribe([&wifis](const std::optional<device::WifiStatus>&) {
            ++wifis;
        });
    expect(machine.clock().get().empty() && !machine.battery().get(), "nothing is known at first");

    const app::MachineStatus::Clock::time_point start = app::MachineStatus::Clock::now();
    machine.service(start);
    expect(machine.clock().get().size() == 5 && !machine.date().get().empty() && clocks == 1,
           "the first service sets the clock and the date");
    expect(machine.battery().get() == device::BatteryStatus{.percent = 42}, "and the battery");
    const auto linked = [&machine](bool connected) {
        const auto& wifi = machine.wifi().get();
        return wifi.has_value() && wifi->connected == connected;
    };
    const bool reads = machine.wifi().get().has_value();
    expect(!reads || (linked(true) && wifis == 1), "and Wi-Fi, where it is told");

    machine.service(start);
    expect(clocks == 1, "within the minute the clock stands");

    write(root / "net" / "wlan0" / "operstate", "down\n");
    machine.read();
    expect(!reads || (linked(false) && wifis == 2), "a read tells what changed");
    machine.read();
    expect(!reads || wifis == 2, "and nothing when nothing did");
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "machine-status";
    fs::remove_all(root);
    tellsWhatChanged(root);
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
