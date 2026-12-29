// plugin_catalogue — the plugins openSU's own plugin repository offers (`catalogue::Entry`): what
// its index is read as, where it is, and the check a downloaded plugin passes before it is
// installed.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>

#include "catalogue/entry.hpp"

namespace opensu::plugin {

/// The repository's files, its index at `/main/index.json` under it.
inline constexpr std::string_view pluginsRepository =
    "https://raw.githubusercontent.com/SomeoneIsWorking/opensu-plugins";

/// The files differ by system: `builds` names each system as a manifest's `program` does.
[[nodiscard]] catalogue::Kind pluginKind();

/// Has the program of the plugin `id` in `folder` started as one; why this openSU cannot run the
/// plugin, else empty.
[[nodiscard]] std::string readied(const std::filesystem::path& folder, const std::string& id);

} // namespace opensu::plugin
