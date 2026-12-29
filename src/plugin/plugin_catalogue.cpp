#include "plugin_catalogue.hpp"

#include <cstddef>
#include <cstdint>
#include <system_error>

#include "plugin_host.hpp"

namespace opensu::plugin {
namespace {

constexpr std::size_t filesMost = 32;
constexpr std::uint64_t bytesMost = std::uint64_t{64} << 20U;

} // namespace

catalogue::Kind pluginKind() {
    return {.content = "plugins",
            .name = "plugin",
            .manifest = "plugin.json",
            .filesMost = filesMost,
            .bytesMost = bytesMost,
            .systems = systemNames()};
}

std::string readied(const std::filesystem::path& folder, const std::string& id) {
    const ManifestRead read = PluginHost::read(folder);
    if (!read.error.empty() || !read.manifest) {
        return read.error;
    }
    if (read.manifest->id != id) {
        return "it is the plugin " + read.manifest->id;
    }
    if (!read.manifest->program) {
        return {};
    }
    using std::filesystem::perms;
    std::error_code error;
    std::filesystem::permissions(folder / read.manifest->program->command.front(),
                                 perms::owner_exec | perms::group_exec | perms::others_exec,
                                 std::filesystem::perm_options::add, error);
    return error ? error.message() : std::string{};
}

} // namespace opensu::plugin
