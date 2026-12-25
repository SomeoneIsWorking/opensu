#include "steam_compat.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <set>
#include <string_view>
#include <system_error>

#include "steam_appinfo.hpp"
#include "vdf/node.hpp"

namespace opensu::library::steam {
namespace {

namespace fs = std::filesystem;

/// The mapping's key for the tool every other Windows-only game runs under.
constexpr std::string_view defaultKey = "0";

/// Each app id's tool name as the player set it in Steam, with the default under `defaultKey`.
std::map<std::string, std::string, std::less<>> mappingOf(const std::vector<fs::path>& roots) {
    std::map<std::string, std::string, std::less<>> mapping;
    for (const fs::path& root : roots) {
        const std::optional<vdf::Node> config = vdf::parseFile(root / "config" / "config.vdf");
        const std::optional<vdf::Node> block =
            config ? config->block(
                         {"InstallConfigStore", "Software", "Valve", "Steam", "CompatToolMapping"})
                   : std::nullopt;
        if (!block) {
            continue;
        }
        for (const std::string& app : block->keys()) {
            if (const std::optional<std::string> name = block->str({app, "name"});
                name && !name->empty()) {
                mapping.try_emplace(app, *name);
            }
        }
    }
    return mapping;
}

/// The tools in each root's `compatibilitytools.d`, by name.
std::map<std::string, fs::path, std::less<>> customTools(const std::vector<fs::path>& roots) {
    std::map<std::string, fs::path, std::less<>> tools;
    for (const fs::path& root : roots) {
        std::error_code ec;
        for (const fs::directory_entry& entry :
             fs::directory_iterator{root / "compatibilitytools.d", ec}) {
            const fs::path file = entry.path() / "compatibilitytool.vdf";
            const std::optional<vdf::Node> doc = vdf::parseFile(file);
            const std::optional<vdf::Node> listed =
                doc ? doc->block({"compatibilitytools", "compat_tools"}) : std::nullopt;
            if (!listed) {
                continue;
            }
            for (const std::string& name : listed->keys()) {
                const fs::path at = listed->str({name, "install_path"}).value_or(".");
                tools.try_emplace(name, (entry.path() / at / "").lexically_normal().parent_path());
            }
        }
    }
    return tools;
}

/// Where an official tool's app is installed, from its manifest; empty when it is not.
fs::path installedApp(const Library& library, const std::string& appId) {
    const std::optional<fs::path> manifest = library.manifestOf(appId);
    if (!manifest || !library.installed(appId)) {
        return {};
    }
    const std::optional<vdf::Node> doc = vdf::parseFile(*manifest);
    const std::optional<std::string> dir =
        doc ? doc->str({"AppState", "installdir"}) : std::nullopt;
    return dir && !dir->empty() ? manifest->parent_path() / "common" / *dir : fs::path{};
}

/// Each official tool's name by itself and by each of its aliases (`proton-stable` is `proton_11`).
std::map<std::string, std::string, std::less<>>
officialNames(const std::optional<vdf::Node>& tools) {
    std::map<std::string, std::string, std::less<>> names;
    if (!tools) {
        return names;
    }
    for (const std::string& name : tools->keys()) {
        names.try_emplace(name, name);
        const std::string aliases = tools->str({name, "aliases"}).value_or("");
        for (std::size_t at = 0; at < aliases.size();) {
            const std::size_t end = std::min(aliases.find(',', at), aliases.size());
            if (end > at) {
                names.try_emplace(aliases.substr(at, end - at), name);
            }
            at = end + 1;
        }
    }
    return names;
}

/// The tool Valve maps `app` to; empty for none, or a mapping Valve emptied.
std::string valveMapping(const std::optional<vdf::Node>& mappings, const std::string& app) {
    return mappings ? mappings->str({app, "tool"}).value_or("") : std::string{};
}

/// Steam leaves `oslist` out of games from before it ran on anything but Windows.
bool windowsOnly(const vdf::Node& app) {
    if (!app.block({"common"})) {
        return false;
    }
    const std::string platforms = app.str({"common", "oslist"}).value_or("windows");
    return platforms.find("windows") != std::string::npos &&
           platforms.find("linux") == std::string::npos;
}

/// Steam's records for some installed apps, read once.
struct Records {
    std::map<std::string, std::string, std::less<>> mapping;
    std::map<std::string, vdf::Node, std::less<>> info;
    std::optional<vdf::Node> official;
    std::optional<vdf::Node> valve;
};

Records recordsOf(const Library& library, const std::vector<std::string>& appIds) {
    Records records{.mapping = mappingOf(library.roots()), .info = {}, .official = {}, .valve = {}};
    std::set<std::string, std::less<>> wanted{appIds.begin(), appIds.end()};
    wanted.emplace(toolRegistryApp);
    for (const fs::path& root : library.roots()) {
        records.info.merge(readAppInfo(root / "appcache", wanted));
    }
    if (const auto registry = records.info.find(toolRegistryApp); registry != records.info.end()) {
        records.official = registry->second.block({"extended", "compat_tools"});
        records.valve = registry->second.block({"extended", "app_mappings"});
    }
    return records;
}

/// The tool Steam runs `app` under, in Steam's order: the player's pick, Valve's mapping, else for
/// a Windows-only game the player's default, empty when Steam's own default is not named.
/// Nothing when Steam runs it as it is.
std::optional<std::string> toolOf(const Records& records, const std::string& app) {
    if (const auto picked = records.mapping.find(app); picked != records.mapping.end()) {
        return picked->second;
    }
    if (std::string mapped = valveMapping(records.valve, app); !mapped.empty()) {
        return mapped;
    }
    const auto known = records.info.find(app);
    if (known == records.info.end() || !windowsOnly(known->second)) {
        return std::nullopt;
    }
    const auto fallback = records.mapping.find(defaultKey);
    return fallback != records.mapping.end() ? fallback->second : std::string{};
}

} // namespace

std::map<std::string, CompatTool, std::less<>> compatTools(const Library& library,
                                                           const std::vector<std::string>& appIds) {
    const Records records = recordsOf(library, appIds);
    const std::map<std::string, std::string, std::less<>> officialName =
        officialNames(records.official);
    const std::map<std::string, fs::path, std::less<>> custom = customTools(library.roots());

    std::map<std::string, CompatTool, std::less<>> tools;
    for (const std::string& app : appIds) {
        std::string name = toolOf(records, app).value_or("");
        if (name.empty()) {
            continue;
        }
        if (const auto canonical = officialName.find(name); canonical != officialName.end()) {
            name = canonical->second;
        }
        fs::path dir;
        if (const auto found = custom.find(name); found != custom.end()) {
            dir = found->second;
        } else if (const std::optional<std::string> toolApp =
                       records.official ? records.official->str({name, "appid"}) : std::nullopt) {
            dir = installedApp(library, *toolApp);
        }
        tools.emplace(app, CompatTool{.name = std::move(name), .dir = std::move(dir)});
    }
    return tools;
}

std::set<std::string, std::less<>> windowsBuilds(const Library& library,
                                                 const std::vector<std::string>& appIds) {
    const Records records = recordsOf(library, appIds);
    std::set<std::string, std::less<>> windows;
    for (const std::string& app : appIds) {
        if (toolOf(records, app)) {
            windows.insert(app);
        }
    }
    return windows;
}

} // namespace opensu::library::steam
