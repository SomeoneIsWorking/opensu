// Which versions of Lossless Scaling's DLL the frame generator can read, told by its resources.
#include "library/lossless_scaling.hpp"

#include <filesystem>
#include <fstream>

#include "library/pe_resources.hpp"
#include "support/pe_bytes.hpp"
#include "support/scratch_dir.hpp"
#include "support/test_main.hpp"
#include "ui/check.hpp"

namespace {

namespace fs = std::filesystem;
using opensu::test::expect;

constexpr std::uint32_t dataType = 10;

fs::path write(const fs::path& file, const opensu::test::PeBytes& bytes) {
    std::ofstream out{file, std::ios::binary};
    out.write(reinterpret_cast<const char*>(bytes.data()),
              static_cast<std::streamsize>(bytes.size()));
    return file;
}

} // namespace

int main() try {
    const opensu::test::ScratchDir scratch{OPENSU_TEST_SCRATCH, "lossless-scaling"};
    const fs::path& root = scratch.path();
    using opensu::library::lacksReadableShaders;
    using opensu::test::peProgram;
    expect(!lacksReadableShaders(write(root / "both.dll", peProgram({{dataType, 101, {1, 2, 3}},
                                                                     {dataType, 303, {4, 5, 6}}}))),
           "a version with SPIR-V beside Direct3D's shaders works");
    expect(!lacksReadableShaders(
               write(root / "direct3d.dll", peProgram({{dataType, 254, {1, 2, 3}}}))),
           "one with the generator's Direct3D shaders alone works");
    expect(lacksReadableShaders(write(root / "older.dll", peProgram({{dataType, 101, {1, 2, 3}}}))),
           "one with neither does not");
    std::puts("lossless_scaling: ok");
    return 0;
} catch (...) {
    return opensu::test::escaped();
}
