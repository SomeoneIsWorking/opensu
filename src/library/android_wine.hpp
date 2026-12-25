// android_wine — Wine for Android as a runner: wine-android's build, unpacked in openSU's runners
// folder with its programs under `arm64-v8a/bin`, FEX beside its Windows files and DXVK's in
// `dxvk`. It shows the game in the shell's window (WindowsGameService), so a game starts alone
// there: no session is held in its prefix. Told by its layout.
#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

namespace opensu::library::wine::android {

/// Where a build has its Wine, under its folder.
inline constexpr const char* wineInBuild = "arm64-v8a/bin/wine";

/// What a build's folder and release are named before the version.
inline constexpr std::string_view buildName = "wine-android-";

/// Whether the build of this name shows its games in openSU's window, which Wine for Android does
/// since 11.22-6. One of no such version is taken to.
[[nodiscard]] bool showsInWindow(std::string_view name) noexcept;

/// The build `wine` belongs to; empty when that is no Wine for Android.
[[nodiscard]] std::filesystem::path buildOf(const std::filesystem::path& wine);

/// Puts `build`'s DXVK in `prefix`'s system folders, which Wine leaves in place when it makes the
/// prefix, unless the same one is there; false with `failure`. No build, or one without DXVK,
/// changes nothing.
[[nodiscard]] bool placeDxvk(const std::filesystem::path& build,
                             const std::filesystem::path& prefix, std::string& failure);

/// What a game under `build` gets in its environment: DXVK's DLLs before Wine's own.
[[nodiscard]] std::vector<std::string> environment(const std::filesystem::path& build);

} // namespace opensu::library::wine::android
