#include "manifest.hpp"

#include <algorithm>

#include <nlohmann/json.hpp>

namespace opensu::plugin {
namespace {

using json = nlohmann::json;

bool isIdCharacter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-';
}

bool isGroupCharacter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_';
}

bool isHostCharacter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.';
}

/// A Flatpak application id: `dev.eden_emu.eden`.
bool isAppIdCharacter(char c) {
    return isHostCharacter(c) || (c >= 'A' && c <= 'Z') || c == '_';
}

template <class Predicate> bool spelledWith(std::string_view text, Predicate allowed) {
    return !text.empty() && std::ranges::all_of(text, allowed);
}

/// The string field `name` of `document`, or empty with `error` set.
std::string textField(const json& document, const char* name, std::string& error) {
    const auto found = document.find(name);
    if (found == document.end() || !found->is_string() || found->get<std::string>().empty()) {
        error = std::string{"\""} + name + "\" must be a non-empty string";
        return {};
    }
    return found->get<std::string>();
}

/// Why `pattern` cannot be a read path, or empty.
std::string pathRefusal(const std::string& pattern) {
    // Absolute on this OS: on Windows "/h" lacks a drive and is not.
    const auto probeDir = [](const char* name) {
        return std::filesystem::absolute(std::filesystem::path{"/"} / name);
    };
    const PathTokens probe{probeDir("h"), probeDir("d"), probeDir("c"), probeDir("k")};
    const std::optional<std::filesystem::path> expanded = expandPath(pattern, probe);
    if (!expanded) {
        return "read path " + pattern + " has an unknown token or is not absolute";
    }
    for (const std::filesystem::path& part : *expanded) {
        if (part == "..") {
            return "read path " + pattern + " climbs out with ..";
        }
    }
    return {};
}

std::string readPermissions(const json& permissions, Manifest& manifest) {
    const auto read = permissions.find("read");
    if (read == permissions.end()) {
        return {};
    }
    if (!read->is_object()) {
        return "\"read\" must map names to lists of paths";
    }
    for (const auto& [group, paths] : read->items()) {
        if (!spelledWith(group, isGroupCharacter) || !paths.is_array()) {
            return "read group " + group + " must be [a-z0-9_]+ and hold a list of paths";
        }
        std::vector<std::string>& listed = manifest.read[group];
        for (const json& path : paths) {
            if (!path.is_string()) {
                return "read group " + group + " holds something that is not a path";
            }
            const std::string pattern = path.get<std::string>();
            if (std::string refused = pathRefusal(pattern); !refused.empty()) {
                return refused;
            }
            listed.push_back(pattern);
        }
    }
    return {};
}

std::string httpPermissions(const json& permissions, Manifest& manifest) {
    const auto http = permissions.find("http");
    if (http == permissions.end()) {
        return {};
    }
    if (!http->is_array()) {
        return "\"http\" must be a list of host names";
    }
    for (const json& host : *http) {
        if (!host.is_string() || !spelledWith(host.get<std::string>(), isHostCharacter)) {
            return "\"http\" holds something that is not a lower-case host name";
        }
        manifest.http.push_back(host.get<std::string>());
    }
    return {};
}

/// The list of texts `value` is; nothing when it is none.
std::optional<std::vector<std::string>> textList(const json& value) {
    if (!value.is_array()) {
        return std::nullopt;
    }
    std::vector<std::string> list;
    for (const json& each : value) {
        if (!each.is_string() || each.get<std::string>().empty()) {
            return std::nullopt;
        }
        list.push_back(each.get<std::string>());
    }
    return list;
}

/// Whether `program` names a file below the folder it is in.
bool staysBelow(const std::filesystem::path& program) {
    return program.is_relative() && std::ranges::none_of(program, [](const auto& part) {
               return part == "..";
           });
}

/// Reads `program`'s command for this system; why not, or empty.
std::string programCommand(const json& document, ProgramPart& part) {
    const auto program = document.find("program");
    if (program == document.end() || !program->is_object()) {
        return "\"program\" must map systems to commands";
    }
    for (const std::string& system : systemNames()) {
        const auto command = program->find(system);
        if (command == program->end()) {
            continue;
        }
        std::optional<std::vector<std::string>> words = textList(*command);
        if (!words || words->empty() || !staysBelow(words->front())) {
            return "\"program\" for " + system +
                   " must be a program in the plugin's folder and its arguments";
        }
        part.command = std::move(*words);
        break;
    }
    return {};
}

/// Reads what `document` says of a program plugin; why not, or empty.
std::string programPart(const json& document, Manifest& manifest) {
    ProgramPart part;
    const json& contract = document.at("contract");
    if (!contract.is_number_integer()) {
        return "\"contract\" must be an integer";
    }
    part.contract = contract.get<int>();
    if (std::string refused = programCommand(document, part); !refused.empty()) {
        return refused;
    }
    const std::optional<std::vector<std::string>> capabilities =
        textList(document.value("capabilities", json::array()));
    if (!capabilities || capabilities->empty()) {
        return "\"capabilities\" must list what it does";
    }
    part.capabilities = *capabilities;
    const json store = document.value("store", json(""));
    if (!store.is_string()) {
        return "\"store\" must be a store's name";
    }
    part.store = store.get<std::string>();
    const std::optional<std::vector<std::string>> access =
        textList(document.value("access", json::array()));
    if (!access) {
        return "\"access\" must be a list of lines";
    }
    part.access = *access;
    const json needs = document.value("needs", json::array());
    if (!needs.is_array()) {
        return "\"needs\" must be a list of groups of plugin ids";
    }
    for (const json& group : needs) {
        std::optional<std::vector<std::string>> ids = textList(group);
        if (!ids || ids->empty() || !std::ranges::all_of(*ids, [](const std::string& id) {
                return spelledWith(id, isIdCharacter);
            })) {
            return "\"needs\" must be a list of groups of plugin ids";
        }
        part.needs.push_back(std::move(*ids));
    }
    manifest.program = std::move(part);
    return {};
}

} // namespace

std::vector<std::string> systemNames() {
    return {OPENSU_PLUGIN_SYSTEM "-" OPENSU_PLUGIN_CPU, OPENSU_PLUGIN_SYSTEM};
}

std::vector<std::string> Manifest::permissions() const {
    std::vector<std::string> all;
    if (program) {
        all.emplace_back("program");
        for (const std::string& line : program->access) {
            all.push_back("access:" + line);
        }
    }
    for (const auto& [group, paths] : read) {
        for (const std::string& path : paths) {
            all.push_back("read:" + path);
        }
    }
    for (const std::string& host : http) {
        all.push_back("http:" + host);
    }
    std::ranges::sort(all);
    all.erase(std::ranges::unique(all).begin(), all.end());
    return all;
}

ManifestRead parseManifest(std::string_view text) {
    const json document = json::parse(text, nullptr, false);
    if (!document.is_object()) {
        return {std::nullopt, "plugin.json is not a JSON object"};
    }
    Manifest manifest;
    std::string error;
    manifest.id = textField(document, "id", error);
    if (error.empty() && !spelledWith(manifest.id, isIdCharacter)) {
        error = "\"id\" must be [a-z0-9-]+";
    }
    if (error.empty()) {
        manifest.name = textField(document, "name", error);
    }
    if (error.empty()) {
        manifest.version = textField(document, "version", error);
    }
    if (!error.empty()) {
        return {std::nullopt, error};
    }
    if (document.contains("contract")) {
        error = programPart(document, manifest);
        return error.empty() ? ManifestRead{std::move(manifest), {}}
                             : ManifestRead{std::nullopt, error};
    }
    const auto api = document.find("api");
    if (api == document.end() || !api->is_number_integer()) {
        return {std::nullopt, "\"api\" must be an integer"};
    }
    manifest.api = api->get<int>();
    const auto permissions = document.find("permissions");
    if (permissions != document.end()) {
        if (!permissions->is_object()) {
            return {std::nullopt, "\"permissions\" must be an object"};
        }
        error = readPermissions(*permissions, manifest);
        if (error.empty()) {
            error = httpPermissions(*permissions, manifest);
        }
        if (!error.empty()) {
            return {std::nullopt, error};
        }
    }
    return {std::move(manifest), {}};
}

std::optional<std::filesystem::path> expandPath(std::string_view pattern,
                                                const PathTokens& tokens) {
    if (pattern.starts_with('/')) {
        return std::filesystem::path{pattern};
    }
    if (!pattern.starts_with('{')) {
        return std::nullopt;
    }
    const std::size_t close = pattern.find('}');
    if (close == std::string_view::npos) {
        return std::nullopt;
    }
    const std::string_view token = pattern.substr(1, close - 1);
    std::string_view rest = pattern.substr(close + 1);
    if (!rest.empty() && !rest.starts_with('/')) {
        return std::nullopt;
    }
    if (rest.starts_with('/')) {
        rest.remove_prefix(1);
    }
    std::filesystem::path base;
    if (token == "home") {
        base = tokens.home;
    } else if (token == "xdg_data") {
        base = tokens.xdgData;
    } else if (token == "xdg_config") {
        base = tokens.xdgConfig;
    } else if (token == "xdg_cache") {
        base = tokens.xdgCache;
    } else if (const std::size_t colon = token.find(':'); colon != std::string_view::npos) {
        const std::string_view kind = token.substr(0, colon);
        const std::string_view app = token.substr(colon + 1);
        if (!spelledWith(app, isAppIdCharacter) ||
            (kind != "flatpak_data" && kind != "flatpak_cache")) {
            return std::nullopt;
        }
        base = tokens.home / ".var" / "app" / std::string{app} /
               (kind == "flatpak_data" ? "data" : "cache");
    } else {
        return std::nullopt;
    }
    if (!base.is_absolute()) {
        return std::nullopt;
    }
    return rest.empty() ? base : base / std::string{rest};
}

} // namespace opensu::plugin
