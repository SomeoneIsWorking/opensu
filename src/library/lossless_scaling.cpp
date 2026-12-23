#include "lossless_scaling.hpp"

#include <system_error>

#include "pe_resources.hpp"

namespace opensu::library {

std::optional<std::filesystem::path> findLosslessDll(const steam::Library& steam) {
    for (const steam::LibraryFolder& folder : steam.libraryFolders()) {
        std::filesystem::path dll = folder.path / losslessDllInLibrary;
        std::error_code error;
        if (std::filesystem::is_regular_file(dll, error)) {
            return dll;
        }
    }
    return std::nullopt;
}

bool lacksReadableShaders(const std::filesystem::path& dll) {
    /// RT_RCDATA, and in it the first SPIR-V module and the first Direct3D shader.
    constexpr std::uint32_t dataType = 10;
    constexpr std::uint32_t firstModule = 303;
    constexpr std::uint32_t firstDirect3d = 254;
    const std::optional<pe::Resources> resources = pe::Resources::of(dll);
    return resources && resources->byId(dataType, firstModule).empty() &&
           resources->byId(dataType, firstDirect3d).empty();
}

} // namespace opensu::library
