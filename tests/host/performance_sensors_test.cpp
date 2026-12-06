// The sensors against a fake /sys laid out as the ROG Ally's: amdgpu's package power, clock, load
// and temperature, k10temp's Tctl, the cores' clocks, two fans and a battery that discharges.
#include "host/performance_sensors.hpp"
#include "support/test_main.hpp"

#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <string>

namespace {

namespace fs = std::filesystem;
using paintedwall::host::PerformanceReading;

void expect(bool condition, const char* what) {
    if (!condition) {
        std::fprintf(stderr, "FAIL: %s\n", what);
        std::exit(1);
    }
}

void write(const fs::path& file, const std::string& text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text << '\n';
}

fs::path allySys() {
    const fs::path sys = fs::path{PAINTEDWALL_TEST_SCRATCH} / "performance-sensors" / "sys";
    fs::remove_all(sys);
    const fs::path gpu = sys / "class/hwmon/hwmon4";
    write(gpu / "name", "amdgpu");
    write(gpu / "power1_average", "16059000");
    write(gpu / "power1_input", "26448000");
    write(gpu / "freq1_input", "800000000");
    write(gpu / "temp1_input", "49000");
    write(gpu / "device/gpu_busy_percent", "14");
    write(sys / "class/hwmon/hwmon5/name", "k10temp");
    write(sys / "class/hwmon/hwmon5/temp1_input", "50750");
    write(sys / "class/hwmon/hwmon6/name", "asus");
    write(sys / "class/hwmon/hwmon6/fan1_input", "3300");
    write(sys / "class/hwmon/hwmon6/fan2_input", "2800");
    write(sys / "devices/system/cpu/cpu0/cpufreq/scaling_cur_freq", "4650000");
    write(sys / "devices/system/cpu/cpu1/cpufreq/scaling_cur_freq", "2350000");
    write(sys / "devices/system/cpu/cpufreq/policy0/scaling_cur_freq", "1");
    write(sys / "class/power_supply/BAT0/type", "Battery");
    write(sys / "class/power_supply/BAT0/status", "Discharging");
    write(sys / "class/power_supply/BAT0/power_now", "12400000");
    write(sys / "class/power_supply/ps-controller-battery/type", "Battery");
    write(sys / "class/power_supply/ps-controller-battery/scope", "Device");
    return sys;
}

void readsTheAlly() {
    const fs::path sys = allySys();
    const auto sensors = paintedwall::host::makeSysfsSensors(sys);
    expect(sensors != nullptr, "the sensors are found");
    const PerformanceReading reading = sensors->read();
    expect(reading.packageWatts == 16 && !reading.gpuWatts,
           "an APU's power is the package's, amdgpu's average");
    expect(reading.gpuMhz == 800 && reading.gpuBusyPercent == 14 && reading.gpuCelsius == 49,
           "the GPU's clock, load and temperature");
    expect(reading.cpuCelsius == 50 && reading.cpuMhz == 3500,
           "the CPU's Tctl and the cores' clocks averaged");
    expect(reading.fansRpm == std::vector<int>{3300, 2800}, "both fans");
    expect(reading.batteryWatts == 12, "the battery's draw while it discharges");
    write(sys / "class/power_supply/BAT0/status", "Full");
    expect(!sensors->read().batteryWatts, "no draw on the charger");
}

void discreteCardDrawsItsOwn() {
    const fs::path sys = allySys();
    write(sys / "class/hwmon/hwmon4/device/mem_info_vram_vendor", "samsung");
    const PerformanceReading reading = paintedwall::host::makeSysfsSensors(sys)->read();
    expect(!reading.packageWatts && reading.gpuWatts == 16,
           "a card with VRAM of its own draws for itself, not the package");
}

void nothingWithoutSensors() {
    const fs::path empty = fs::path{PAINTEDWALL_TEST_SCRATCH} / "performance-sensors" / "none";
    fs::create_directories(empty);
    expect(paintedwall::host::makeSysfsSensors(empty) == nullptr, "no sensors, nothing offered");
}

} // namespace

int main() try {
    readsTheAlly();
    discreteCardDrawsItsOwn();
    nothingWithoutSensors();
    std::puts("performance_sensors: ok");
    return 0;
} catch (...) {
    return paintedwall::test::escaped();
}
