// proton_prefix — what Proton leaves in a Wine prefix: which build set it up last, and how openSU's
// own Wine build takes such a prefix over. Proton links its build's DLLs into `drive_c/windows` and
// copies DXVK, VKD3D-Proton, dxvk-nvapi, ICU and D7VK beside them. openSU's build has them all as
// Wine's own, so they are taken out and its first boot there writes them anew; the registry, the
// saves and what winetricks installed stay. Proton takes the prefix back by itself: without
// `config_info` it sets its files up again.
#pragma once

#include <filesystem>
#include <string>

namespace opensu::library::proton_prefix {

/// Whether Proton ran in `prefix` through umu, which gives it a `pfx` link to itself.
[[nodiscard]] bool made(const std::filesystem::path& prefix);

/// The Proton build that last set `prefix` up; empty when none did, or openSU's Wine build has
/// taken the prefix over since.
[[nodiscard]] std::filesystem::path lastBuild(const std::filesystem::path& prefix);

/// Takes Proton's files out of `prefix` when a Proton build set it up last. No Wine may run in it.
/// False with `failure` when a file cannot be removed; the next call goes on from there.
[[nodiscard]] bool adopt(const std::filesystem::path& prefix, std::string& failure);

} // namespace opensu::library::proton_prefix
