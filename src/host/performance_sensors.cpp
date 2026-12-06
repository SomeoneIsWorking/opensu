#include "performance_sensors.hpp"

#include <algorithm>
#include <cstdint>
#include <string>
#include <system_error>
#include <utility>

#include "sysfs_file.hpp"

namespace paintedwall::host {
namespace {

namespace fs = std::filesystem;

constexpr std::int64_t perMega = 1'000'000;
constexpr std::int64_t perKilo = 1'000;

/// The entries of `dir` in name order; none when it cannot be listed.
std::vector<fs::path> entriesOf(const fs::path& dir) {
    std::vector<fs::path> entries;
    std::error_code error;
    for (fs::directory_iterator it{dir, error}, end; !error && it != end; it.increment(error)) {
        entries.push_back(it->path());
    }
    std::ranges::sort(entries);
    return entries;
}

std::optional<int> scaled(const std::optional<std::int64_t>& value, std::int64_t unit) {
    return value ? std::optional<int>{static_cast<int>(*value / unit)} : std::nullopt;
}

/// The first of `files` that holds a number.
std::optional<std::int64_t> firstNumber(std::initializer_list<fs::path> files) {
    for (const fs::path& file : files) {
        if (const std::optional<std::int64_t> value = numberIn(file)) {
            return value;
        }
    }
    return std::nullopt;
}

class SysfsSensors final : public PerformanceSensors {
  public:
    explicit SysfsSensors(const fs::path& sysRoot) {
        for (const fs::path& hwmon : entriesOf(sysRoot / "class/hwmon")) {
            const std::string name = firstLineOf(hwmon / "name");
            if (name == "amdgpu" && (gpu_.empty() || (!integrated_ && integrated(hwmon)))) {
                gpu_ = hwmon;
                integrated_ = integrated(hwmon);
            } else if ((name == "k10temp" || name == "coretemp") && cpuTemp_.empty()) {
                cpuTemp_ = hwmon / "temp1_input";
            }
            for (int fan = 1; fs::exists(hwmon / ("fan" + std::to_string(fan) + "_input")); ++fan) {
                fans_.push_back(hwmon / ("fan" + std::to_string(fan) + "_input"));
            }
        }
        for (const fs::path& cpu : entriesOf(sysRoot / "devices/system/cpu")) {
            const fs::path clock = cpu / "cpufreq/scaling_cur_freq";
            if (cpu.filename().string().starts_with("cpu") && fs::exists(clock)) {
                cpuClocks_.push_back(clock);
            }
        }
        for (const fs::path& supply : entriesOf(sysRoot / "class/power_supply")) {
            if (firstLineOf(supply / "type") == "Battery" &&
                firstLineOf(supply / "scope").empty()) {
                battery_ = supply;
                break;
            }
        }
    }

    [[nodiscard]] bool any() const {
        return !gpu_.empty() || !cpuTemp_.empty() || !fans_.empty() || !cpuClocks_.empty() ||
               !battery_.empty();
    }

    PerformanceReading read() const override {
        PerformanceReading reading;
        if (!gpu_.empty()) {
            (integrated_ ? reading.packageWatts : reading.gpuWatts) =
                scaled(firstNumber({gpu_ / "power1_average", gpu_ / "power1_input"}), perMega);
            reading.gpuMhz = scaled(numberIn(gpu_ / "freq1_input"), perMega);
            reading.gpuCelsius = scaled(numberIn(gpu_ / "temp1_input"), perKilo);
            reading.gpuBusyPercent = scaled(numberIn(gpu_ / "device/gpu_busy_percent"), 1);
        }
        if (!cpuTemp_.empty()) {
            reading.cpuCelsius = scaled(numberIn(cpuTemp_), perKilo);
        }
        std::int64_t kilohertz = 0;
        std::int64_t cores = 0;
        for (const fs::path& clock : cpuClocks_) {
            if (const std::optional<std::int64_t> value = numberIn(clock)) {
                kilohertz += *value;
                ++cores;
            }
        }
        if (cores > 0) {
            reading.cpuMhz = static_cast<int>(kilohertz / cores / perKilo);
        }
        for (const fs::path& fan : fans_) {
            if (const std::optional<std::int64_t> rpm = numberIn(fan)) {
                reading.fansRpm.push_back(static_cast<int>(*rpm));
            }
        }
        if (!battery_.empty() && firstLineOf(battery_ / "status") == "Discharging") {
            std::optional<std::int64_t> microwatts = numberIn(battery_ / "power_now");
            if (!microwatts) {
                const std::optional<std::int64_t> current = numberIn(battery_ / "current_now");
                const std::optional<std::int64_t> voltage = numberIn(battery_ / "voltage_now");
                if (current && voltage) {
                    microwatts = *current * *voltage / perMega;
                }
            }
            reading.batteryWatts = scaled(microwatts, perMega);
        }
        return reading;
    }

  private:
    /// An APU's GPU has no VRAM of its own, so no maker for it; its power is the package's.
    [[nodiscard]] static bool integrated(const fs::path& hwmon) {
        return !fs::exists(hwmon / "device/mem_info_vram_vendor");
    }

    fs::path gpu_;
    bool integrated_{false};
    fs::path cpuTemp_;
    std::vector<fs::path> fans_;
    std::vector<fs::path> cpuClocks_;
    fs::path battery_;
};

} // namespace

std::unique_ptr<PerformanceSensors> makeSysfsSensors(const fs::path& sysRoot) {
    auto sensors = std::make_unique<SysfsSensors>(sysRoot);
    return sensors->any() ? std::move(sensors) : nullptr;
}

} // namespace paintedwall::host
