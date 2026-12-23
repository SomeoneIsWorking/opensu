// shader_parameters — the values a slang shader preset lets the player change, read from its files:
// each `#pragma parameter NAME "Label" default lowest highest step` of the shaders it runs and of
// what they include, with the values the preset itself sets in place of the shaders' defaults.
#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace opensu::settings {

struct ShaderParameter {
    std::string name;
    std::string label;
    float initial{};
    float lowest{};
    float highest{};
    float step{};

    bool operator==(const ShaderParameter&) const = default;
};

/// `preset`'s parameters in the order its shaders name them, each name once. A parameter whose
/// highest value is not above its lowest is a heading the shader's author wrote, left out. Empty
/// when the preset cannot be read or takes none.
[[nodiscard]] std::vector<ShaderParameter> shaderParameters(const std::filesystem::path& preset);

} // namespace opensu::settings
