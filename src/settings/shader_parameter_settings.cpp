#include "shader_parameter_settings.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>

namespace opensu::settings {
namespace {

/// One, ten, a hundred... levels to a unit; a parameter finer than the last is rounded to it.
constexpr std::array<float, 5> levelsPerUnit{1.0F, 10.0F, 100.0F, 1000.0F, 10000.0F};
/// How far off a whole level a number may be for float rounding, of a level.
constexpr float roundingRoom = 0.01F;

bool wholeAt(float value, float perUnit) {
    const float level = value * perUnit;
    return std::abs(level - std::round(level)) < roundingRoom;
}

std::size_t decimalsOf(const ShaderParameter& parameter) {
    const std::array<float, 4> numbers{parameter.initial, parameter.lowest, parameter.highest,
                                       parameter.step};
    std::size_t decimals = 0;
    while (decimals + 1 < levelsPerUnit.size() && !std::ranges::all_of(numbers, [&](float each) {
               return wholeAt(each, levelsPerUnit.at(decimals));
           })) {
        ++decimals;
    }
    return decimals;
}

} // namespace

Setting shaderParameterSetting(const ShaderParameter& parameter) {
    const std::size_t decimals = decimalsOf(parameter);
    const auto level = [perUnit = levelsPerUnit.at(decimals)](float value) {
        return static_cast<int>(std::lround(value * perUnit));
    };
    Setting setting;
    setting.key = std::string{shaderParameterPrefix} + parameter.name;
    setting.label = parameter.label.empty() ? parameter.name : parameter.label;
    setting.section = std::string{videoSection};
    setting.group = std::string{shaderParameterGroup};
    setting.type = SettingType::Slider;
    setting.decimals = static_cast<int>(decimals);
    setting.range = {level(parameter.lowest), level(parameter.highest),
                     std::max(level(parameter.step), 1)};
    setting.fallback = setting.valueAt(level(parameter.initial));
    return setting;
}

void declareShaderParameters(Schema& schema, const std::vector<ShaderParameter>& parameters) {
    for (const ShaderParameter& parameter : parameters) {
        schema.add(shaderParameterSetting(parameter));
    }
}

void declareShaderParameterFamily(Schema& schema) {
    schema.addFamily(std::string{shaderParameterPrefix});
}

std::map<std::string, float>
resolveShaderParameters(const SettingLayers& layers, const LayerKeys& keys,
                        const std::vector<ShaderParameter>& parameters) {
    std::map<std::string, float> values;
    for (const ShaderParameter& parameter : parameters) {
        const Setting setting = shaderParameterSetting(parameter);
        const std::string kept = layers.resolve(keys, setting.key, {}).value;
        const std::optional<int> level = setting.levelIn(kept);
        if (level && setting.accepts(kept)) {
            values.emplace(parameter.name,
                           static_cast<float>(*level) /
                               levelsPerUnit.at(static_cast<std::size_t>(setting.decimals)));
        }
    }
    return values;
}

} // namespace opensu::settings
