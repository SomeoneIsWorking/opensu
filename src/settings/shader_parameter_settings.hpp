// shader_parameter_settings — a slang preset's parameters as layered settings: each a slider kept
// as `shader.<NAME>`, declared from what the preset in force gives, and resolved into the values
// the runner sets on the preset. A value another preset's parameter of the same name cannot take is
// passed over, so changing presets never carries a wrong one along.
#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "setting_layers.hpp"
#include "setting_schema.hpp"
#include "shader_parameters.hpp"

namespace opensu::settings {

/// The prefix every shader parameter's key is kept under.
inline constexpr std::string_view shaderParameterPrefix = "shader.";
/// The page of the Video section they are set on.
inline constexpr std::string_view shaderParameterGroup = "Shader parameters";

/// `parameter` as a slider with as many decimals as its numbers need.
[[nodiscard]] Setting shaderParameterSetting(const ShaderParameter& parameter);
/// Declares `parameters` in `schema`, settable at every layer.
void declareShaderParameters(Schema& schema, const std::vector<ShaderParameter>& parameters);
/// Declares the family their keys belong to, where the preset is not known.
void declareShaderParameterFamily(Schema& schema);

/// The values the layers of `keys` keep for `parameters`, by name; one no layer keeps is left out
/// and stays the preset's own.
[[nodiscard]] std::map<std::string, float>
resolveShaderParameters(const SettingLayers& layers, const LayerKeys& keys,
                        const std::vector<ShaderParameter>& parameters);

} // namespace opensu::settings
