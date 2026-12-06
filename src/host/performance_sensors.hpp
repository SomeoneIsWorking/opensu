// performance_sensors — what the machine runs at now, from the kernel's sensors under /sys: the
// processor package's power (an APU's amdgpu PPT), the CPU's clock (cpufreq, averaged over the
// cores) and temperature (k10temp's Tctl or coretemp's package), the integrated or else first AMD
// GPU's clock, load, temperature and, for a discrete card, its own draw, every fan's speed, and the
// battery's draw while it discharges. Each is left out where the machine has no such sensor.
// Readable without root.
#pragma once

#include <filesystem>
#include <memory>
#include <optional>
#include <vector>

namespace paintedwall::host {

struct PerformanceReading {
    /// The processor package with its integrated graphics (an APU's PPT).
    std::optional<int> packageWatts;
    std::optional<int> batteryWatts;
    std::optional<int> cpuMhz;
    std::optional<int> cpuCelsius;
    std::optional<int> gpuMhz;
    std::optional<int> gpuBusyPercent;
    std::optional<int> gpuCelsius;
    /// A discrete graphics card's own draw.
    std::optional<int> gpuWatts;
    std::vector<int> fansRpm;

    bool operator==(const PerformanceReading&) const = default;
};

class PerformanceSensors {
  public:
    virtual ~PerformanceSensors() = default;

    [[nodiscard]] virtual PerformanceReading read() const = 0;
};

/// The sensors under `sysRoot` (`/sys`), found once; null when it has none of them.
[[nodiscard]] std::unique_ptr<PerformanceSensors>
makeSysfsSensors(const std::filesystem::path& sysRoot);

} // namespace paintedwall::host
