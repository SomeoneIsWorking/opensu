// A slang preset's parameters, through its shaders, their includes and the presets it references.
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "settings/shader_parameter_settings.hpp"
#include "settings/shader_parameters.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

using namespace opensu;
using opensu::test::expect;
namespace fs = std::filesystem;

void write(const fs::path& file, std::string_view text) {
    fs::create_directories(file.parent_path());
    std::ofstream{file} << text;
}

} // namespace

int main() try {
    const fs::path root = fs::path{OPENSU_TEST_SCRATCH} / "shader-parameters";
    fs::remove_all(root);
    write(root / "shaders/common.h", "#pragma parameter GAMMA \"Display gamma\" 2.2 1.0 3.0 0.05\n"
                                     "#include \"common.h\"\n");
    write(root / "shaders/one.slang",
          "#version 450\n#include \"common.h\"\n"
          "#pragma parameter TITLE \"--- Scanlines ---\" 0.0 0.0 0.0 0.0\n"
          "#pragma parameter DARK \"Darkness\" +0.5f 0.0 1.0 0.1\r\n");
    write(root / "shaders/two.slang", "#include \"common.h\"\n"
                                      "  #pragma   parameter WARP \"Warp\" 0.0 0.0 0.5\n"
                                      "#pragma parameter BROKEN \"No numbers\"\n");
    write(root / "base.slangp", "shaders = 2\nshader1 = shaders/two.slang\n"
                                "shader0 = \"shaders\\one.slang\"\nDARK = \"0.8\"\n"
                                "scale_type0 = source\n");
    const std::vector<settings::ShaderParameter> base =
        settings::shaderParameters(root / "base.slangp");
    expect(base.size() == 3 && base[0].name == "GAMMA" && base[1].name == "DARK" &&
               base[2].name == "WARP",
           "the passes' parameters in order, each once, without headings and broken lines");
    if (base.size() == 3) {
        expect(base[0].label == "Display gamma" && base[0].initial == 2.2f &&
                   base[0].lowest == 1.0f && base[0].highest == 3.0f && base[0].step == 0.05f,
               "a parameter as its shader declares it");
        expect(base[1].initial == 0.8f, "the preset's own value stands for the shader's");
        expect(base[2].step == 0.005f, "without a step, a hundredth of the range");
    }
    write(root / "mine/mine.slangp", "#reference \"../base.slangp\"\nGAMMA = 9\n");
    const std::vector<settings::ShaderParameter> mine =
        settings::shaderParameters(root / "mine/mine.slangp");
    expect(mine.size() == 3 && mine[0].initial == 3.0f && mine[1].initial == 0.8f,
           "a preset that references another adds its values, kept in the range");
    expect(settings::shaderParameters(root / "none.slangp").empty(), "a missing preset has none");
    fs::remove_all(root);
    return 0;
} catch (...) {
    const settings::Setting gamma = settings::shaderParameterSetting({.name = "GAMMA",
                                                                      .label = "Gamma",
                                                                      .initial = 2.22f,
                                                                      .lowest = -1.0f,
                                                                      .highest = 3.0f,
                                                                      .step = 0.05f});
    expect(gamma.decimals == 2 && gamma.fallback == "2.22" && gamma.range.low == -100 &&
               gamma.range.high == 300 && gamma.range.step == 5,
           "a parameter is a slider in its own steps");
    expect(gamma.levelIn("-0.5") == -50 && gamma.valueAt(-50) == "-0.50" &&
               gamma.valueAt(5) == "0.05",
           "its values read and write with their point");
    expect(gamma.accepts("0.05") && gamma.accepts("2.27") && gamma.accepts("3.00") &&
               !gamma.accepts("0.06") && !gamma.accepts("3.05") && !gamma.accepts("1.234"),
           "it takes its steps, from its lowest value or from its default");
    settings::SettingLayers layers;
    const settings::LayerKeys keys{.game = "rom:a", .system = {}, .emulator = {}};
    layers.set(settings::Layer{}, "shader.GAMMA", "2.00");
    layers.set(settings::Layer{settings::Layer::Kind::Game, "rom:a"}, "shader.GAMMA", "1.50");
    layers.set(settings::Layer{}, "shader.DARK", "7.0");
    const std::vector<settings::ShaderParameter> both{{.name = "GAMMA",
                                                       .label = "Gamma",
                                                       .initial = 2.2f,
                                                       .lowest = 1.0f,
                                                       .highest = 3.0f,
                                                       .step = 0.05f},
                                                      {.name = "DARK",
                                                       .label = "Dark",
                                                       .initial = 0.5f,
                                                       .lowest = 0.0f,
                                                       .highest = 1.0f,
                                                       .step = 0.1f}};
    expect(settings::resolveShaderParameters(layers, keys, both) ==
               std::map<std::string, float>{{"GAMMA", 1.5f}},
           "a game's value wins, and one out of this preset's range is passed over");
    return opensu::test::escaped();
}
