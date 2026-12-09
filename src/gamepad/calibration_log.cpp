#include "calibration_log.hpp"

#include <algorithm>
#include <array>
#include <ctime>
#include <format>
#include <string>
#include <system_error>
#include <vector>

#include "lucent/log.h"

namespace paintedwall::gamepad {
namespace {

namespace fs = std::filesystem;

/// `key` as a file name: letters and digits kept, the rest dashes.
std::string fileStem(std::string_view key) {
    std::string stem;
    for (const char c : key) {
        const bool plain =
            (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        stem.push_back(plain ? c : '-');
    }
    return stem;
}

/// Removes the oldest logs in `dir` past the newest `keep`.
void prune(const fs::path& dir, std::size_t keep) {
    std::error_code ec;
    std::vector<fs::path> logs;
    for (const auto& entry : fs::directory_iterator{dir, ec}) {
        if (entry.path().extension() == ".csv") {
            logs.push_back(entry.path());
        }
    }
    if (logs.size() <= keep) {
        return;
    }
    std::ranges::sort(logs, [](const fs::path& a, const fs::path& b) {
        std::error_code aError;
        std::error_code bError;
        return fs::last_write_time(a, aError) < fs::last_write_time(b, bError);
    });
    for (std::size_t at = 0; at + keep < logs.size(); ++at) {
        fs::remove(logs[at], ec);
    }
}

} // namespace

CalibrationLog::CalibrationLog(const fs::path& dir, std::string_view key)
    : start_{std::chrono::steady_clock::now()} {
    std::error_code ec;
    fs::create_directories(dir, ec);
    const std::time_t now = std::time(nullptr);
    std::tm local{};
    localtime_r(&now, &local);
    std::array<char, 32> stamp{};
    std::strftime(stamp.data(), stamp.size(), "%Y%m%d-%H%M%S", &local);
    const fs::path file = dir / (fileStem(key) + "-" + stamp.data() + ".csv");
    out_.open(file);
    lucent::info("gamepad", "calibration readings go to {} ({})", file.string(),
                 out_.good() ? "open" : "cannot be written");
    out_ << "ms,step,rawLX,rawLY,rawRX,rawRY,rawLT,rawRT,LX,LY,RX,RY,LT,RT\n";
    prune(dir, keptLogs);
}

void CalibrationLog::write(std::string_view step, const PadAxes& axes) {
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start_)
                        .count();
    const RawAxes& raw = axes.raw;
    out_ << std::format("{},{},{},{},{},{},{},{},{},{},{},{},{},{}\n", ms, step, raw.value[0],
                        raw.value[1], raw.value[3], raw.value[4], raw.value[2], raw.value[5],
                        axes.sticks.leftX, axes.sticks.leftY, axes.sticks.rightX,
                        axes.sticks.rightY, axes.leftTrigger, axes.rightTrigger);
}

void CalibrationLog::saved(const PadCalibration& calibration) {
    out_ << "# saved";
    for (const auto& [code, axis] : calibration.axes) {
        out_ << std::format(" axis{}={},{},{}", code, axis.low, axis.rest, axis.high);
    }
    out_ << std::format(" pull={}", calibration.triggerPullX.value_or(0.0f));
    for (std::size_t stick = 0; stick < calibration.gates.size(); ++stick) {
        out_ << " gate" << stick << "=";
        for (const float reach : calibration.gates[stick]) {
            out_ << std::format("{:.3f};", reach);
        }
    }
    out_ << "\n";
    out_.flush();
}

} // namespace paintedwall::gamepad
