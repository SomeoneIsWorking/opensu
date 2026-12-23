#include "shader_parameters.hpp"

#include <algorithm>
#include <charconv>
#include <cstddef>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <set>
#include <string_view>
#include <utility>

#include "lucent/text.h"

namespace opensu::settings {
namespace {

/// How deep presets reference presets and shaders include files before a loop is assumed.
constexpr int deepest = 16;
constexpr std::string_view blanks{" \t\r"};

std::string contentsOf(const std::filesystem::path& file) {
    std::ifstream in{file, std::ios::binary};
    return std::string{std::istreambuf_iterator<char>{in}, {}};
}

std::string_view trimmed(std::string_view text) noexcept {
    const std::size_t start = text.find_first_not_of(blanks);
    return start == std::string_view::npos
               ? std::string_view{}
               : text.substr(start, text.find_last_not_of(blanks) - start + 1);
}

/// The text between the first two quotes, or `text` itself without quotes.
std::string_view unquoted(std::string_view text) noexcept {
    const std::size_t open = text.find('"');
    if (open == std::string_view::npos) {
        return trimmed(text);
    }
    return text.substr(open + 1, text.find('"', open + 1) - open - 1);
}

/// `text` as a file named from the folder of `from`; a Windows preset spells it with backslashes.
std::filesystem::path beside(const std::filesystem::path& from, std::string_view text) {
    std::string name{text};
    std::ranges::replace(name, '\\', '/');
    return from.parent_path() / std::filesystem::path{name};
}

/// Calls `each` with every line of `text`, trimmed.
template <typename Each> void lines(std::string_view text, const Each& each) {
    while (!text.empty()) {
        const std::size_t end = text.find('\n');
        each(trimmed(text.substr(0, end)));
        text.remove_prefix(end == std::string_view::npos ? text.size() : end + 1);
    }
}

/// The next number of `text`, which it is taken off; a leading '+' and an 'f' suffix are the
/// shader language's.
std::optional<float> takeNumber(std::string_view& text) noexcept {
    text = text.substr(std::min(text.find_first_not_of(" \t+"), text.size()));
    float value{};
    const auto [end, error] =
        lucent::text::from_chars_real(text.data(), text.data() + text.size(), value);
    if (error != std::errc{}) {
        return std::nullopt;
    }
    text.remove_prefix(static_cast<std::size_t>(end - text.data()));
    if (text.starts_with('f')) {
        text.remove_prefix(1);
    }
    return value;
}

/// The parameter `line` declares, `after` its "#pragma parameter".
std::optional<ShaderParameter> parameterIn(std::string_view after) {
    after = trimmed(after);
    const std::size_t open = after.find('"');
    const std::size_t close = open == std::string_view::npos ? open : after.find('"', open + 1);
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    ShaderParameter found{.name = std::string{trimmed(after.substr(0, open))},
                          .label = std::string{trimmed(after.substr(open + 1, close - open - 1))}};
    std::string_view numbers = after.substr(close + 1);
    const std::optional<float> initial = takeNumber(numbers);
    const std::optional<float> lowest = takeNumber(numbers);
    const std::optional<float> highest = takeNumber(numbers);
    // RetroArch's own rule: without a step, a hundredth of the range.
    const std::optional<float> step = takeNumber(numbers);
    if (found.name.empty() || !initial || !lowest || !highest || *highest <= *lowest) {
        return std::nullopt;
    }
    found.initial = *initial;
    found.lowest = *lowest;
    found.highest = *highest;
    found.step = step && *step > 0.0f ? *step : (*highest - *lowest) / 100.0f;
    return found;
}

/// The files and parameters gathered from a preset.
class Gathered {
  public:
    /// Reads `preset`, the presets it references first, so its own values win.
    void preset(const std::filesystem::path& file, int depth) {
        const std::string text = contentsOf(file);
        std::vector<std::pair<std::string, std::string>> own;
        lines(text, [&](std::string_view line) {
            constexpr std::string_view reference{"#reference"};
            if (line.starts_with(reference)) {
                if (depth < deepest) {
                    preset(beside(file, unquoted(line.substr(reference.size()))), depth + 1);
                }
                return;
            }
            const std::size_t equals = line.find('=');
            if (equals != std::string_view::npos && !line.starts_with('#') &&
                !line.starts_with("//")) {
                own.emplace_back(trimmed(line.substr(0, equals)),
                                 unquoted(line.substr(equals + 1)));
            }
        });
        std::map<int, std::filesystem::path> passes;
        for (const auto& [key, value] : own) {
            constexpr std::string_view shader{"shader"};
            int pass{};
            const char* const start = key.data() + std::min(shader.size(), key.size());
            const char* const stop = key.data() + key.size();
            const auto [end, error] = std::from_chars(start, stop, pass);
            if (key.starts_with(shader) && error == std::errc{} && end == stop) {
                passes[pass] = beside(file, value);
            } else {
                set_[key] = value;
            }
        }
        for (const auto& [pass, path] : passes) {
            shader(path, 0);
        }
    }

    [[nodiscard]] std::vector<ShaderParameter> take() && {
        for (ShaderParameter& each : parameters_) {
            if (const auto found = set_.find(each.name); found != set_.end()) {
                std::string_view text{found->second};
                each.initial =
                    std::clamp(takeNumber(text).value_or(each.initial), each.lowest, each.highest);
            }
        }
        return std::move(parameters_);
    }

  private:
    void shader(const std::filesystem::path& file, int depth) {
        if (depth > deepest || !read_.insert(file.lexically_normal()).second) {
            return;
        }
        lines(contentsOf(file), [&](std::string_view line) {
            if (!line.starts_with('#')) {
                return;
            }
            line = trimmed(line.substr(1));
            constexpr std::string_view include{"include"};
            constexpr std::string_view pragma{"pragma"};
            constexpr std::string_view parameter{"parameter"};
            if (line.starts_with(include)) {
                shader(beside(file, unquoted(line.substr(include.size()))), depth + 1);
            } else if (line.starts_with(pragma)) {
                line = trimmed(line.substr(pragma.size()));
                if (line.starts_with(parameter)) {
                    keep(parameterIn(line.substr(parameter.size())));
                }
            }
        });
    }

    void keep(std::optional<ShaderParameter> found) {
        if (found && names_.insert(found->name).second) {
            parameters_.push_back(std::move(*found));
        }
    }

    std::vector<ShaderParameter> parameters_;
    std::set<std::string, std::less<>> names_;
    std::set<std::filesystem::path> read_;
    /// What the presets set by name: parameters among them.
    std::map<std::string, std::string, std::less<>> set_;
};

} // namespace

std::vector<ShaderParameter> shaderParameters(const std::filesystem::path& preset) {
    Gathered gathered;
    gathered.preset(preset, 0);
    return std::move(gathered).take();
}

} // namespace opensu::settings
