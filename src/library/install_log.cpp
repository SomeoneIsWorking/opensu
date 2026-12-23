#include "install_log.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>

#include "lucent/text.h"

namespace opensu::library::install_log {
namespace {

constexpr std::string_view progressMarker = "= Progress: ";
constexpr std::string_view etaMarker = "ETA: ";
constexpr std::string_view downloadedMarker = "- Downloaded: ";
constexpr std::string_view sizeMarker = "Download size: ";
constexpr std::string_view rateMarker = "+ Download\t- ";
constexpr double bytesPerMebibyte = 1024.0 * 1024.0;

/// What follows `marker` in `line`; empty when it has none.
std::string_view after(std::string_view line, std::string_view marker) {
    const std::size_t at = line.find(marker);
    return at == std::string_view::npos ? std::string_view{} : line.substr(at + marker.size());
}

/// The bytes of a figure in MiB at the start of `text`.
std::optional<std::uint64_t> mebibytes(std::string_view text) {
    double figure = 0.0;
    const auto [end, error] =
        lucent::text::from_chars_real(text.data(), text.data() + text.size(), figure);
    if (error != std::errc{} || figure < 0.0 ||
        !std::string_view{end, text.data() + text.size()}.starts_with(" MiB")) {
        return std::nullopt;
    }
    return static_cast<std::uint64_t>(std::llround(figure * bytesPerMebibyte));
}

/// Takes the number at the start of `text` off it, and `separator` after it.
std::optional<std::uint64_t> takeNumber(std::string_view& text, char separator) {
    std::uint64_t number = 0;
    const char* const first = text.data();
    const char* const last = first + text.size();
    const auto [end, error] = std::from_chars(first, last, number);
    if (error != std::errc{} || (end != last && *end != separator)) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()) + (end == last ? 0 : 1));
    return number;
}

/// The seconds of `HH:MM:SS`.
std::optional<int> clockSeconds(std::string_view text) {
    constexpr int sixty = 60;
    text = trimmed(text);
    const std::optional<std::uint64_t> hours = takeNumber(text, ':');
    const std::optional<std::uint64_t> minutes = takeNumber(text, ':');
    const std::optional<std::uint64_t> seconds = takeNumber(text, ':');
    if (!hours || !minutes || !seconds) {
        return std::nullopt;
    }
    return static_cast<int>((*hours * sixty + *minutes) * sixty + *seconds);
}

} // namespace

std::string_view trimmed(std::string_view line) {
    while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
        line.remove_suffix(1);
    }
    return line;
}

std::optional<double> progress(std::string_view line) {
    const std::size_t at = line.find(progressMarker);
    if (at == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view number = line.substr(at + progressMarker.size());
    double percent = 0.0;
    const auto [end, error] =
        lucent::text::from_chars_real(number.data(), number.data() + number.size(), percent);
    if (error != std::errc{} || end == number.data() + number.size() ||
        (*end != '%' && *end != ' ')) {
        return std::nullopt;
    }
    return std::clamp(percent / 100.0, 0.0, 1.0);
}

std::optional<InstallProgress> Meter::read(std::string_view line) {
    Transfer& transfer = progress_.transfer;
    if (const std::optional<double> share = progress(line)) {
        progress_.fraction = *share;
        measured_ = true;
        // Before anything is done both tools log an ETA of 00:00:00.
        transfer.secondsLeft = *share > 0.0 ? clockSeconds(after(line, etaMarker)) : std::nullopt;
        // gogdl's share is of bytes ("12.34 505/4096"), legendary's of chunks ("12.34%
        // (505/4096)").
        std::string_view bytes = after(after(line, progressMarker), " ");
        bytes = bytes.substr(0, bytes.find(','));
        if (const std::optional<std::uint64_t> done = takeNumber(bytes, '/')) {
            if (const std::optional<std::uint64_t> total = takeNumber(bytes, ',')) {
                transfer.done = *done;
                transfer.total = *total;
            }
        }
        return progress_;
    }
    if (const std::optional<std::uint64_t> size = mebibytes(after(line, sizeMarker))) {
        transfer.total = *size;
    } else if (const std::optional<std::uint64_t> rate = mebibytes(after(line, rateMarker))) {
        transfer.perSecond = rate;
    } else if (const std::optional<std::uint64_t> done = mebibytes(after(line, downloadedMarker))) {
        transfer.done = *done;
    } else {
        return std::nullopt;
    }
    return measured_ ? std::optional{progress_} : std::nullopt;
}

std::optional<std::string> loggedError(std::string_view line) {
    line = trimmed(line);
    for (const std::string_view level : {"ERROR: ", "CRITICAL: "}) {
        // "[cli] ERROR: message": the logger's name in brackets, then the level.
        const std::size_t at = line.find(level);
        if (line.starts_with('[') && at != std::string_view::npos && line.find(']') + 2 == at) {
            return std::string{line.substr(at + level.size())};
        }
    }
    return std::nullopt;
}

} // namespace opensu::library::install_log
