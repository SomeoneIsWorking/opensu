// manifest — a plugin's `plugin.json`, read without running any of its code: who it is and what it
// may touch, for both kinds of plugin: a Lua one names the host API it was written for (`api`), a
// program its `contract` and what to start (docs/design/plugin-programs.md). Read paths are written
// relative to path tokens
// (`{xdg_data}/eden/play_time`), expanded against this machine's directories.
#pragma once

#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::plugin {

/// The one host API version this openSU runs.
inline constexpr int apiVersion = 1;

/// The directories path tokens stand for: `{home}`, `{xdg_data}`, `{xdg_config}`, `{xdg_cache}`,
/// and `{flatpak_data:<app id>}` and `{flatpak_cache:<app id>}` under `home`.
struct PathTokens {
    std::filesystem::path home;
    std::filesystem::path xdgData;
    std::filesystem::path xdgConfig;
    std::filesystem::path xdgCache;
};

/// What a program plugin's manifest says of its program.
struct ProgramPart {
    int contract{0};
    /// What to start on this system: a program below the plugin's folder, then its arguments, where
    /// `{data}` is the folder openSU gives the plugin. Empty when it has none for this system.
    std::vector<std::string> command{};
    std::vector<std::string> capabilities{};
    /// The store whose games it has, by openSU's key of it ("epic"); empty for another.
    std::string store{};
    /// Groups of plugin ids; it needs one of each group.
    std::vector<std::vector<std::string>> needs{};
    /// What it uses, as its author tells the player.
    std::vector<std::string> access{};

    bool operator==(const ProgramPart&) const = default;
};

struct Manifest {
    /// `[a-z0-9-]+`, unique among the plugins.
    std::string id;
    std::string name;
    std::string version;
    /// 0 for a program plugin.
    int api{0};
    std::optional<ProgramPart> program{};
    /// Named groups of read paths, as written.
    std::map<std::string, std::vector<std::string>> read;
    /// The host names it may fetch from over HTTPS.
    std::vector<std::string> http;

    /// Every permission as one comparable, sorted list: `read:<path as written>`, `http:<host>`;
    /// for a program `program` and `access:<as written>`.
    [[nodiscard]] std::vector<std::string> permissions() const;
    bool operator==(const Manifest&) const = default;
};

struct ManifestRead {
    std::optional<Manifest> manifest;
    /// Why the manifest was refused.
    std::string error;
};

/// The names this system goes by in a manifest's `program`, the closest first: "linux-x86_64",
/// "linux".
[[nodiscard]] std::vector<std::string> systemNames();

/// The manifest in `text`, or why it is refused: not JSON, a field missing or of the wrong kind,
/// an id that is not `[a-z0-9-]+`, a read path with an unknown token, a relative path or `..`,
/// a program that is not below the plugin's folder.
[[nodiscard]] ManifestRead parseManifest(std::string_view text);

/// `pattern` with its token replaced by the directory it stands for; nothing for an unknown token
/// or a path that is not absolute after expansion.
[[nodiscard]] std::optional<std::filesystem::path> expandPath(std::string_view pattern,
                                                              const PathTokens& tokens);

} // namespace opensu::plugin
